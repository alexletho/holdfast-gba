// Host tests for the lighting (light.c): the day/dusk/night curve, its tint and the glows' look.
#include "light.h"
#include "game.h"
#include <math.h>
#include <stdio.h>

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, msg); failures++; } } while (0)

static void test_light_curve(void) {
    Light l; light_reset(&l, false);
    light_set(&l, true, 1000);
    CHECK(light_level(&l, 1000) == 0.0f, "0 at the change frame (to night)");
    CHECK(light_level(&l, 1090) == 1.0f, "1 at +90 to night");
    CHECK(light_level(&l, 5000) == 1.0f, "stays 1");
    float prev = 0;
    int mono = 1;
    for (uint32_t f = 1000; f <= 1100; f++) { float v = light_level(&l, f); if (v < prev) mono = 0; prev = v; }
    CHECK(mono, "rises monotonically");
    light_set(&l, false, 2000);
    CHECK(light_level(&l, 2000) == 1.0f, "1 at the change frame (to day)");
    CHECK(light_level(&l, 2045) == 0.0f, "0 at +45 to day");
    prev = 1; mono = 1;
    for (uint32_t f = 2000; f <= 2060; f++) { float v = light_level(&l, f); if (v > prev) mono = 0; prev = v; }
    CHECK(mono, "falls monotonically");
    CHECK(light_level(&l, 1999) == 1.0f, "a frame before the change is still the old state");
}

static void test_light_mid_switch(void) {
    Light l; light_reset(&l, false);
    light_set(&l, true, 100);
    light_set(&l, false, 140);   // back to day mid-dusk
    float prev = light_level(&l, 139), worst = 0;
    for (uint32_t f = 140; f < 260; f++) {
        float v = light_level(&l, f), d = fabsf(v - prev);
        if (d > worst) worst = d;
        prev = v;
    }
    CHECK(worst <= 0.05f, "no jump above 0.05 per frame across a mid-dusk switch back");
    CHECK(light_level(&l, 140) > 0.4f && light_level(&l, 140) < 0.5f, "starts from the current level");
    CHECK(light_level(&l, 300) == 0.0f, "ends at day");
    light_set(&l, true, 300); light_set(&l, false, 310); light_set(&l, true, 320);   // flapping
    prev = light_level(&l, 319); worst = 0;
    for (uint32_t f = 320; f < 340; f++) { float v = light_level(&l, f), d = fabsf(v - prev); if (d > worst) worst = d; prev = v; }
    CHECK(worst <= 0.05f, "flapping never jumps");
    Light m = l; light_set(&m, true, 330);
    CHECK(m.since == l.since, "setting the state it is already in is a no-op");
}

static void test_light_reset(void) {
    Light l; light_reset(&l, true);
    CHECK(light_level(&l, 0) == 1.0f && light_level(&l, 7) == 1.0f, "reset to night: exactly 1 from the first frame");
    light_reset(&l, false);
    CHECK(light_level(&l, 0) == 0.0f && light_level(&l, 7) == 0.0f, "reset to day: exactly 0 from the first frame");
    light_reset(&l, true); light_set(&l, false, 50);
    CHECK(light_level(&l, 50) == 1.0f && light_level(&l, 95) == 0.0f, "a fade from a reset state starts at the full level");
}

static void test_light_tint(void) {
    CHECK(LIGHT_A(light_tint(0.0f)) == 0, "no tint by day");
    uint32_t n = light_tint(1.0f);
    CHECK(LIGHT_R(n) == 40 && LIGHT_G(n) == 50 && LIGHT_B(n) == 120 && LIGHT_A(n) == 90, "night is the M2 tint");
    uint32_t d = light_tint(0.3f);
    CHECK(LIGHT_R(d) > 200 && LIGHT_R(d) > LIGHT_B(d) + 80, "dusk is warm orange");
    CHECK(LIGHT_A(d) > 0 && LIGHT_A(d) <= 90, "dusk tint is faint");
    int ok = 1; int pa = 0;
    for (int i = 0; i <= 100; i++) { int a = LIGHT_A(light_tint(i / 100.0f)); if (a < pa - 0 && i < 40) ok = 0; pa = a; }
    CHECK(ok, "alpha rises into dusk");
    CHECK(LIGHT_A(light_tint(-1)) == 0 && LIGHT_A(light_tint(2)) == 90, "clamped");
}

static void test_light_glow_idle(void) {
    float a0 = light_glow_alpha(0, 5, false), mn = 9, mx = -9;
    int constant = 1;
    for (uint32_t f = 0; f < 600; f++) if (light_glow_alpha(f, 5, false) != a0) constant = 0;
    CHECK(constant, "idleFull off: the lantern glow is constant across frames");
    for (uint32_t f = 0; f < 600; f++) { float v = light_glow_alpha(f, 5, true); if (v < mn) mn = v; if (v > mx) mx = v; }
    CHECK(mx - mn > 0.05f, "idleFull on: it flickers");
    CHECK(mn > 0.2f && mx <= 1.0f, "within bounds");
    int differ = 0;
    for (uint32_t f = 0; f < 600; f += 7) if (light_glow_alpha(f, 5, true) != light_glow_alpha(f, 6, true)) differ = 1;
    CHECK(differ, "two lanterns don't flicker in lockstep");
    float v = light_glow_alpha(1, 5, true), w = light_glow_alpha(2, 5, true);
    CHECK(fabsf(v - w) < 0.03f, "slow flicker");
}

static void test_light_cat_glow(void) {
    CHECK(light_cat_glow_alpha(0, 500) == 0, "a cat that never fired: none");
    CHECK(light_cat_glow_alpha(500, 499) == 0, "not before the shot");
    CHECK(light_cat_glow_alpha(500, 500) > 0.3f, "full at the shot");
    CHECK(light_cat_glow_alpha(500, 519) > 0 && light_cat_glow_alpha(500, 519) < light_cat_glow_alpha(500, 505), "fades");
    CHECK(light_cat_glow_alpha(500, 520) == 0, "gone after 20 frames");
    CHECK(light_family_color(0) != light_family_color(3), "families differ");
}

static void test_light_event_lanterns(void) {
    int n = -1;
    CHECK(light_event_lanterns(EVT_STORM, &n) == NULL && n == 0, "no event lanterns outside the Festival");
    CHECK(light_event_lanterns(EVT_NONE, &n) == NULL && n == 0, "none without an event");
    const LightSpot *sp = light_event_lanterns(EVT_FESTIVAL, &n);
    CHECK(sp && n >= 3, "the Festival hangs lanterns");
    int base; const LightSpot *own = light_lanterns(&base);
    int ok = 1;
    for (int i = 0; sp && i < n; i++) {
        if (sp[i].x < 0 || sp[i].x > 400 || sp[i].y < 0 || sp[i].y > 40) ok = 0;
        if (sp[i].x > 88 && sp[i].x < 312) ok = 0;   // on the side walls, never over the board or the waiting tiles
        for (int k = 0; k < base; k++) if (sp[i].seed == own[k].seed) ok = 0;
        for (int k = 0; k < i; k++) if (sp[i].seed == sp[k].seed) ok = 0;
    }
    CHECK(ok, "festival lanterns hang on the side walls, each with its own flicker phase");
}

int test_light_run(void) {
    failures = 0;
    test_light_curve();
    test_light_mid_switch();
    test_light_reset();
    test_light_tint();
    test_light_glow_idle();
    test_light_cat_glow();
    test_light_event_lanterns();
    return failures;
}
