// Host tests for weather.c: every event's look, the end of an event, the idle switch and where fog sits.
#include "weather.h"
#include "layout.h"
#include <stdio.h>
#include <string.h>

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, msg); failures++; } } while (0)

static Fx FX;
static Weather W;
static Game G;

static void setup(int event, int night) {
    memset(&G, 0, sizeof G);
    G.event = (uint8_t)event;
    G.phase = night ? PH_NIGHT : PH_DAY;
    G.board[2][3] = (Tile){1, K_CACHE, 1};   // one chest, for the glints
    G.board[1][1] = (Tile){2, K_SENTRY, 1};
    fx_reset(&FX); weather_reset(&W);
}
static int run(int event, int night, int idle, int frames) {
    setup(event, night);
    for (uint32_t f = 1; f <= (uint32_t)frames; f++) { weather_step(&W, &FX, &G, night, idle, f); fx_step(&FX, f); }
    return FX.n;
}
static int count_kind(int kind) { int n = 0; for (int i = 0; i < FX.n; i++) n += FX.p[i].kind == kind; return n; }
static float fog_any(void) {
    float m = 0;
    for (int r = WALL_ROW; r <= WATER_ROW; r++) { float f = weather_fog(&W, &G, r, G.phase == PH_NIGHT); if (f > m) m = f; }
    return m;
}

static void test_weather_each_event(void) {
    for (int e = EVT_FOG; e <= EVT_FESTIVAL; e++) {
        int n = run(e, 1, 0, 300);
        bool shown = n > 0 || fog_any() > 0 || weather_moon(&W, 300) > 0 || weather_prop(&W) != WPROP_NONE;
        char msg[64]; snprintf(msg, sizeof msg, "event %d shows something at night", e);
        CHECK(shown, msg);
    }
    run(EVT_NONE, 1, 0, 300);
    CHECK(FX.n == 0 && weather_prop(&W) == WPROP_NONE && fog_any() == 0 && weather_moon(&W, 300) == 0, "no event, no look (idle off)");
    run(EVT_MOON, 1, 0, 10);  CHECK(weather_moon(&W, 10) > 0.5f && weather_moon(&W, 10) <= 1.0f && weather_prop(&W) == WPROP_MOON, "Full Moon: moon strength and prop");
    run(EVT_HEAT, 1, 0, 10);  CHECK(weather_prop(&W) == WPROP_SHIMMER, "Heatwave: shimmer");
    run(EVT_FOG, 1, 0, 10);   CHECK(weather_prop(&W) == WPROP_FOG, "Fog: mist layers");
    run(EVT_QUAKE, 1, 0, 10); CHECK(weather_prop(&W) == WPROP_CRACKS, "Earthquake: cracks");
    run(EVT_FESTIVAL, 1, 0, 10); CHECK(weather_prop(&W) == WPROP_LANTERNS, "Festival: lanterns");
    run(EVT_SWARM, 1, 0, 10); uint32_t cs = weather_banner_color(&W);
    CHECK(weather_prop(&W) == WPROP_BANNER && cs, "Swarm: a coloured banner");
    run(EVT_IRON, 1, 0, 10); uint32_t ci = weather_banner_color(&W);
    run(EVT_MOB, 1, 0, 10);  uint32_t cm = weather_banner_color(&W);
    CHECK(ci && cm && cs != ci && ci != cm && cs != cm, "each banner has its own colour");
    run(EVT_COLD, 1, 0, 300);   CHECK(count_kind(FXP_SNOW) > 0, "Cold Snap: snow");
    run(EVT_TAILWIND, 1, 0, 300); CHECK(count_kind(FXP_LEAF) > 0, "Tailwind: leaves");
    run(EVT_BOUNTY, 1, 0, 300); CHECK(count_kind(FXP_STAR) > 0, "Bounty: glints on the chest");
    int onChest = 1;
    for (int i = 0; i < FX.n; i++) if (FX.p[i].kind == FXP_STAR && (FX.p[i].x < cell_x(3) || FX.p[i].x > cell_x(4) || FX.p[i].y < cell_y(2) || FX.p[i].y > cell_y(3))) onChest = 0;
    CHECK(onChest, "glints sit on the chest's cell");
    setup(EVT_FESTIVAL, 0);
    for (uint32_t f = 1; f <= 5; f++) { weather_step(&W, &FX, &G, 0, 0, f); fx_step(&FX, f); }
    G.phase = PH_NIGHT;
    weather_step(&W, &FX, &G, 1, 0, 6);
    CHECK(count_kind(FXP_CONFETTI) > 10, "Festival: confetti when the night starts");
}

static void test_weather_event_ends(void) {
    static const int EV[] = {EVT_COLD, EVT_TAILWIND, EVT_STORM};
    for (unsigned k = 0; k < sizeof EV / sizeof EV[0]; k++) {
        run(EV[k], 1, 0, 300);
        int start = FX.n;
        CHECK(start > 5, "something is live when the event ends");
        G.event = EVT_NONE;
        int prev = FX.n, worstDrop = 0, grew = 0, at10 = -1;
        for (uint32_t f = 301; f <= 700; f++) {
            weather_step(&W, &FX, &G, 1, 0, f); fx_step(&FX, f);
            if (FX.n > prev) grew = 1;
            if (prev - FX.n > worstDrop) worstDrop = prev - FX.n;
            if (f == 310) at10 = FX.n;
            prev = FX.n;
        }
        CHECK(!grew, "no new spawns after the event ended");
        CHECK(at10 > 0 && worstDrop * 3 <= start, "live particles finish their life one by one, not all at once");
        CHECK(FX.n == 0, "and are all gone in the end");
    }
}

static void test_weather_idle_off(void) {
    for (int e = EVT_NONE; e <= EVT_FESTIVAL; e++) {
        run(e, 1, 0, 900);
        CHECK(count_kind(FXP_FIREFLY) == 0, "idle off: never a firefly");
        int ever = 0;
        setup(e, 1);
        for (uint32_t f = 1; f <= 900; f++) { weather_step(&W, &FX, &G, 1, 0, f); fx_step(&FX, f); if (e != EVT_BOUNTY) ever |= count_kind(FXP_STAR) > 0; }
        CHECK(!ever, "idle off: no ambient chest glints (only Bounty's own)");
    }
    run(EVT_STORM, 1, 0, 120);
    CHECK(count_kind(FXP_RAIN) > 10, "idle off: the storm's rain still falls");
    run(EVT_BOUNTY, 1, 0, 300); CHECK(count_kind(FXP_STAR) > 0, "idle off: Bounty's glints still play");
    run(EVT_NONE, 1, 1, 900);
    int stars = 0; setup(EVT_NONE, 1);
    for (uint32_t f = 1; f <= 900; f++) { weather_step(&W, &FX, &G, 1, 1, f); fx_step(&FX, f); stars += count_kind(FXP_STAR) > 0; }
    CHECK(stars > 0, "idle full: chest glints");
    run(EVT_NONE, 1, 1, 900); CHECK(count_kind(FXP_FIREFLY) > 0, "idle full: fireflies at night");
    int fireflyBeside = 1;
    for (int i = 0; i < FX.n; i++) if (FX.p[i].kind == FXP_FIREFLY && FX.p[i].x > cell_x(0) + 4 && FX.p[i].x < cell_x(BW) - 4) { fireflyBeside = 0; }
    CHECK(fireflyBeside, "fireflies stay by the scenery strips, off the board");
    run(EVT_NONE, 0, 1, 900); CHECK(count_kind(FXP_FIREFLY) == 0, "no fireflies by day");
}

static void test_weather_fog_matches_rules(void) {
    for (int e = EVT_NONE; e <= EVT_FESTIVAL; e++)
        for (int night = 0; night < 2; night++) {
            setup(e, night); weather_step(&W, &FX, &G, night, 0, 1);
            for (int r = WALL_ROW; r <= WATER_ROW; r++) {
                float f = weather_fog(&W, &G, r, night);
                bool rules = !night && game_preview_hidden(&G) && r == BH - 1;
                char msg[80]; snprintf(msg, sizeof msg, "fog on row %d (event %d, night %d) iff the rules hide it", r, e, night);
                CHECK((f > 0) == rules && f >= 0 && f <= 1, msg);
            }
        }
    setup(EVT_FOG, 0);
    CHECK(weather_fog(&W, &G, BH - 1, false) > 0, "fog by day works before the first step too (it follows the game)");
    CHECK(weather_fog(&W, &G, BH, false) == 0 && weather_fog(&W, &G, 99, false) == 0 && weather_fog(&W, &G, -7, false) == 0, "out-of-range rows have no fog");
}

// Particles of `kind` spawned over `frames` frames (counted as they appear, so short lives do not hide them).
static int spawned(int event, int night, int kind, int frames) {
    setup(event, night);
    int total = 0;
    for (uint32_t f = 1; f <= (uint32_t)frames; f++) {
        int before = FX.n;
        weather_step(&W, &FX, &G, night, 0, f);
        for (int i = before; i < FX.n; i++) total += FX.p[i].kind == kind;
        fx_step(&FX, f);
    }
    return total;
}

static void test_weather_day_is_quieter(void) {
    static const int EV[] = {EVT_STORM, EVT_COLD, EVT_TAILWIND, EVT_BOUNTY};
    static const int KIND[] = {FXP_RAIN, FXP_SNOW, FXP_LEAF, FXP_STAR};
    for (unsigned k = 0; k < sizeof EV / sizeof EV[0]; k++) {
        int night = spawned(EV[k], 1, KIND[k], 600), day = spawned(EV[k], 0, KIND[k], 600);
        run(EV[k], 0, 0, 600);
        CHECK(night > 0 && day > 0 && day * 2 <= night, "by day at most half the night's particles");
        int faint = 1;
        for (int i = 0; i < FX.n; i++) if (FX.p[i].a0 > 0.25f || FX.p[i].a1 > 0.25f) faint = 0;
        CHECK(faint, "by day every particle is at most 0.25 alpha");
    }
    // Bounty's glints stop once it is over (checked here with the spawn counter).
    CHECK(spawned(EVT_NONE, 1, FXP_STAR, 600) == 0, "no glints without Bounty or idle");
    // Festival's confetti: a night start and a dawn.
    setup(EVT_FESTIVAL, 1);
    weather_step(&W, &FX, &G, 1, 0, 1); fx_reset(&FX);
    G.phase = PH_DAY; weather_step(&W, &FX, &G, 0, 0, 2);
    int dawn = count_kind(FXP_CONFETTI); int faint = 1;
    for (int i = 0; i < FX.n; i++) if (FX.p[i].a0 > 0.25f || FX.p[i].a1 > 0.25f) faint = 0;
    fx_reset(&FX); G.phase = PH_NIGHT; weather_step(&W, &FX, &G, 1, 0, 3);
    int night = count_kind(FXP_CONFETTI);
    CHECK(dawn > 0 && dawn * 2 <= night && faint, "dawn confetti: at most half of the night's, and faint");
    // no confetti when the game just starts in Festival (no phase change seen)
    setup(EVT_FESTIVAL, 1); weather_step(&W, &FX, &G, 1, 0, 1);
    CHECK(count_kind(FXP_CONFETTI) == 0, "no confetti on loading into a Festival night");
}

int test_weather_run(void) {
    test_weather_each_event();
    test_weather_event_ends();
    test_weather_idle_off();
    test_weather_fog_matches_rules();
    test_weather_day_is_quieter();
    return failures;
}
