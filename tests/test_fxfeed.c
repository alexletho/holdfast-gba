// Host tests for fxfeed.c (merge and poof) and weather.c (Storm).
#include "fxfeed.h"
#include "layout.h"
#include "puppet.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, msg); failures++; } } while (0)

static Fx FX;
static BoardAnim BA;
static Game G;

static int live_flips(const Fx *fx, int kind) {
    int n = 0;
    for (int i = 0; i < FX_FLIPS; i++) n += fx->f[i].live && fx->f[i].kind == kind;
    return n;
}
static int live_kind(const Fx *fx, int kind, int prio) {
    int n = 0;
    for (int i = 0; i < fx->n; i++) n += fx->p[i].kind == kind && fx->p[i].prio == prio;
    return n;
}

static void test_fxfeed_merge(void) {
    fx_reset(&FX);
    memset(&BA, 0, sizeof BA);
    BA.board[2][3] = (Tile){77, K_SENTRY, 2};
    BA.pops[0] = (PopMark){77, 100}; BA.nPops = 1;
    fxfeed_day(&FX, &BA, 99);
    CHECK(live_flips(&FX, FXF_MERGE) == 0, "nothing before the pop frame");
    fxfeed_day(&FX, &BA, 100);
    CHECK(live_flips(&FX, FXF_MERGE) == 1, "one merge flip at the pop frame");
    const Flip *f = 0;
    for (int i = 0; i < FX_FLIPS; i++) if (FX.f[i].live) f = &FX.f[i];
    CHECK(f && f->x == cell_x(3) + CELLPX / 2 && f->y == cell_y(2) + CELLPX / 2, "at the cell's centre");
    CHECK(live_kind(&FX, FXP_SPARK, FXPRIO_DECOR) >= 6, "a spark burst, decorative");
    int sparks = FX.n;
    fxfeed_day(&FX, &BA, 100);
    CHECK(live_flips(&FX, FXF_MERGE) == 1 && FX.n == sparks, "the same frame twice adds nothing");
    fxfeed_day(&FX, &BA, 101);
    CHECK(live_flips(&FX, FXF_MERGE) == 1, "a later frame adds nothing");
}

static void test_fxfeed_merge_after_pause(void) {
    fx_reset(&FX);
    memset(&BA, 0, sizeof BA);
    BA.board[2][3] = (Tile){77, K_SENTRY, 2};
    BA.pops[0] = (PopMark){77, 100}; BA.nPops = 1;
    fxfeed_day(&FX, &BA, 99);
    fxfeed_day(&FX, &BA, 105);   // frames 100..104 passed unseen (pause or help)
    CHECK(live_flips(&FX, FXF_MERGE) == 1, "a skipped pop frame still fires, once");
    fxfeed_day(&FX, &BA, 106);
    CHECK(live_flips(&FX, FXF_MERGE) == 1, "and not again");
    fx_reset(&FX);
    fxfeed_day(&FX, &BA, 100 + 25);
    CHECK(live_flips(&FX, FXF_MERGE) == 0 && FX.n == 0, "a stale pop never fires");
    int fired = 0;
    for (uint32_t f = 100; f < 140; f++) {
        int before = live_flips(&FX, FXF_MERGE);
        fxfeed_day(&FX, &BA, f); fx_step(&FX, f);
        fired += live_flips(&FX, FXF_MERGE) > before;
    }
    CHECK(fired == 1 && live_flips(&FX, FXF_MERGE) == 0, "frame by frame it fires once and never again after its flip ends");
}

// The merged piece falls inside the pop window: its cell empties and a fall write names another cell. No second flash.
static void test_fxfeed_merge_once_when_piece_falls(void) {
    fx_reset(&FX);
    memset(&BA, 0, sizeof BA);
    BA.board[2][3] = (Tile){77, K_SENTRY, 2};
    BA.pops[0] = (PopMark){77, 100}; BA.nPops = 1;
    fxfeed_day(&FX, &BA, 100);
    int n = FX.n;
    CHECK(live_flips(&FX, FXF_MERGE) == 1 && n > 0, "one flash and its sparks");
    BA.board[2][3].id = 0;
    BA.writes[0].x = 3; BA.writes[0].y = 4; BA.writes[0].t = (Tile){77, K_SENTRY, 2}; BA.nWrites = 1;
    fxfeed_day(&FX, &BA, 104);
    CHECK(live_flips(&FX, FXF_MERGE) == 1 && FX.n == n, "the fall does not fire a second flash or burst");
}

// Poofs come from this frame's combat events, made and consumed inside one play frame: they cannot be skipped.
static void test_fxfeed_poof(void) {
    fx_reset(&FX);
    CEvent ev[4];
    memset(ev, 0, sizeof ev);
    for (int i = 0; i < 3; i++) ev[i] = (CEvent){CE_DIED, 0, 0, E_GRUNT, (int8_t)(i * 2), 0, (uint16_t)(10 + i), 3 * 65536, 0};
    ev[3] = (CEvent){CE_SHOT, K_SENTRY, 1, 0, 1, 1, 0, 0, 0};
    fxfeed_night(&FX, &G, ev, 4, 50);
    CHECK(live_flips(&FX, FXF_POOF) == 3, "three deaths, three poofs");
    CHECK(live_kind(&FX, FXP_DUST, FXPRIO_DECOR) == 18, "six dust each");
    int ok = 0;
    for (int i = 0; i < FX_FLIPS; i++) if (FX.f[i].live && FX.f[i].x == cell_x(4) + CELLPX / 2 && FX.f[i].y == depth_y(3 * 65536) + 2) ok = 1;
    CHECK(ok, "a poof sits at its mouse");
}

static void storm_run(int night, int frames, Fx *fx, Weather *w, int *rain, float *maxFlash, int *starts, uint32_t *minGap) {
    memset(&G, 0, sizeof G);
    G.event = EVT_STORM;
    G.phase = night ? PH_NIGHT : PH_DAY;
    fx_reset(fx); weather_reset(w);
    uint32_t last = 0;
    *maxFlash = 0; *starts = 0; *minGap = 0xFFFFFFFFu;
    for (uint32_t f = 1; f <= (uint32_t)frames; f++) {
        uint32_t before = w->flashStart;
        weather_step(w, fx, &G, night, false, f);
        fx_step(fx, f);
        if (w->flashStart != before) {
            if (last && f - last < *minGap) *minGap = f - last;
            last = f; (*starts)++;
        }
        float a = weather_flash(w, f);
        if (a > *maxFlash) *maxFlash = a;
    }
    *rain = live_kind(fx, FXP_RAIN, FXPRIO_WEATHER);
}

static void test_weather_storm_rain(void) {
    static Fx a, b; static Weather w; int rn, rd, st; float mf; uint32_t gap;
    storm_run(1, 300, &a, &w, &rn, &mf, &st, &gap);
    storm_run(0, 300, &b, &w, &rd, &mf, &st, &gap);
    CHECK(rn == WEATHER_RAIN_NIGHT, "night rain is the 40 streaks");
    CHECK(rn >= 20 && rn <= 60, "night rain count in 20..60");
    CHECK(rd > 0 && rd * 2 <= rn, "day rain is at most half of the night's");
    int slanted = 0;
    for (int i = 0; i < a.n; i++) slanted += a.p[i].vx != 0 && a.p[i].prio == FXPRIO_WEATHER;
    CHECK(slanted == a.n, "all rain is slanted weather");
}

static void test_weather_flash_gap(void) {
    static Fx fx; static Weather w; int rain, st; float mf; uint32_t gap;
    storm_run(1, 1200, &fx, &w, &rain, &mf, &st, &gap);
    CHECK(st >= 3, "lightning strikes now and then");
    CHECK(gap >= WEATHER_FLASH_GAP, "no two flashes closer than 120 frames");
    CHECK(mf > 0.2f && mf <= 0.35f, "flash alpha never above 0.35");
    CHECK(w.event == EVT_STORM, "still a storm");
    G.event = EVT_NONE;
    weather_step(&w, &fx, &G, true, false, 1201);
    CHECK(weather_flash(&w, 1201) == 0 && weather_flash(&w, w.flashStart) == 0, "no flash without a storm, even inside the last one's window");
}

// Storm -> other -> Storm must not shorten the gap.
static void test_weather_flash_gap_across_events(void) {
    static Fx fx; static Weather w;
    memset(&G, 0, sizeof G);
    fx_reset(&fx); weather_reset(&w);
    uint32_t last = 0, minGap = 0xFFFFFFFFu; int starts = 0;
    for (uint32_t f = 1; f <= 3000; f++) {
        G.event = (f % 90 < 60) ? EVT_STORM : EVT_NONE;   // 60 frames of storm, 30 without
        uint32_t before = w.flashStart;
        weather_step(&w, &fx, &G, true, false, f);
        if (w.flashStart != before) { if (last && f - last < minGap) minGap = f - last; last = f; starts++; }
    }
    CHECK(starts >= 5, "strikes happen across the changes");
    CHECK(minGap >= WEATHER_FLASH_GAP, "the gap holds across event changes");
}

static Mover mover(Tile t, int x0, int y0, int x1, int y1, int dur, int ease, int style, uint32_t start) {
    return (Mover){t, (int16_t)x0, (int16_t)y0, (int16_t)x1, (int16_t)y1, 0, (uint8_t)dur, (uint8_t)ease, 0, -1, -1, start, (uint8_t)style};
}
static int count_kind(const Fx *fx, int kind) {
    int n = 0;
    for (int i = 0; i < fx->n; i++) n += fx->p[i].kind == kind;
    return n;
}

static void test_fxfeed_chest_coins(void) {
    fx_reset(&FX);
    memset(&BA, 0, sizeof BA);
    BA.movers[0] = mover((Tile){91, K_CACHE, 2}, cell_x(2), cell_y(1), cell_x(2), cell_y(1), 12, 0, 2, 200);
    BA.nMovers = 1;
    fxfeed_day(&FX, &BA, 199);
    CHECK(live_flips(&FX, FXF_CHEST) == 0 && count_kind(&FX, FXP_COIN) == 0, "nothing before the lid flips");
    fxfeed_day(&FX, &BA, 200);
    CHECK(live_flips(&FX, FXF_CHEST) == 1, "one chest flipbook");
    CHECK(count_kind(&FX, FXP_COIN) == 8, "eight coins");
    fxfeed_day(&FX, &BA, 200);
    fxfeed_day(&FX, &BA, 203);
    CHECK(live_flips(&FX, FXF_CHEST) == 1 && count_kind(&FX, FXP_COIN) == 8, "once, not again on later frames");
    // They fly up first, then arrive at the moves counter side of the screen's bottom.
    float topY = 1e9f, endX = 0, endY = 0;
    int n = 0;
    for (uint32_t f = 200; f < 260; f++) {
        fx_step(&FX, f);
        for (int i = 0; i < FX.n; i++) if (FX.p[i].kind == FXP_COIN) { if (FX.p[i].y < topY) topY = FX.p[i].y; endX = FX.p[i].x; endY = FX.p[i].y; n++; }
    }
    CHECK(topY < cell_y(1) + 16 - 10, "the coins rise first");
    CHECK(n > 0 && endY > 200 && endY < 260 && endX > 150 && endX < 250, "and end near x 200, y 240");
    // A skipped frame (pause) still fires, once.
    fx_reset(&FX);
    fxfeed_day(&FX, &BA, 206);
    fxfeed_day(&FX, &BA, 207);
    CHECK(live_flips(&FX, FXF_CHEST) == 1 && count_kind(&FX, FXP_COIN) == 8, "a skipped frame still fires, once");
    fx_reset(&FX);
    fxfeed_day(&FX, &BA, 200 + 25);
    CHECK(FX.n == 0 && live_flips(&FX, FXF_CHEST) == 0, "a stale open never fires");
}

static void test_fxfeed_toss_splash(void) {
    fx_reset(&FX);
    memset(&BA, 0, sizeof BA);
    BA.movers[0] = mover((Tile){92, K_SENTRY, 0}, cell_x(3), cell_y(4), cell_x(3), BA_SCREEN_H + 8, 16, 2, 0, 300);
    BA.nMovers = 1;
    uint32_t at = boardanim_mover_splash(&BA.movers[0]);
    CHECK(at == 300 + BA_TOSS_SHOWN, "the splash frame is the last one drawn");
    fxfeed_day(&FX, &BA, at - 1);
    CHECK(live_flips(&FX, FXF_SPLASH) == 0, "no splash before the sea");
    fxfeed_day(&FX, &BA, at);
    CHECK(live_flips(&FX, FXF_SPLASH) == 1, "a splash at the end frame");
    fxfeed_day(&FX, &BA, at);
    fxfeed_day(&FX, &BA, at + 1);
    CHECK(live_flips(&FX, FXF_SPLASH) == 1, "once");
    int fired = 0;
    fx_reset(&FX);
    for (uint32_t f = at - 2; f < at + 40; f++) {
        int before = live_flips(&FX, FXF_SPLASH);
        fxfeed_day(&FX, &BA, f); fx_step(&FX, f);
        fired += live_flips(&FX, FXF_SPLASH) > before;
    }
    CHECK(fired == 1, "frame by frame: once, never again after its flip ends");
    fx_reset(&FX);
    BA.movers[0] = mover((Tile){93, K_SENTRY, 0}, cell_x(6), cell_y(2), BA_SCREEN_W + 8, cell_y(2), 16, 2, 0, 300);
    fxfeed_day(&FX, &BA, 312);
    CHECK(live_flips(&FX, FXF_SPLASH) == 0, "a toss off the side makes none");
}

static void test_fxfeed_heal_heart_and_bonus(void) {
    fx_reset(&FX);
    memset(&BA, 0, sizeof BA);
    BA.movers[0] = mover((Tile){94, K_SENTRY, 0}, cell_x(4), cell_y(1), cell_x(4), cell_y(WALL_ROW), 12, 0, 1, 400);
    BA.nMovers = 1;
    fxfeed_day(&FX, &BA, 400);
    CHECK(count_kind(&FX, FXP_HEART) == 0, "the heart waits for the Yarn to reach the wall");
    fxfeed_day(&FX, &BA, 411);
    CHECK(count_kind(&FX, FXP_HEART) == 1, "a heart pops up at the wall slot");
    CHECK(FX.p[0].x == cell_x(4) + CELLPX / 2, "over its slot");
    fxfeed_day(&FX, &BA, 411); fxfeed_day(&FX, &BA, 412);
    CHECK(count_kind(&FX, FXP_HEART) == 1, "once");
    {   // the pop is readable: on screen for its whole life (the sprite is about 16 px, half 8 at full size), seen for 20+ frames
        fx_reset(&FX);
        fxfeed_day(&FX, &BA, 411);
        const float half = 8.0f;
        int visible = 0, frames = 0; bool onscreen = true;
        for (uint32_t f = 412; f < 460; f++) {
            fx_step(&FX, f);
            for (int i = 0; i < FX.n; i++) {
                const Particle *p = &FX.p[i];
                if (p->kind != FXP_HEART) continue;
                float u = (float)(f - p->start) / (float)p->life, a = p->a0 + (p->a1 - p->a0) * u, s = p->s0 + (p->s1 - p->s0) * u;
                frames++;
                if (p->y - half * s < 0 || p->x - half * s < 0 || p->x + half * s > 400 || p->y + half * s > 240) onscreen = false;
                if (a > 0.3f) visible++;
            }
        }
        CHECK(frames >= 30 && onscreen, "the heart stays on screen its whole life");
        CHECK(visible >= 20, "the heart is clearly visible for 20+ frames");
    }
    fx_reset(&FX);
    memset(&BA, 0, sizeof BA);
    BA.bonus[0] = (BonusMark){3, 2, 500}; BA.nBonus = 1;
    fxfeed_day(&FX, &BA, 499);
    CHECK(FX.n == 0, "no sparks before the bonus");
    fxfeed_day(&FX, &BA, 500);
    int sparks = count_kind(&FX, FXP_SPARK);
    CHECK(sparks >= 4 && FX.p[0].x == cell_x(3) + CELLPX / 2, "a spark burst at the cell");
    fxfeed_day(&FX, &BA, 500); fxfeed_day(&FX, &BA, 503);
    CHECK(count_kind(&FX, FXP_SPARK) == sparks, "once");
}

// ---- Night effects: wall bites, the Rat King's steps and burst, the red lane warning ----
static void test_fxfeed_basehit_shake(void) {
    fx_reset(&FX);
    CEvent ev = {CE_BASEHIT, 0, 0, E_GRUNT, 2, 0, 5, 3 * 65536, 1};
    fxfeed_night(&FX, &G, &ev, 1, 80);
    CHECK(FX.shakeAmp == 2.0f && FX.shakeLen == 8 && FX.shakeStart == 80, "a wall bite shakes 2 px for 8 frames");
    CHECK(live_flips(&FX, FXF_DUST) == 1, "one dust flipbook");
    int at = 0;
    for (int i = 0; i < FX_FLIPS; i++) if (FX.f[i].live && FX.f[i].kind == FXF_DUST && FX.f[i].x == cell_x(2) + CELLPX / 2 && FX.f[i].y <= WALLH) at = 1;
    CHECK(at, "at the wall above the lane");
    CHECK(count_kind(&FX, FXP_DUST) == 4, "four dust particles");
    int falling = 1;
    for (int i = 0; i < FX.n; i++) if (FX.p[i].ay <= 0) falling = 0;
    CHECK(falling, "falling");
}

static void test_fxfeed_boss_step_shake(void) {
    fx_reset(&FX);
    memset(&G, 0, sizeof G);
    G.nEnemies = 1; G.enemies[0].type = E_BOSS; G.enemies[0].id = 9; G.enemies[0].col = 3;
    int steps = 0;
    for (uint32_t f = 1000; f < 1056; f++) {
        FX.shakeAmp = 0; FX.shakeLen = 0;
        fxfeed_night(&FX, &G, NULL, 0, f);
        bool foot = puppet_mouse_footfall(E_BOSS, 9, f);
        CHECK((FX.shakeAmp > 0) == foot, "a step shakes exactly on a footfall");
        if (foot) { steps++; CHECK(FX.shakeAmp == 1.0f && FX.shakeLen == 4, "1 px for 4 frames"); }
    }
    CHECK(steps == 4, "two footfalls per 28-frame stride");
    CHECK(!puppet_mouse_footfall(E_GRUNT, 9, 1007) && !puppet_mouse_footfall(E_BRUTE, 9, 1007), "only the Rat King stomps");
    G.enemies[0].type = E_BRUTE;
    FX.shakeAmp = 0; FX.shakeLen = 0;
    for (uint32_t f = 1000; f < 1056; f++) fxfeed_night(&FX, &G, NULL, 0, f);
    CHECK(FX.shakeAmp == 0, "other mice do not shake the field");
}

static void test_fxfeed_burst_flash(void) {
    fx_reset(&FX);
    CEvent ev = {CE_BURST, 0, 0, E_BOSS, 3, 0, 7, 3 * 65536, 0};
    CHECK(fx_flash_alpha(&FX, 100) == 0, "no flash before");
    fxfeed_night(&FX, &G, &ev, 1, 100);
    float mx = 0, prev = 1;
    int mono = 1;
    for (uint32_t f = 100; f < 112; f++) {
        float a = fx_flash_alpha(&FX, f);
        if (a > mx) mx = a;
        if (a > prev + 1e-6f) mono = 0;
        prev = a;
    }
    CHECK(mx > 0.3f && mx <= 0.5f, "the white flash is strong but at most 0.5");
    CHECK(mono, "and only fades");
    CHECK(fx_flash_alpha(&FX, 112) == 0 && fx_flash_alpha(&FX, 200) == 0, "gone after 12 frames");
    CHECK(FX.shakeAmp == 4.0f && FX.shakeLen == 20, "a 4 px shake for 20 frames");
    CHECK(count_kind(&FX, FXP_SPARK) >= 12, "a spark burst");
    fx_flash(&FX, 9.0f, 12, 300);
    CHECK(fx_flash_alpha(&FX, 300) <= 0.5f, "the flash is clamped to 0.5");
}

// A full pool reuses slots anywhere in the array: the Rat King's burst sparks must still all come out gold, additive, with gravity.
static void test_fxfeed_burst_full_pool(void) {
    fx_reset(&FX);
    for (int i = 0; i < FX_CAP; i++) {   // a full pool of decorative dust, so every spark replaces one somewhere
        Particle *p = fx_spawn(&FX, FXP_DUST, FXPRIO_DECOR, 50);
        CHECK(p != NULL, "the pool fills");
        FX.cursor = (i * 7919) % FX_CAP;   // scatter the eviction scan: victims are not the last slots
    }
    CHECK(FX.n == FX_CAP, "full");
    CEvent ev = {CE_BURST, 0, 0, E_BOSS, 3, 0, 7, 3 * 65536, 0};
    fxfeed_night(&FX, &G, &ev, 1, 100);
    int sparks = 0, gold = 0;
    for (int i = 0; i < FX.n; i++) {
        const Particle *p = &FX.p[i];
        if (p->kind != FXP_SPARK) continue;
        sparks++;
        if (p->color == 0xFFE8A0u && p->add && p->ay > 0.04f) gold++;
    }
    CHECK(sparks >= 12, "the burst's sparks are in the full pool");
    CHECK(gold == sparks, "every spark is gold, additive and falling");
}

static void test_fxfeed_4x_deaths(void) {
    fx_reset(&FX);
    static CEvent ev[4 * MAX_CEVENTS];
    for (int i = 0; i < 4 * MAX_CEVENTS; i++) ev[i] = (CEvent){CE_DIED, 0, 0, E_GRUNT, (int8_t)(i % BW), 0, (uint16_t)(100 + i), (int32_t)((i % 5) * 65536), 0};
    fxfeed_night(&FX, &G, ev, 4 * MAX_CEVENTS, 500);
    CHECK(FX.n <= FX_CAP, "the pool holds");
    int live = live_flips(&FX, FXF_POOF);
    CHECK(live > 0 && live <= 24, "well under the 64-slot flips ring");
    int newest = 0;
    int last = 4 * MAX_CEVENTS - 1;
    for (int i = 0; i < FX_FLIPS; i++)
        if (FX.f[i].live && FX.f[i].kind == FXF_POOF && FX.f[i].x == cell_x(last % BW) + CELLPX / 2 && FX.f[i].y == depth_y((last % 5) * 65536) + 2) newest = 1;
    CHECK(newest, "the newest poof is live");
}

static void test_fxfeed_lane_warning(void) {
    float lo = 1, hi = 0;
    for (uint32_t f = 0; f < 600; f++) {
        float a = fxfeed_lane_warning(f);
        if (a < lo) lo = a;
        if (a > hi) hi = a;
    }
    CHECK(hi <= 0.15f && hi > 0.12f, "a red tint of at most 0.15");
    CHECK(lo > 0.05f && lo < hi - 0.03f, "pulsing slowly, never off");
    CHECK(fxfeed_lane_warning(0) != fxfeed_lane_warning(30), "it moves");
    CHECK(fabsf(fxfeed_lane_warning(1) - fxfeed_lane_warning(0)) < 0.01f, "slowly");
}

// The screen moves in whole pixels: every Rat King footfall must show, on the footfall frame and the next.
static void test_fxfeed_step_visible(void) {
    memset(&G, 0, sizeof G);
    G.nEnemies = 1; G.enemies[0].type = E_BOSS; G.enemies[0].id = 4; G.enemies[0].col = 2;
    int found = 0;
    for (uint32_t f = 2000; found < 20 && f < 2400; f++) {
        if (!puppet_mouse_footfall(E_BOSS, 4, f)) continue;
        fx_reset(&FX);
        fxfeed_night(&FX, &G, NULL, 0, f);
        int dx, dy, dx2, dy2;
        fx_shake_pixels(&FX, f, &dx, &dy);
        fx_shake_pixels(&FX, f + 1, &dx2, &dy2);
        CHECK(dx || dy, "the footfall frame moves the screen");
        CHECK(dx2 || dy2, "and the next frame");
        CHECK(abs(dx) <= 1 && abs(dy) <= 1, "by one pixel");
        found++;
    }
    CHECK(found == 20, "twenty footfalls checked");
    fx_reset(&FX);
    fx_shake_pixels(&FX, 5, &found, &found);
    CHECK(found == 0, "no shake, no move");
    fx_shake(&FX, 4, 20, 10);
    int dx, dy;
    fx_shake_pixels(&FX, 10, &dx, &dy);
    CHECK(abs(dx) <= 4 && abs(dy) <= 4, "a big shake stays within 4 px");
}


// ---- Shots: a trail along the path, an impact burst, and each family's own flourish ----
static int live_tag(const Fx *fx, int kind, int tag) {
    int n = 0;
    for (int i = 0; i < fx->n; i++) n += fx->p[i].kind == kind && fx->p[i].tag == tag;
    return n;
}
static CEvent shot_ev(int kind, int x, int y, int lane) {
    CEvent e; memset(&e, 0, sizeof e);
    e.type = CE_SHOT; e.kind = (uint8_t)kind; e.tier = 1; e.x = (int8_t)x; e.y = (int8_t)y; e.enemyId = 5; e.ey = 3 << 16; e.value = (int16_t)lane;
    return e;
}

static void test_fxfeed_shot_kinds(void) {
    memset(&G, 0, sizeof G);
    CEvent e;
    fx_reset(&FX);
    e = shot_ev(K_SENTRY, 2, 3, 2);
    fxfeed_night(&FX, &G, &e, 1, 50);
    CHECK(live_kind(&FX, FXP_RING, FXPRIO_DECOR) == 1, "Tower Cat: one ring pulse");
    for (int i = 0; i < FX.n; i++) if (FX.p[i].kind == FXP_RING) CHECK(FX.p[i].life == 10 && FX.p[i].s1 > FX.p[i].s0, "the ring expands over 10 frames");
    int trail = live_tag(&FX, FXP_SPARK, FXFEED_TRAIL_TAG);
    CHECK(trail >= 3 && trail <= 5, "a trail of 3-5");
    CHECK(live_tag(&FX, FXP_SPARK, FXFEED_IMPACT_TAG) == 5, "an impact burst of 5 sparks");
    for (int i = 0; i < FX.n; i++) if (FX.p[i].tag == FXFEED_TRAIL_TAG) CHECK(FX.p[i].prio == FXPRIO_DECOR, "trail is decorative");

    fx_reset(&FX);
    e = shot_ev(K_LAUNCHER, 2, 3, 2);
    fxfeed_night(&FX, &G, &e, 1, 50);
    int found = 0;
    for (int i = 0; i < FX.n; i++) if (FX.p[i].kind == FXP_MUZZLE) { found++; CHECK(FX.p[i].prio == FXPRIO_GLOW && FX.p[i].add && FX.p[i].life == 3, "Gun Cat: an additive glow muzzle flash for 3 frames"); }
    CHECK(found == 1, "one muzzle flash");
    CHECK(live_kind(&FX, FXP_RING, FXPRIO_DECOR) == 0, "no ring for the Gun Cat");

    fx_reset(&FX);
    e = shot_ev(K_LANCER, 2, 3, 2);
    fxfeed_night(&FX, &G, &e, 1, 50);
    CHECK(live_tag(&FX, FXP_SPARK, FXFEED_TRAIL_TAG) >= 3, "Archer Cat: an arrow trail");
    CHECK(live_kind(&FX, FXP_MUZZLE, FXPRIO_GLOW) == 0 && live_kind(&FX, FXP_RING, FXPRIO_DECOR) == 0, "and no flourish of the others");

    fx_reset(&FX);
    e = shot_ev(K_FROST, 2, 3, 2);
    fxfeed_night(&FX, &G, &e, 1, 50);
    CHECK(live_kind(&FX, FXP_SNOW, FXPRIO_DECOR) == 4, "Ice Cat: 4 snow particles");

    fx_reset(&FX);   // events out of range are ignored
    e = shot_ev(K_SENTRY, 2, 3, BW);
    fxfeed_night(&FX, &G, &e, 1, 50);
    CHECK(FX.n == 0, "a shot at no lane adds nothing");
}

// Where the shot sprite is drawn `age` frames after the event (fieldview.c: from the cat to the target's depth, SHOT_FRAMES long).
static void sprite_at(const CEvent *e, int age, float *x, float *y) {
    float f = (float)age / SHOT_FRAMES;
    float x0 = (float)(cell_x(e->x) + CELLPX / 2), y0 = (float)(cell_y(e->y) + CELLPX / 2);
    float x1 = (float)(cell_x(e->value) + CELLPX / 2), y1 = (float)depth_y(e->ey);
    *x = x0 + (x1 - x0) * f; *y = y0 + (y1 - y0) * f;
}

static void test_fxfeed_shot_sync(void) {
    memset(&G, 0, sizeof G);
    for (int kind = K_SENTRY; kind <= K_FROST; kind++) {
        fx_reset(&FX);
        CEvent e = shot_ev(kind, 0, 4, 4);
        fxfeed_night(&FX, &G, &e, 1, 100);
        int nImpact = 0, nTrail = 0;
        float ix, iy; sprite_at(&e, SHOT_FRAMES, &ix, &iy);
        for (int i = 0; i < FX.n; i++) {
            const Particle *p = &FX.p[i];
            if (p->tag == FXFEED_IMPACT_TAG) {
                nImpact++;
                CHECK(p->start == 100 + SHOT_FRAMES, "impact starts when the sprite arrives");
                CHECK(fabsf(p->x - ix) < 0.01f && fabsf(p->y - iy) < 0.01f, "impact is at the landing point");
            }
            if (p->tag == FXFEED_TRAIL_TAG) {
                nTrail++;
                int age = (int)(p->start - 100);
                float sx, sy; sprite_at(&e, age, &sx, &sy);
                CHECK(age >= 1 && age < SHOT_FRAMES, "a trail spark starts after the shot leaves and before it lands");
                CHECK(fabsf(p->x - sx) < 3.0f && fabsf(p->y - sy) < 3.0f, "a trail spark sits where the sprite is when it appears (never ahead)");
            }
        }
        CHECK(nImpact == 5 && nTrail >= 3, "impact and trail present");
        // Nothing is visible early: at the event frame the pending particles are not stepped, aged or counted as moved.
        float x0 = 0; for (int i = 0; i < FX.n; i++) if (FX.p[i].tag == FXFEED_IMPACT_TAG) x0 = FX.p[i].x;
        for (uint32_t f = 100; f < 100 + SHOT_FRAMES - 1; f++) fx_step(&FX, f);
        int live = 0; float x1 = -1;
        for (int i = 0; i < FX.n; i++) if (FX.p[i].tag == FXFEED_IMPACT_TAG) { live++; x1 = FX.p[i].x; }
        CHECK(live == 5, "pending impact sparks survive stepping before their start");
        CHECK(x1 == x0, "and do not move before their start");
        // and in order: the trail sparks start one frame apart along the path
        int last = 0;
        for (int a = 1; a < SHOT_FRAMES; a++) {
            int c = 0;
            for (int i = 0; i < FX.n; i++) c += FX.p[i].tag == FXFEED_TRAIL_TAG && (int)(FX.p[i].start - 100) == a;
            CHECK(c <= 1, "at most one trail spark per frame");
            if (c) { CHECK(a > last, "trail sparks in path order"); last = a; }
        }
    }
}

static void test_fxfeed_shot_archer(void) {
    memset(&G, 0, sizeof G);
    CEvent e = shot_ev(K_LANCER, 2, 3, 2), o = shot_ev(K_SENTRY, 2, 3, 2);
    fx_reset(&FX); fxfeed_night(&FX, &G, &e, 1, 10);
    int arrow = live_tag(&FX, FXP_SPARK, FXFEED_TRAIL_TAG);
    fx_reset(&FX); fxfeed_night(&FX, &G, &o, 1, 10);
    int plain = live_tag(&FX, FXP_SPARK, FXFEED_TRAIL_TAG);
    CHECK(arrow > plain && arrow <= 5, "the arrow trail is a denser streak than the generic one");
}

static void test_fxfeed_shot_pool(void) {
    memset(&G, 0, sizeof G);
    CEvent e = shot_ev(K_SENTRY, 2, 3, 2);
    fx_reset(&FX);
    for (int i = 0; i < FX_CAP; i++) { Particle *p = fx_spawn(&FX, FXP_RAIN, FXPRIO_WEATHER, 1); p->life = 500; }
    fxfeed_night(&FX, &G, &e, 1, 5);
    CHECK(FX.n == FX_CAP && live_tag(&FX, FXP_SPARK, FXFEED_TRAIL_TAG) >= 3 && live_tag(&FX, FXP_SPARK, FXFEED_IMPACT_TAG) == 5,
          "a full pool of weather gives way to the trail and impact");
    fx_reset(&FX);
    for (int i = 0; i < FX_CAP; i++) { Particle *p = fx_spawn(&FX, FXP_GLOW, FXPRIO_GLOW, 1); p->life = 500; }
    fxfeed_night(&FX, &G, &e, 1, 5);
    CHECK(live_kind(&FX, FXP_GLOW, FXPRIO_GLOW) == FX_CAP && live_tag(&FX, FXP_SPARK, FXFEED_TRAIL_TAG) == 0 && live_tag(&FX, FXP_SPARK, FXFEED_IMPACT_TAG) == 0,
          "a pool of glows is not evicted for decorative sparks");
    // A same-frame death poof keeps its own particles: the shot only marks what it spawned
    fx_reset(&FX);
    for (int i = 0; i < FX_CAP; i++) { Particle *p = fx_spawn(&FX, FXP_RAIN, FXPRIO_WEATHER, 1); p->life = 500; }
    CEvent ev[2] = {shot_ev(K_SENTRY, 2, 3, 2), shot_ev(K_SENTRY, 1, 3, 1)};
    ev[1].type = CE_BURST; ev[1].x = 1; ev[1].ey = 2 << 16;
    fxfeed_night(&FX, &G, ev, 2, 5);
    CHECK(live_tag(&FX, FXP_SPARK, FXFEED_IMPACT_TAG) == 5, "exactly the shot's own five impact sparks are tagged");
    int plainSparks = 0;
    for (int i = 0; i < FX.n; i++) if (FX.p[i].kind == FXP_SPARK && FX.p[i].tag == 0) { plainSparks++; CHECK(FX.p[i].life >= 20, "burst sparks keep their own life"); }
    CHECK(plainSparks == 14, "the Rat King burst's 14 sparks are untouched");
}

static void test_fxfeed_shot_rate(void) {
    memset(&G, 0, sizeof G);
    for (int pi = 0; pi < 2; pi++)
    for (int kind = K_SENTRY; kind <= K_FROST; kind++) {
        int period = pi ? 3 : 10;
        fx_reset(&FX);
        int worst = 0, worstAll = 0;
        for (uint32_t f = 1; f <= 600; f++) {
            if (f % period == 1) { CEvent e = shot_ev(kind, 2, 3, 2); fxfeed_night(&FX, &G, &e, 1, f); }
            else fxfeed_night(&FX, &G, NULL, 0, f);
            fx_step(&FX, f);
            int t = live_tag(&FX, FXP_SPARK, FXFEED_TRAIL_TAG);
            if (t > worst) worst = t;
            if (FX.n > worstAll) worstAll = FX.n;
        }
        CHECK(worst <= 20, "one cat firing every 10 (and every 3) frames keeps at most 20 live trail particles");
        CHECK(worst >= 3, "and the trail does show");
        CHECK(worstAll <= (pi ? 80 : 40), "and the whole of its effects stay small");
    }
}

int test_fxfeed_run(void) {
    test_fxfeed_merge();
    test_fxfeed_merge_after_pause();
    test_fxfeed_merge_once_when_piece_falls();
    test_fxfeed_poof();
    test_fxfeed_chest_coins();
    test_fxfeed_toss_splash();
    test_fxfeed_heal_heart_and_bonus();
    test_fxfeed_basehit_shake();
    test_fxfeed_boss_step_shake();
    test_fxfeed_burst_flash();
    test_fxfeed_burst_full_pool();
    test_fxfeed_4x_deaths();
    test_fxfeed_shot_kinds();
    test_fxfeed_shot_sync();
    test_fxfeed_shot_archer();
    test_fxfeed_shot_pool();
    test_fxfeed_shot_rate();
    test_fxfeed_lane_warning();
    test_fxfeed_step_visible();
    test_weather_storm_rain();
    test_weather_flash_gap();
    test_weather_flash_gap_across_events();
    return failures;
}
