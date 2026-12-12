// Host-side tests for the GBA game rules: cc -std=c99 -I../source ../source/game.c test_game.c && ./a.out
#include "game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define Q16_TEST_START (65536 * 3)
#define Q16 65536

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, msg); failures++; } } while (0)

static int count_groups_on_board(const Game *g) {
    // A stable board has no 3-in-a-row anywhere (including through doors).
    for (int y = 0; y < BH; y++)
        for (int x = 0; x + 2 < BW; x++) {
            const Tile *a = &g->board[y][x], *b = &g->board[y][x + 1], *c = &g->board[y][x + 2];
            if (a->tier < MAX_TIER && a->kind == b->kind && a->kind == c->kind && a->tier == b->tier && a->tier == c->tier) return 1;
        }
    for (int x = 0; x < BW; x++)
        for (int y = (g->wall[x] == W_DOOR ? -1 : 0); y + 2 < BH; y++) {
            const Tile *a = game_tile_at(g, x, y), *b = game_tile_at(g, x, y + 1), *c = game_tile_at(g, x, y + 2);
            if (a->tier < MAX_TIER && a->kind == b->kind && a->kind == c->kind && a->tier == b->tier && a->tier == c->tier) return 1;
        }
    return 0;
}

static void fill_no_match(Game *g) {
    int id = 1000;
    for (int y = 0; y < BH; y++)
        for (int x = 0; x < BW; x++) g->board[y][x] = (Tile){(uint16_t)id++, (uint8_t)((x + 2 * y) % 5), 0};
}

static void test_new_game_is_stable(void) {
    int forced = 0;
    for (uint32_t s = 1; s < 200; s++) {
        Game g; game_new(&g, s);
        CHECK(!count_groups_on_board(&g), "new board has a match");
        if (g.board[2][BW / 2].kind == K_SENTRY && g.board[2][BW / 2].tier == 1) forced++;
    }
    CHECK(forced < 100, "no Tower Cat placed on every new board");
}

static void test_swap_merges_into_moved_tile(void) {
    Game g; game_new(&g, 7);
    fill_no_match(&g);
    g.board[BH - 1][0].kind = K_SENTRY; g.board[BH - 1][1].kind = K_SENTRY; g.board[BH - 1][3].kind = K_SENTRY;
    g.board[BH - 1][2].kind = K_CACHE;
    for (int x = 0; x < BW; x++) if (g.wall[x] == W_DOOR) g.next[x].kind = K_FROST;
    uint16_t moved = g.board[BH - 1][3].id;
    static EventLog log;
    int r = game_move(&g, 3, BH - 1, D_LEFT, &log);
    CHECK(r == OK, "move ok");
    CHECK(g.board[BH - 1][2].id == moved && g.board[BH - 1][2].tier == 1 && g.board[BH - 1][2].kind == K_SENTRY, "merged into moved tile");
    CHECK(!count_groups_on_board(&g), "stable after move");
    for (int y = 0; y < BH; y++) for (int x = 0; x < BW; x++) CHECK(g.board[y][x].id, "board full");
}

static void test_heal_and_door(void) {
    Game g; game_new(&g, 9);
    fill_no_match(&g);
    g.board[0][0].kind = K_SENTRY; g.board[0][0].tier = 0;
    int h = g.hearts;
    static EventLog log;
    CHECK(game_move(&g, 0, 0, D_UP, &log) == OK, "heal ok");
    CHECK(g.hearts == h + 2, "healed 1 heart (2 halves)");
    {   // At full health a heal tile adds a heart past the max, up to 50.
        Game f; game_new(&f, 9); fill_no_match(&f);
        f.board[0][0].kind = K_SENTRY; f.board[0][0].tier = 0;
        f.hearts = f.maxHearts = 14;
        static EventLog l2;
        CHECK(game_move(&f, 0, 0, D_UP, &l2) == OK && f.hearts == 16 && f.maxHearts == 16, "7/7 -> 8/8");
        f.board[0][0].kind = K_SENTRY; f.board[0][0].tier = 0; f.board[0][0].id = 999;
        f.hearts = 49; f.maxHearts = 49;
        CHECK(game_move(&f, 0, 0, D_UP, &l2) == OK && f.hearts == 50 && f.maxHearts == 50, "stops at 25");
        f.board[0][0].kind = K_SENTRY; f.board[0][0].tier = 0; f.board[0][0].id = 998;
        CHECK(game_move(&f, 0, 0, D_UP, &l2) == ERR_HEARTS_FULL, "no heal past 50");
    }

    int door = BW / 2;
    CHECK(g.wall[door] == W_DOOR, "door in the middle");
    Tile waiting = g.next[door];
    if (!(g.board[0][door].kind == waiting.kind && g.board[0][door].tier == waiting.tier)) {
        CHECK(game_move(&g, door, WALL_ROW, D_DOWN, &log) == OK, "door swap ok");
        CHECK(g.next[door].id != waiting.id, "waiting tile left the door");
    }
    CHECK(game_move(&g, 1, WALL_ROW, D_DOWN, &log) == ERR_NOT_DOOR, "window can't be used");
}

static int run_night(Game *g, int *damage) {
    static CombatLog log;
    int frames = 0;
    *damage = 0;
    game_end_day(g);
    while (g->phase == PH_NIGHT && frames < 60 * 600) {
        game_step_night(g, &log);
        for (int i = 0; i < log.n; i++) if (log.e[i].type == CE_BASEHIT) *damage += log.e[i].value;
        frames++;
    }
    return frames;
}

static void test_undefended_night_hurts(void) {
    Game g; game_new(&g, 7);
    fill_no_match(&g);
    int dmg;
    run_night(&g, &dmg);
    CHECK(dmg > 0, "took damage");
    CHECK(g.phase == PH_DAY || g.phase == PH_OVER, "night ended");
}

static void test_lancers_hold(void) {
    Game g; game_new(&g, 7);
    fill_no_match(&g);
    for (int x = 0; x < BW; x++) { g.board[3][x].kind = K_LANCER; g.board[3][x].tier = (x % 2) ? 1 : 2; }
    int dmg;
    run_night(&g, &dmg);
    CHECK(dmg == 0, "lancers stop day 1");
    CHECK(g.day == 2 && g.phase == PH_DAY, "day 2 begins");
}

static void test_boss_and_perk(void) {
    Game g; game_new(&g, 3);
    fill_no_match(&g);
    for (int x = 0; x < BW; x++) {
        g.board[2][x].kind = K_LANCER; g.board[2][x].tier = (x % 2) ? 2 : 3;
        g.board[4][x].kind = K_LAUNCHER; g.board[4][x].tier = (x % 2) ? 2 : 3;
    }
    int dmg;
    while (g.day < WEEK && g.phase != PH_OVER) run_night(&g, &dmg);
    CHECK(g.day == WEEK, "reached boss day 7");
    bool boss = false;
    for (int i = 0; i < g.nPlan; i++) if (g.plan[i].type == E_BOSS) boss = true;
    CHECK(boss, "boss planned on day 7");
    CHECK(g.event == EVT_MOB || g.nPlan == 1, "the Rat King comes alone (unless it's a Rat Mob week)");
    run_night(&g, &dmg);
    CHECK(g.phase == PH_PERK, "reward choice after boss");
    CHECK(g.nOffered == 2, "two options");
    CHECK(g.event == EVT_NONE, "week's event ended");
    static EventLog log;
    // Force a non-placement option so the day begins right away.
    g.offered[0] = (Offer){P_EXTRA_CHOICE, 0, 0};
    game_choose_perk(&g, 0, &log);
    CHECK(g.phase == PH_DAY && g.day == WEEK + 1, "day 8 after reward");
}

// Same greedy player as the Swift DifficultyTests. Also checks, day by day, that a week never has more
// than one event and that an event never changes or stops before that week's boss.
static int eventProblems, eventWeeks;
static int greedy_bot(uint32_t seed) {
    static Game g;
    static EventLog log;
    game_new(&g, seed);
    int dmg, week = -1, weekEvent = EVT_NONE;
    while (g.phase != PH_OVER && g.day < 80) {
        if (g.phase == PH_DAY) {
            int w = (g.day - 1) / WEEK;
            if (w != week) { week = w; weekEvent = EVT_NONE; }
            if (weekEvent != EVT_NONE && g.event != weekEvent) eventProblems++;   // changed or ended mid-week
            if (weekEvent == EVT_NONE && g.event != EVT_NONE) { weekEvent = g.event; eventWeeks++; }
        }
        if (g.phase == PH_PERK) { game_choose_perk(&g, 0, &log); continue; }
        if (g.phase == PH_PLACE) { game_place(&g, 3, g.pending.kind == K_ICEBERG ? WATER_ROW : 3, &log); continue; }
        for (int guard = 0; g.moves > 0 && guard < 200; guard++) {
            int healed = 0;
            if (g.hearts < g.maxHearts - 2)
                for (int x = 0; x < BW && !healed; x++)
                    if (g.board[0][x].kind == K_SENTRY && g.board[0][x].tier == 0 && g.wall[x] != W_DOOR && game_move(&g, x, 0, D_UP, &log) == OK) healed = 1;
            if (healed) continue;
            int opened = 0;
            for (int y = 0; y < BH && !opened; y++)
                for (int x = 0; x < BW && !opened; x++)
                    if (g.board[y][x].kind == K_CACHE && g.board[y][x].tier >= 2 && game_open_cache(&g, x, y, &log) == OK) opened = 1;
            if (opened) continue;
            int hx, hy, hd;
            if (!game_hint(&g, &hx, &hy, &hd) || game_move(&g, hx, hy, hd, &log) != OK) break;
        }
        run_night(&g, &dmg);
    }
    return g.day;
}

// Jump to the start of `day` (tonight's mice planned), by running an empty night from the day before.
static void go_to_day(Game *g, int day) {
    static CombatLog log; static EventLog elog;
    g->day = (int16_t)(day - 1); g->phase = PH_DAY;
    game_end_day(g);
    g->nPlan = g->nextSpawn = 0; g->nEnemies = 0;
    for (int f = 0; f < 10 && g->phase == PH_NIGHT; f++) game_step_night(g, &log);
    if (g->phase == PH_PERK) game_choose_perk(g, 0, &elog);
    if (g->phase == PH_PLACE) game_place(g, 0, 0, &elog);
}

// Run stats for the summary: mice and Kings beaten, hearts lost, merges, best combo.
static void test_run_stats(void) {
    static Game g; static CombatLog log;
    game_new(&g, 77);
    fill_no_match(&g);
    g.hearts = g.maxHearts = 200;
    go_to_day(&g, WEEK);
    game_end_day(&g);
    g.nPlan = g.nextSpawn = 0;
    g.enemies[0] = (Enemy){Q16 * 3, 0, 9 * 256, 600, E_BOSS, 2, 0, 0};   // a King about to die
    g.enemies[1] = (Enemy){Q16 * 2, 0, 2 * 256, 601, E_GRUNT, 4, 0, 0};  // and a Mouse
    g.nEnemies = 2;
    game_step_night(&g, &log);
    CHECK(g.kingsBeaten == 1 && g.miceBeaten == 1, "kills counted (Kings separately)");
    int before = g.heartsLost;
    for (int f = 0; f < 60 * 30 && g.phase == PH_NIGHT; f++) game_step_night(&g, &log);
    CHECK(g.heartsLost - before == 5 * 2, "hearts lost counted: the King's 5 burst Mice, 1 heart each");
    game_new(&g, 78);
    CHECK(g.merges == 0 && g.bestCombo == 0, "a new run starts at zero");
}

static void test_damage_by_class(void) {
    CHECK(game_enemy_damage(E_GRUNT) == 2, "basic: 1 heart");
    CHECK(game_enemy_damage(E_RUNNER) == 1, "fast: half a heart");
    CHECK(game_enemy_damage(E_BRUTE) == 3, "armored: 1.5 hearts");
    CHECK(game_enemy_damage(E_BOSS) == 2, "boss: 1 heart, like a Mouse");
}

// Health never grows with the day; fast mice are as tough as plain ones.
static void test_enemy_health(void) {
    static Game g; static CombatLog log;
    int seen[E_COUNT] = {0};
    for (int day = 3; day <= 80; day += 11) {
        game_new(&g, (uint32_t)day);
        fill_no_match(&g);
        g.hearts = g.maxHearts = 30000;
        go_to_day(&g, day % WEEK ? day : day + 1);
        game_end_day(&g);
        for (int f = 0; f < 60 * 10; f++) game_step_night(&g, &log);
        for (int i = 0; i < g.nEnemies; i++) {
            const Enemy *e = &g.enemies[i];
            int want = e->type == E_BRUTE ? 4 * 256 : 2 * 256;
            CHECK(e->maxhp == want, "mouse health: 2 hits (Rats 4), on any day");
            seen[e->type]++;
        }
    }
    CHECK(seen[E_GRUNT] && seen[E_RUNNER] && seen[E_BRUTE], "all three kinds of mice showed up");
}

// Nights keep growing (2.5 x day + 3) well past day 43, and every planned mouse
// really comes, even when more are planned than can be out at once.
static void test_waves_keep_growing(void) {
    static Game g; static CombatLog log;
    int specials = 0, fast = 0, total = 0;
    for (int day = 43; day <= 120; day += 11) {
        if (day % WEEK == 0) continue;
        game_new(&g, (uint32_t)day * 7u);
        fill_no_match(&g);
        g.hearts = g.maxHearts = 30000;
        go_to_day(&g, day);
        fill_no_match(&g);   // a reward taken on the way (a placed cat, Reinforcements) must not shoot
        game_end_day(&g);
        int want = (6 + 5 * day) / 2;
        if (g.event == EVT_MOON) want = want * 14 / 10;
        CHECK(g.nPlan == want, "night size is 2.5 x day + 3 with no cap");
        int arrived = 0, peak = 0;
        for (int f = 0; f < 60 * 300 && g.phase == PH_NIGHT; f++) {
            game_step_night(&g, &log);
            if (g.nEnemies > peak) peak = g.nEnemies;
            for (int i = 0; i < log.n; i++) if (log.e[i].type == CE_BASEHIT) arrived++;
        }
        CHECK(arrived == want, "every planned mouse comes (the rest wait at sea when too many are out)");
        CHECK(peak <= MAX_ENEMIES, "never more than MAX_ENEMIES out");
        if (g.event == EVT_NONE)
            for (int i = 0; i < g.nPlan; i++) { total++; if (g.plan[i].type != E_GRUNT) specials++; if (g.plan[i].type == E_RUNNER) fast++; }
    }
    CHECK(total > 300, "enough mice sampled");
    CHECK(specials * 100 / total >= 44 && specials * 100 / total <= 56, "about half the mice turn special");
    CHECK(fast * 100 / total >= 19 && fast * 100 / total <= 31, "about a quarter turn into Shrews (the rest Rats)");
}

// The Rat King comes alone, 13 + 2.13 x day health,
// hits the wall like a small one (doors double it) and leaves; only when killed does it burst into
// 0.7 x day plain Mice (rounded up) along its column.
static void test_rat_king(void) {
    static Game g; static CombatLog log;
    static const int DAYS[4] = {7, 14, 42, 70}, HP[4] = {27, 42, 102, 162}, KIDS[4] = {5, 10, 30, 49};
    for (int k = 0; k < 4; k++) {
        game_new(&g, 30u + (uint32_t)k);
        fill_no_match(&g);
        g.hearts = g.maxHearts = 200;
        go_to_day(&g, DAYS[k]);
        game_end_day(&g);
        for (int f = 0; f < 60 * 3 && g.nEnemies == 0; f++) game_step_night(&g, &log);
        CHECK(g.nEnemies >= 1 && g.enemies[0].type == E_BOSS, "the Rat King comes out");
        CHECK(g.enemies[0].maxhp == HP[k] * 256, "Rat King health: 13 + 1.6 x (day x 4/3)");
        // Kill it in the middle of the board.
        g.nPlan = g.nextSpawn = 0; g.nEnemies = 1;
        g.enemies[0].y = Q16 * 3 + Q16 / 2; g.enemies[0].hp = 0;
        int col = g.enemies[0].col, bursts = 0;
        game_step_night(&g, &log);
        for (int i = 0; i < log.n; i++) if (log.e[i].type == CE_BURST) bursts++;
        CHECK(bursts == 1, "a killed Rat King bursts");
        CHECK(g.nEnemies == KIDS[k], "it bursts into 0.7 x day mice, rounded up");
        for (int i = 0; i < g.nEnemies; i++) {
            CHECK(g.enemies[i].type == E_GRUNT && g.enemies[i].col == col, "plain Mice, in its column");
            int32_t d = g.enemies[i].y - (Q16 * 3 + Q16 / 2);
            CHECK(d >= -Q16 * 37 / 100 && d <= Q16 * 37 / 100, "flung at most ~0.36 cells");
        }
    }
    // The lane is picked the day before (any of the 7) and the King comes up that lane.
    {
        int lanes[BW + 1] = {0};
        for (uint32_t seed = 1; seed <= 140; seed++) {
            game_new(&g, seed);
            fill_no_match(&g);
            g.hearts = g.maxHearts = 200;
            go_to_day(&g, WEEK - 1);
            int lane = game_boss_lane(&g);
            CHECK(lane >= 1 && lane <= BW, "the day before, the King's lane is known");
            game_end_day(&g);
            g.nPlan = g.nextSpawn = 0; g.nEnemies = 0;
            for (int f = 0; f < 10 && g.phase == PH_NIGHT; f++) game_step_night(&g, &log);
            CHECK(g.phase == PH_DAY && g.day == WEEK && game_boss_lane(&g) == lane, "same lane on the King's day");
            int bossCol = -1;
            for (int i = 0; i < g.nPlan; i++) if (g.plan[i].type == E_BOSS) bossCol = g.plan[i].col;
            CHECK(bossCol == lane - 1, "it comes up that lane");
            lanes[lane]++;
        }
        for (int l = 1; l <= BW; l++) CHECK(lanes[l] > 0, "every lane, edges included, can get the King");
    }
    // Reaching the wall: 1 heart (2 at a door), then it bursts into its mice, and each of them hits too.
    for (int door = 0; door < 2; door++) {
        game_new(&g, 40u + (uint32_t)door);
        fill_no_match(&g);
        g.hearts = g.maxHearts = 200;
        g.day = WEEK;
        game_end_day(&g);
        g.nPlan = g.nextSpawn = 0;
        int col = door ? BW / 2 : 0;
        CHECK(g.wall[col] == (door ? W_DOOR : W_WALL), "test lanes: wall at 0, door in the middle");
        g.enemies[0] = (Enemy){Q16 / 2, 9999 * 256, 9999 * 256, 500, E_BOSS, (uint8_t)col, 0, 0};
        g.nEnemies = 1;
        int bossHit = 0, bursts = 0, others = 0, otherDmg = 0;
        for (int f = 0; f < 60 * 30 && g.phase == PH_NIGHT; f++) {
            game_step_night(&g, &log);
            for (int i = 0; i < log.n; i++) {
                if (log.e[i].type == CE_BASEHIT && log.e[i].etype == E_BOSS) bossHit = log.e[i].value;
                else if (log.e[i].type == CE_BASEHIT) { others++; otherDmg += log.e[i].value; CHECK(log.e[i].etype == E_GRUNT, "burst mice are plain"); }
                if (log.e[i].type == CE_BURST) bursts++;
            }
        }
        CHECK(bossHit == (door ? 4 : 2), "Rat King at the wall: 1 heart, 2 at a door");
        CHECK(bursts == 1, "it bursts at the wall");
        CHECK(others == 5, "all 0.7 x 7 = 5 mice reach the wall");
        CHECK(otherDmg == others * (door ? 4 : 2), "each burst mouse hits for 1 heart (2 at a door)");
        CHECK(g.phase != PH_NIGHT, "the night ends");
    }
}

static void test_moves_by_defense(void) {
    Game g; game_new(&g, 5);
    g.event = EVT_NONE;   // (a Bounty Week would add a move)
    g.nightDamage = 0; CHECK(game_moves_per_day(&g) == 10, "perfect night: 10");
    g.nightDamage = 2; CHECK(game_moves_per_day(&g) == 9, "lost 1 heart: 9");
    g.nightDamage = 4; CHECK(game_moves_per_day(&g) == 8, "lost 2 hearts: 8");
    g.nightDamage = 9; CHECK(game_moves_per_day(&g) == 7, "worse: 7");
}

static void test_level4_and_placement(void) {
    Game g; game_new(&g, 13);
    fill_no_match(&g);
    for (int x = 0; x < 3; x++) { g.board[BH - 1][x].kind = K_LANCER; g.board[BH - 1][x].tier = 3; }
    g.board[BH - 1][2].kind = K_CACHE;   // break the run, then complete it with a swap
    g.board[BH - 2][2].kind = K_LANCER; g.board[BH - 2][2].tier = 3;
    for (int x = 0; x < BW; x++) if (g.wall[x] == W_DOOR) g.next[x].kind = K_FROST;
    static EventLog log;
    CHECK(game_move(&g, 2, BH - 2, D_DOWN, &log) == OK, "swap ok");
    bool l4 = false;
    for (int y = 0; y < BH; y++) for (int x = 0; x < BW; x++) if (g.board[y][x].tier == 4) l4 = true;
    CHECK(l4, "three level III make a level IV");

    // Placement reward.
    g.phase = PH_PERK; g.nOffered = 2;
    g.offered[0] = (Offer){P_PLACE, K_LAUNCHER, 3};
    int day = g.day;
    game_choose_perk(&g, 0, &log);
    CHECK(g.phase == PH_PLACE, "asks where to place");
    game_place(&g, 4, 4, &log);
    CHECK(g.phase == PH_DAY && g.day == day + 1, "day continues");
    bool found = false;
    for (int y = 0; y < BH; y++) for (int x = 0; x < BW; x++) if (g.board[y][x].kind == K_LAUNCHER && g.board[y][x].tier >= 3) found = true;
    CHECK(found, "placed piece on the board");
}

static void test_events_last_the_week(void) {
    int started = 0;
    for (uint32_t s = 1; s < 300; s++) {
        Game g; game_new(&g, s);
        for (int d = 0; d < 6 && g.event == EVT_NONE; d++) { g.nightDamage = 0; g.phase = PH_NIGHT; g.nPlan = 0; g.nextSpawn = 0; g.nEnemies = 0;
            static CombatLog log; game_step_night(&g, &log); }
        if (g.event == EVT_NONE) continue;
        started++;
        int ev = g.event;
        while (g.day < WEEK) { g.phase = PH_NIGHT; g.nPlan = 0; g.nextSpawn = 0; g.nEnemies = 0; static CombatLog log; game_step_night(&g, &log); }
        CHECK(g.event == ev, "event lasts until boss day");
        g.phase = PH_NIGHT; g.nPlan = 0; g.nextSpawn = 0; g.nEnemies = 0;
        static CombatLog log2; game_step_night(&g, &log2);
        CHECK(g.event == EVT_NONE, "event ends after the boss");
    }
    CHECK(started > 100, "events happen fairly often");
    printf("weeks with an event: %d of 299\n", started);
}

static void test_toss_from_edges(void) {
    static Game g; static EventLog log;
    game_new(&g, 41); fill_no_match(&g);
    int m = g.moves;
    CHECK(game_move(&g, 0, 3, D_LEFT, &log) == OK, "toss off the left edge");
    CHECK(game_move(&g, BW - 1, 3, D_RIGHT, &log) == OK, "toss off the right edge");
    CHECK(game_move(&g, 2, BH - 1, D_DOWN, &log) == OK, "toss off the bottom");
    CHECK(g.moves == m - 3, "each toss costs a move");
    g.board[4][0].kind = K_LANCER; g.board[4][0].tier = 2;
    CHECK(game_move(&g, 0, 4, D_LEFT, &log) == OK, "built pieces can be tossed too");
    g.board[0][0].kind = K_LAUNCHER; g.board[0][0].tier = 0;   // lane 0 has a plain wall
    g.board[0][0].id = 4000;
    CHECK(game_move(&g, 0, 0, D_UP, &log) == ERR_CANT_LEAVE, "only heal tiles go up");
    for (int y = 0; y < BH; y++) for (int x = 0; x < BW; x++) CHECK(g.board[y][x].id, "board refilled after tosses");
}

static int count_ice(const Game *g) { int n = 0; for (int x = 0; x < BW; x++) n += g->water[x].id != 0; return n; }

static void test_icebergs(void) {
    static Game g; static EventLog log; static CombatLog cl;
    game_new(&g, 51);
    CHECK(count_ice(&g) == 1 && g.water[BW / 2].kind == K_ICEBERG && g.water[BW / 2].tier == 3, "start: one level III iceberg in the middle");

    // A built slowing piece pushed DOWN into the water becomes an iceberg of the same level.
    fill_no_match(&g);
    g.board[BH - 1][0].kind = K_FROST; g.board[BH - 1][0].tier = 2;
    int m = g.moves;
    CHECK(game_move(&g, 0, BH - 1, D_DOWN, &log) == OK, "drop slowing piece in the water");
    CHECK(g.water[0].kind == K_ICEBERG && g.water[0].tier == 2 && g.moves == m - 1, "became a level II iceberg");
    for (int y = 0; y < BH; y++) for (int x = 0; x < BW; x++) CHECK(g.board[y][x].id, "board refilled");
    g.board[BH - 1][0].kind = K_FROST; g.board[BH - 1][0].tier = 1;
    CHECK(game_move(&g, 0, BH - 1, D_DOWN, &log) == ERR_WATER_TAKEN, "can't drop onto an iceberg");
    g.board[BH - 1][1].kind = K_FROST; g.board[BH - 1][1].tier = 0;
    CHECK(game_move(&g, 1, BH - 1, D_DOWN, &log) == OK && !g.water[1].id, "raw slowing tile is just tossed");

    // Icebergs move left/right in the water, never back onto the ground; edges toss them off the map.
    CHECK(game_move(&g, BW / 2, WATER_ROW, D_UP, &log) == ERR_NO_LAND, "can't go back on land");
    CHECK(game_move(&g, BW / 2, WATER_ROW, D_LEFT, &log) == OK && g.water[BW / 2 - 1].tier == 3 && !g.water[BW / 2].id, "moves into open water");
    CHECK(game_move(&g, 1, WATER_ROW, D_RIGHT, &log) == ERR_EMPTY, "nothing to move in open water");
    CHECK(game_move(&g, 0, WATER_ROW, D_LEFT, &log) == OK && !g.water[0].id, "tossed off the left edge");
    CHECK(game_move(&g, BW / 2 - 1, WATER_ROW, D_DOWN, &log) == OK && count_ice(&g) == 0, "tossed off the bottom");

    // Three of the same level side by side merge one level up.
    g.moves = 10;
    g.water[0] = (Tile){6000, K_ICEBERG, 1}; g.water[1] = (Tile){6001, K_ICEBERG, 1}; g.water[3] = (Tile){6002, K_ICEBERG, 1};
    CHECK(game_move(&g, 3, WATER_ROW, D_LEFT, &log) == OK, "slide into line");
    CHECK(count_ice(&g) == 1 && g.water[2].id == 6002 && g.water[2].tier == 2, "3 x level I -> level II where it moved");

    // At night an iceberg slows enemies crossing its water cell, and defenders can reach the water row.
    int crossed[2];
    for (int withIce = 0; withIce < 2; withIce++) {
        game_new(&g, 52); fill_no_match(&g);
        memset(g.water, 0, sizeof g.water);
        if (withIce) g.water[2] = (Tile){6100, K_ICEBERG, 3};
        g.hearts = g.maxHearts = 100;
        game_end_day(&g);
        g.nPlan = 1; g.nextSpawn = 0; g.plan[0] = (Spawn){0, E_GRUNT, 2};
        int f = 0, slowed = 0;
        for (; f < 60 * 60 && g.phase == PH_NIGHT; f++) {
            game_step_night(&g, &cl);
            if (g.nEnemies) { g.enemies[0].hp = 99 * 256; if (g.enemies[0].slowed) slowed++; if (g.enemies[0].y < (BH - 1) * 65536) break; }
        }
        crossed[withIce] = f;
        if (withIce) CHECK(slowed > 0, "slowed while on the iceberg");
    }
    CHECK(crossed[1] > crossed[0] + 30, "iceberg delays the crossing");
    game_new(&g, 53); fill_no_match(&g);
    g.board[0][4].kind = K_LANCER; g.board[0][4].tier = 1;
    game_end_day(&g);
    g.nPlan = 0; g.nextSpawn = 0;
    g.enemies[0] = (Enemy){(WATER_ROW + SEA_DEPTH - 1) * 65536 + 60000, 50 * 256, 50 * 256, 700, E_GRUNT, 4, 0, 0};   // far out at sea
    g.nEnemies = 1;
    int shot = 0;
    for (int f = 0; f < 200 && !shot; f++) {
        game_step_night(&g, &cl);
        for (int i = 0; i < cl.n; i++) if (cl.e[i].type == CE_SHOT && g.enemies[0].y >= WATER_ROW * 65536) shot = 1;
    }
    CHECK(shot, "Archer Cat hits a mouse out at sea");

    // Reward: an iceberg you put in the water.
    int offered = 0;
    for (int k = 0; k < 600; k++) {
        game_new(&g, 900u + k);
        g.day = WEEK; g.phase = PH_NIGHT; g.nPlan = 0; g.nextSpawn = 0; g.nEnemies = 0;
        game_step_night(&g, &cl);
        for (int i = 0; i < g.nOffered; i++) if (g.offered[i].perk == P_PLACE && g.offered[i].kind == K_ICEBERG) {
            offered++;
            g.offered[0] = g.offered[i];
            game_choose_perk(&g, 0, &log);
            CHECK(g.phase == PH_PLACE, "asks where");
            game_place(&g, 1, 3, &log);
            CHECK(g.phase == PH_PLACE, "not on the board");
            game_place(&g, 1, WATER_ROW, &log);
            CHECK(g.phase == PH_DAY && g.water[1].kind == K_ICEBERG, "placed in the water");
            break;
        }
    }
    CHECK(offered > 20, "iceberg reward shows up");
}

// 300 games x 10 weeks with empty nights: never more than one event in a week, and it never changes mid-week.
static void test_hearts_reward_and_cap(void) {
    static Game g; static EventLog log;
    game_new(&g, 31);
    // Offered amounts are 3..9 hearts, shrunk to fit under the 50-heart cap.
    int seen = 0, shrunk = 0;
    for (int k = 0; k < 400; k++) {
        g.maxHearts = (int16_t)(20 + 2 * (k % 16));   // 10..25 hearts
        g.phase = PH_PERK;
        g.nOffered = 0;
        // make_offers is internal: go through a boss night with nothing on the board.
        g.day = WEEK; g.phase = PH_NIGHT; g.nPlan = 0; g.nextSpawn = 0; g.nEnemies = 0;
        static CombatLog cl; game_step_night(&g, &cl);
        for (int i = 0; i < g.nOffered; i++) {
            Offer o = g.offered[i];
            if (o.perk == P_HEARTS) {
                seen++; if (o.tier < 3) shrunk++;
                CHECK(o.tier >= 1 && o.tier <= 9, "3..9 hearts (less near the cap)");
                CHECK(g.maxHearts + 2 * o.tier <= HEARTS_CAP, "fits under the cap");
                if (HEARTS_CAP - g.maxHearts >= 18) CHECK(o.tier >= 3, "at least 3 when there's room");
            }
            if (o.perk == P_HEARTS || o.perk == P_FORTIFY) CHECK(g.maxHearts < HEARTS_CAP, "no hearts offers at the cap");
        }
    }
    CHECK(seen > 20 && shrunk > 0, "hearts offers show up, and shrink near the cap");
    printf("hearts offers seen: %d (%d shrunk near the cap)\n", seen, shrunk);
    // Taking it: +N max and +N current; Fortify stops at the cap.
    g.phase = PH_PERK; g.nOffered = 1; g.maxHearts = 46; g.hearts = 30;
    g.offered[0] = (Offer){P_HEARTS, 0, 2};
    game_choose_perk(&g, 0, &log);
    CHECK(g.maxHearts == 50 && g.hearts == 34, "+2 hearts to max and current");
    g.phase = PH_PERK; g.nOffered = 1; g.maxHearts = 48;
    g.offered[0] = (Offer){P_FORTIFY, 0, 0};
    game_choose_perk(&g, 0, &log);
    CHECK(g.maxHearts == HEARTS_CAP && g.hearts == HEARTS_CAP, "Fortify stops at 25 hearts");
}

static void test_one_event_per_week(void) {
    int problems = 0, weeks = 0, withEvent = 0;
    static Game g; static CombatLog log; static EventLog elog;
    for (uint32_t s = 1; s <= 300; s++) {
        game_new(&g, s * 2654435761u);
        int week = 0, seen = EVT_NONE;
        while (g.day <= 10 * WEEK) {
            if (g.phase == PH_PERK) { g.offered[0] = (Offer){P_EXTRA_MOVES, 0, 0}; game_choose_perk(&g, 0, &elog); continue; }
            int w = (g.day - 1) / WEEK;
            if (w != week) { weeks++; if (seen) withEvent++; week = w; seen = EVT_NONE; }
            if (seen != EVT_NONE && g.event != seen) problems++;
            if (seen == EVT_NONE) seen = g.event;
            g.phase = PH_NIGHT; g.nPlan = 0; g.nextSpawn = 0; g.nEnemies = 0;
            game_step_night(&g, &log);
        }
    }
    CHECK(problems == 0, "one event per week over 3000 weeks");
    printf("3000-week check: %d weeks had an event, %d problems\n", withEvent, problems);
}

static int cmp(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

// Tower Cats cover their own cell and the 8 around it at every level, with any perk or event.
static void test_tower_range(void) {
    static Game g;
    game_new(&g, 99);
    int8_t xs[49], ys[49];
    for (int tier = 1; tier <= MAX_TIER; tier++) {
        g.board[2][3] = (Tile){500, K_SENTRY, (uint8_t)tier};
        g.perks[P_LONG_SENTRIES] = 1; g.event = EVT_FOG;
        CHECK(game_range(&g, 3, 2, xs, ys) == 9, "tower range is 3x3");
    }
}

// A full field that dies in one step fills the combat log; the night-over event still gets through.
static void test_night_over_on_full_log(void) {
    static Game g;
    static CombatLog cl;
    game_new(&g, 5);
    for (int y = 0; y < BH; y++) for (int x = 0; x < BW; x++) { g.board[y][x].tier = 0; g.board[y][x].kind = K_CACHE; g.cooldown[y][x] = 0; }
    g.phase = PH_NIGHT; g.nPlan = 0; g.nextSpawn = 0; g.nEnemies = 0; g.event = EVT_NONE;
    for (int i = 0; i < MAX_ENEMIES; i++)
        g.enemies[g.nEnemies++] = (Enemy){5 * Q16, 0, 512, (uint16_t)(2000 + i), E_GRUNT, (uint8_t)(i % BW), 0, 0};
    game_step_night(&g, &cl);
    CHECK(g.phase != PH_NIGHT, "the night ends when the last mice die");
    CHECK(cl.n > 0 && cl.e[cl.n - 1].type == CE_NIGHT_OVER, "night-over is logged even when the log is full");
}

// A Rat King that bursts on a crowded field: the mice that don't fit wait at sea, none are lost.
static void test_burst_on_full_field(void) {
    static Game g;
    static CombatLog cl;
    game_new(&g, 99);
    g.day = 42;   // bursts into 30 mice
    for (int y = 0; y < BH; y++) for (int x = 0; x < BW; x++) { g.board[y][x].tier = 0; g.board[y][x].kind = K_CACHE; g.cooldown[y][x] = 0; }
    g.phase = PH_NIGHT; g.nPlan = 0; g.nextSpawn = 0; g.nEnemies = 0; g.event = EVT_NONE;
    int32_t hp = 1000 * 256;
    for (int i = 0; i < MAX_ENEMIES - 6; i++)   // 90 tough mice far from the wall
        g.enemies[g.nEnemies++] = (Enemy){5 * Q16, hp, hp, (uint16_t)(1000 + i), E_GRUNT, (uint8_t)(i % BW), 0, 0};
    g.enemies[g.nEnemies++] = (Enemy){3 * Q16, 0, 9 * 256, 900, E_BOSS, 2, 0, 0};   // a King about to die
    game_step_night(&g, &cl);
    CHECK(g.nEnemies == MAX_ENEMIES, "the burst fills the field");
    CHECK(g.nPlan - g.nextSpawn == 30 - 6, "the other 24 burst mice wait at sea");
    for (int i = g.nextSpawn; i < g.nPlan; i++)
        CHECK(g.plan[i].type == E_GRUNT && g.plan[i].col == 2, "waiting mice are Mice in the King's lane");
    for (int i = 0; i < g.nEnemies; i++) if (g.enemies[i].maxhp == hp) g.enemies[i].hp = 0;   // clear the 90
    game_step_night(&g, &cl);
    game_step_night(&g, &cl);
    CHECK(g.nextSpawn == g.nPlan, "the waiting mice come in once there is room");
    CHECK(g.nEnemies == 30, "all 30 burst mice are on the field");
    CHECK(g.phase == PH_NIGHT, "the night goes on");
}

// Bonus and event changes: no windows at the start, Archer Cats hit one mouse (Piercing Shots retired), Deep Pockets and
// Bounty Week at 8/10/12 %, icebergs I-III as rewards.
static int hits_on(const Game *g, int id) {
    for (int i = 0; i < g->nEnemies; i++) if (g->enemies[i].id == id) return g->enemies[i].hp < g->enemies[i].maxhp;
    return 0;
}
static void test_bonus_changes(void) {
    static Game g;
    static CombatLog cl;
    static EventLog log;
    game_new(&g, 4242);
    int windows = 0, doors = 0;
    for (int x = 0; x < BW; x++) { windows += g.wall[x] == W_WINDOW; doors += g.wall[x] == W_DOOR; }
    CHECK(windows == 0 && doors == 1, "start: one door, no windows");

    // Piercing Shots is retired: an Archer Cat hits one mouse even with the perk set by an old save.
    for (int pierce = 0; pierce < 2; pierce++) {
        game_new(&g, 77);
        for (int y = 0; y < BH; y++) for (int x = 0; x < BW; x++) { g.board[y][x].tier = 0; g.board[y][x].kind = K_CACHE; g.cooldown[y][x] = 0; }
        g.board[4][3] = (Tile){700, K_LANCER, 1};
        g.board[2][0] = (Tile){701, K_LAUNCHER, 1};
        g.perks[P_PIERCING] = (uint8_t)pierce;
        g.phase = PH_NIGHT; g.nPlan = 0; g.nextSpawn = 0; g.nEnemies = 0; g.event = EVT_NONE;
        int32_t hp = 100 * 256;
        g.enemies[g.nEnemies++] = (Enemy){Q16 + Q16 / 2, hp, hp, 801, E_GRUNT, 3, 0, 0};       // lane 3, row 1
        g.enemies[g.nEnemies++] = (Enemy){3 * Q16 + Q16 / 2, hp, hp, 802, E_GRUNT, 3, 0, 0};   // lane 3, row 3
        g.enemies[g.nEnemies++] = (Enemy){2 * Q16 + Q16 / 2, hp, hp, 803, E_GRUNT, 2, 0, 0};   // row 2
        g.enemies[g.nEnemies++] = (Enemy){2 * Q16 + Q16 / 2, hp, hp, 804, E_GRUNT, 5, 0, 0};   // row 2
        game_step_night(&g, &cl);
        int lane = hits_on(&g, 801) + hits_on(&g, 802), row = hits_on(&g, 803) + hits_on(&g, 804);
        CHECK(lane == 1, pierce ? "old piercing perk has no effect" : "archer hits one mouse");
        CHECK(row == 1, "gun cat hits one mouse, piercing or not");
    }

    // Offers: Deep Pockets at 8/10/12 %, icebergs at levels I-III.
    int pctSeen[13] = {0}, iceSeen[4] = {0}, badPct = 0, badIce = 0, pierceOffered = 0;
    for (int k = 0; k < 3000; k++) {
        game_new(&g, 5000u + k);
        g.day = WEEK; g.phase = PH_NIGHT; g.nPlan = 0; g.nextSpawn = 0; g.nEnemies = 0;
        game_step_night(&g, &cl);
        for (int i = 0; i < g.nOffered; i++) {
            Offer o = g.offered[i];
            pierceOffered += o.perk == P_PIERCING;
            if (o.perk == P_RICH_CACHES) { if (o.tier == 8 || o.tier == 10 || o.tier == 12) pctSeen[o.tier]++; else badPct++; }
            if (o.perk == P_PLACE && o.kind == K_ICEBERG) { if (o.tier >= 1 && o.tier <= 3) iceSeen[o.tier]++; else badIce++; }
        }
        for (int i = 0; i < g.nOffered; i++) if (g.offered[i].perk == P_RICH_CACHES && k < 50) {
            int pct = g.offered[i].tier;
            game_choose_perk(&g, i, &log);
            CHECK(game_rich_pct(&g) == pct, "Deep Pockets keeps its percentage");
            CHECK(game_cache_moves(&g, 3) == 50 + (50 * pct + 50) / 100, "Silver Chest pays the extra percentage");
            break;
        }
    }
    CHECK(pierceOffered == 0, "Piercing Shots is never offered");
    CHECK(!badPct && pctSeen[8] && pctSeen[10] && pctSeen[12], "Deep Pockets offers 8, 10 and 12 %");
    CHECK(!badIce && iceSeen[1] && iceSeen[2] && iceSeen[3], "iceberg rewards come at levels I, II and III");

    // Bounty Week: 8/10/12 %, stacks with Deep Pockets, +1 move a day.
    game_new(&g, 1);
    g.event = EVT_BOUNTY; g.bountyPct = 12;
    CHECK(game_cache_moves(&g, 4) == 280, "Bounty 12 %: Gold Chest 250 -> 280");
    g.perks[P_RICH_CACHES] = 10;
    CHECK(game_cache_moves(&g, 3) == 61, "Bounty 12 % + Deep Pockets 10 %: Silver 50 -> 61");
    g.nightDamage = 0;
    CHECK(game_moves_per_day(&g) == 11, "Bounty: +1 move a day");
    g.bountyPct = 0;
    CHECK(game_bounty_pct(&g) == 10, "an older save's Bounty Week counts as 10 %");
    int bountySeen[13] = {0};
    for (int k = 0; k < 4000; k++) {
        game_new(&g, 9000u + k);
        for (int d = 0; d < 6 && g.event == EVT_NONE; d++) { g.phase = PH_NIGHT; g.nPlan = 0; g.nextSpawn = 0; g.nEnemies = 0; game_step_night(&g, &cl); }
        if (g.event == EVT_BOUNTY) bountySeen[g.bountyPct < 13 ? g.bountyPct : 0]++;
    }
    CHECK(bountySeen[8] && bountySeen[10] && bountySeen[12] && !bountySeen[0], "Bounty Week rolls 8, 10 or 12 %");
}

// Earthquake shuffles the board at every dawn (same tiles, no ready-made matches); Festival gives +20 moves on
// its first day and 40% more mice; Deep Water makes icebergs slow 25% more.
static int cmp_u16(const void *a, const void *b) { return (int)*(const uint16_t *)a - (int)*(const uint16_t *)b; }
static void board_ids(const Game *g, uint16_t *ids) {
    for (int i = 0; i < BW * BH; i++) ids[i] = g->board[i / BW][i % BW].id;
    qsort(ids, BW * BH, sizeof ids[0], cmp_u16);
}
static void empty_night(Game *g, CombatLog *cl) {
    g->phase = PH_NIGHT; g->nPlan = 0; g->nextSpawn = 0; g->nEnemies = 0;
    game_step_night(g, cl);
}
static void test_new_events_and_deep_water(void) {
    static Game g, before;
    static CombatLog cl;
    static EventLog log;
    uint16_t a[BW * BH], b[BW * BH];

    // Earthquake: two dawns in a row, each reshuffles.
    game_new(&g, 31337);
    g.day = 1; g.event = EVT_QUAKE; g.eventWeek = 1;
    for (int dawn = 0; dawn < 2; dawn++) {
        before = g;
        empty_night(&g, &cl);
        CHECK(g.phase == PH_DAY && g.event == EVT_QUAKE, "quake week goes on");
        board_ids(&before, a); board_ids(&g, b);
        CHECK(!memcmp(a, b, sizeof a), "the same tiles, just moved");
        int moved = 0;
        for (int y = 0; y < BH; y++) for (int x = 0; x < BW; x++) moved += g.board[y][x].id != before.board[y][x].id;
        CHECK(moved > BW * BH / 2, "most tiles moved");
        CHECK(!count_groups_on_board(&g), "no ready-made matches after the shuffle");
    }
    // ...and stops once the week's Rat King is beaten.
    g.day = WEEK; empty_night(&g, &cl);
    CHECK(g.event == EVT_NONE, "the quake ends with the week");

    // Festival: find runs where it starts, check its first day.
    int festivals = 0, quakes = 0;
    for (int k = 0; k < 3000 && festivals < 20; k++) {
        game_new(&g, 70000u + k);
        for (int d = 0; d < 5 && g.event == EVT_NONE; d++) {
            int moves = g.moves;
            empty_night(&g, &cl);
            if (g.event == EVT_QUAKE) quakes++;
            if (g.event != EVT_FESTIVAL) continue;
            festivals++;
            CHECK(g.moves == moves + g.lastDayMoves + 20, "Festival: +20 moves on the day it starts");
            int want = (6 + 5 * g.day) / 2 * 14 / 10;
            CHECK(g.nPlan == want, "Festival: 40% more mice");
            int m2 = g.moves;
            empty_night(&g, &cl);
            if (g.event == EVT_FESTIVAL) CHECK(g.moves == m2 + g.lastDayMoves, "the +20 comes only once");
        }
    }
    CHECK(festivals > 0 && quakes > 0, "both new events happen");

    // Deep Water.
    game_new(&g, 5);
    int plain[MAX_TIER + 1], deep[MAX_TIER + 1];
    for (int t = 1; t <= MAX_TIER; t++) plain[t] = game_iceberg_slow(&g, t);
    g.deepWater = 1;
    for (int t = 1; t <= MAX_TIER; t++) {
        deep[t] = game_iceberg_slow(&g, t);
        int want = plain[t] * 125 / 100 > 85 ? 85 : plain[t] * 125 / 100;
        CHECK(deep[t] == want, "Deep Water: icebergs slow 25% more");
        CHECK(game_frost_slow(&g, t) == plain[t], "Ice Cats are unchanged");
    }
    int offered = 0, again = 0;
    for (int k = 0; k < 2000; k++) {
        game_new(&g, 40000u + k);
        if (k & 1) g.deepWater = 1;
        g.day = WEEK; empty_night(&g, &cl);
        for (int i = 0; i < g.nOffered; i++) if (g.offered[i].perk == P_DEEP_WATER) {
            if (g.deepWater) again++;
            else if (!offered++) { game_choose_perk(&g, i, &log); CHECK(g.deepWater == 1, "Deep Water taken"); }
        }
    }
    CHECK(offered > 0 && again == 0, "Deep Water is offered, and only until you have it");
}
int main(void) {
    test_new_game_is_stable();
    test_tower_range();
    test_swap_merges_into_moved_tile();
    test_heal_and_door();
    test_undefended_night_hurts();
    test_lancers_hold();
    test_boss_and_perk();
    test_damage_by_class();
    test_rat_king();
    test_run_stats();
    test_enemy_health();
    test_waves_keep_growing();
    test_moves_by_defense();
    test_level4_and_placement();
    test_events_last_the_week();
    test_one_event_per_week();
    test_hearts_reward_and_cap();
    test_toss_from_edges();
    test_icebergs();
    test_bonus_changes();
    test_burst_on_full_field();
    test_night_over_on_full_log();
    test_new_events_and_deep_water();
    int days[40], sum = 0;
    for (int i = 0; i < 40; i++) { days[i] = greedy_bot((uint32_t)(i + 1) * 7919u); sum += days[i]; }
    qsort(days, 40, sizeof(int), cmp);
    CHECK(eventProblems == 0, "one event per week, lasting until the boss");
    printf("bot weeks with an event: %d, problems: %d\n", eventWeeks, eventProblems);
    printf("greedy bot: median day %d, mean %.1f, min %d, max %d\n", days[20], sum / 40.0, days[0], days[39]);
    printf("sizeof(Game) = %zu bytes\n", sizeof(Game));
    printf(failures ? "%d FAILURES\n" : "all tests passed\n", failures);
    return failures ? 1 : 0;
}
