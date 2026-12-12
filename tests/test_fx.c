// Host tests for the effects core (fx.c): particle pool give-way, flipbooks, shake.
#include "fx.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, msg); failures++; } } while (0)

static Fx FX;

static void test_fx_burst_deterministic(void) {
    static Fx a, b, c;
    fx_reset(&a); fx_reset(&b); fx_reset(&c);
    fx_burst(&a, FXP_SPARK, FXPRIO_DECOR, 20, 100, 50, 3, 77, 0);
    fx_burst(&b, FXP_SPARK, FXPRIO_DECOR, 20, 100, 50, 3, 77, 0);
    fx_burst(&c, FXP_SPARK, FXPRIO_DECOR, 20, 100, 50, 3, 78, 0);
    for (uint32_t f = 1; f <= 10; f++) { fx_step(&a, f); fx_step(&b, f); fx_step(&c, f); }
    CHECK(a.n == 20 && b.n == 20 && c.n == 20, "all 20 still live after 10 frames");
    int same = 1, diff = 0;
    for (int i = 0; i < a.n; i++) {
        if (a.p[i].x != b.p[i].x || a.p[i].y != b.p[i].y) same = 0;
        if (a.p[i].x != c.p[i].x || a.p[i].y != c.p[i].y) diff = 1;
    }
    CHECK(same, "the same seed gives the same particles");
    CHECK(diff, "a different seed gives different particles");
}

static void test_fx_flood(void) {
    fx_reset(&FX);
    for (int i = 0; i < 5000; i++) fx_spawn(&FX, FXP_DUST, FXPRIO_DECOR, 0);
    CHECK(FX.n == FX_CAP, "5000 decor fill the pool exactly");
    int glows = 0;
    for (int i = 0; i < 100; i++) { Particle *p = fx_spawn(&FX, FXP_GLOW, FXPRIO_GLOW, 0); if (p) glows++; }
    CHECK(glows == 100 && FX.n == FX_CAP, "100 glows all get in, pushing decor out");
    int inPool = 0;
    for (int i = 0; i < FX.n; i++) inPool += FX.p[i].prio == FXPRIO_GLOW;
    CHECK(inPool == 100, "all 100 glows are in the pool");

    fx_reset(&FX);
    for (int i = 0; i < FX_CAP; i++) fx_spawn(&FX, FXP_DUST, FXPRIO_DECOR, 0);
    int refused = 0;
    for (int i = 0; i < 100; i++) refused += fx_spawn(&FX, FXP_SNOW, FXPRIO_WEATHER, 1) == NULL;
    CHECK(refused == 100 && FX.n == FX_CAP, "weather never displaces decor");
}

static void test_fx_give_way(void) {
    fx_reset(&FX);
    for (int i = 0; i < FX_CAP; i++) { Particle *p = fx_spawn(&FX, FXP_SNOW, FXPRIO_WEATHER, 10 + (uint32_t)i); p->x = (float)i; }
    Particle *d = fx_spawn(&FX, FXP_DUST, FXPRIO_DECOR, 5000);
    CHECK(d != NULL && d->kind == FXP_DUST && FX.n == FX_CAP, "decor gets in");
    int weather = 0, decor = 0, oldestGone = 1;
    for (int i = 0; i < FX.n; i++) {
        weather += FX.p[i].prio == FXPRIO_WEATHER; decor += FX.p[i].prio == FXPRIO_DECOR;
        if (FX.p[i].prio == FXPRIO_WEATHER && FX.p[i].start == 10) oldestGone = 0;
    }
    CHECK(decor == 1 && weather == FX_CAP - 1, "one weather particle gave way");
    CHECK(oldestGone, "the oldest weather particle was the one replaced");
}

static void test_fx_equal_prio_replaces_oldest(void) {
    fx_reset(&FX);
    for (uint32_t i = 1; i <= FX_CAP; i++) fx_spawn(&FX, FXP_DUST, FXPRIO_DECOR, i);
    Particle *p = fx_spawn(&FX, FXP_DUST, FXPRIO_DECOR, 5000);
    CHECK(p != NULL && FX.n == FX_CAP && p->start == 5000, "an equal-priority spawn gets in");
    int gone = 0;
    for (uint32_t s = 1; s <= 64; s++) {
        int found = 0;
        for (int i = 0; i < FX.n; i++) found |= FX.p[i].start == s;
        gone += !found;
    }
    CHECK(gone == 1, "and what it displaced is one of the oldest 64");
}

static void test_fx_burst_full_pool(void) {
    fx_reset(&FX);
    for (int i = 0; i < FX_CAP; i++) fx_spawn(&FX, FXP_SNOW, FXPRIO_WEATHER, 1);
    fx_burst(&FX, FXP_GLOW, FXPRIO_GLOW, 20, 5, 5, 2, 3, 10);
    int glows = 0;
    for (int i = 0; i < FX.n; i++) glows += FX.p[i].prio == FXPRIO_GLOW;
    CHECK(glows == 20 && FX.n == FX_CAP, "20 glows all get into a pool full of weather");
}

static void test_fx_counts(void) {
    fx_reset(&FX);
    uint32_t s = 5;
    for (int i = 0; i < 6000; i++) {
        Particle *p = fx_spawn(&FX, FXP_DUST, (uint8_t)(fx_rand(&s) * 4), (uint32_t)i / 100);
        if (p) p->life = (uint16_t)(5 + fx_rand(&s) * 80);
    }
    int ok = 1;
    for (uint32_t f = 60; f < 110; f++) {
        fx_step(&FX, f);
        int c[4] = {0, 0, 0, 0};
        for (int i = 0; i < FX.n; i++) c[FX.p[i].prio]++;
        for (int k = 0; k < 4; k++) if (c[k] != FX.cnt[k]) ok = 0;
        if (f == 80) for (int i = 0; i < 300; i++) { Particle *p = fx_spawn(&FX, FXP_SPARK, (uint8_t)(i % 4), f); if (p) p->life = 30; }
    }
    CHECK(ok, "per-priority counts match the pool after a mixed flood and steps");
}

static void test_fx_hash_pinned(void) {
    CHECK(fx_hash(1) == 0x688990C0u && fx_hash(12345) == 0x912EFCF7u && fx_hash(0xDEADBEEFu) == 0xE628C683u, "fx_hash matches puppet.c's hash");
}

static void test_fx_expire(void) {
    fx_reset(&FX);
    Particle *p = fx_spawn(&FX, FXP_SPARK, FXPRIO_DECOR, 0);
    p->life = 10; p->vx = 1;
    Particle *q = fx_spawn(&FX, FXP_SPARK, FXPRIO_DECOR, 0);
    q->life = 30;
    for (uint32_t f = 1; f <= 9; f++) fx_step(&FX, f);
    CHECK(FX.n == 2, "both live after 9 steps");
    CHECK(FX.p[0].x == 9, "velocity integrates one unit per step");
    fx_step(&FX, 10);
    CHECK(FX.n == 1 && FX.p[0].life == 30, "the life-10 particle is gone after 10 steps");
}

static void test_fx_flip_frames(void) {
    fx_reset(&FX);
    Flip *f = fx_flip(&FX, FXF_CHEST, 10, 20, 100, 1);
    CHECK(f && f->frames > 0 && f->frameLen > 0 && f->live, "a flip takes its frame count and length from the table");
    int frames = f->frames, len = f->frameLen;
    int ok = 1;
    for (int k = 0; k < frames; k++)
        for (int j = 0; j < len; j++) if (fx_flip_frame(f, 100 + (uint32_t)(k * len + j)) != k) ok = 0;
    CHECK(ok, "counts 0..frames-1 at frameLen each");
    CHECK(fx_flip_frame(f, 100 + (uint32_t)(frames * len)) == -1, "-1 once finished");
    fx_step(&FX, 100 + (uint32_t)(frames * len));
    CHECK(!f->live, "a finished flip is freed by the step");

    fx_reset(&FX);
    for (int i = 0; i < FX_FLIPS; i++) { Flip *g = fx_flip(&FX, FXF_POOF, (float)i, 0, 100 + (uint32_t)i, (uint32_t)i); g->frames = 200; }
    Flip *n = fx_flip(&FX, FXF_SPLASH, 999, 0, 500, 9);
    CHECK(n == &FX.f[0] && n->x == 999, "the 65th live flip replaces the oldest");
    int oldest = 0;
    for (int i = 0; i < FX_FLIPS; i++) oldest += FX.f[i].start == 100;
    CHECK(oldest == 0, "the oldest is gone");
}

static void test_fx_shake(void) {
    fx_reset(&FX);
    float dx, dy;
    fx_shake_offset(&FX, 0, &dx, &dy);
    CHECK(dx == 0 && dy == 0, "no shake at first");
    fx_shake(&FX, 9, 20, 100);
    CHECK(FX.shakeAmp == 4, "amp 9 is clamped to 4");
    int bounded = 1, moved = 0;
    for (uint32_t f = 100; f < 120; f++) {
        fx_shake_offset(&FX, f, &dx, &dy);
        float lim = 4.0f * (1.0f - (float)(f - 100) / 20) + 0.0001f;
        if (sqrtf(dx * dx + dy * dy) > lim) bounded = 0;
        if (dx != 0 || dy != 0) moved = 1;
        float dx2, dy2; fx_shake_offset(&FX, f, &dx2, &dy2);
        if (dx2 != dx || dy2 != dy) bounded = 0;   // deterministic
    }
    CHECK(bounded, "offset never passes the decaying amplitude");
    CHECK(moved, "it does move");
    fx_shake_offset(&FX, 120, &dx, &dy);
    CHECK(dx == 0 && dy == 0, "0 after shakeLen frames");
    fx_shake(&FX, 1, 50, 105);
    CHECK(FX.shakeAmp == 4 && FX.shakeLen == 20, "a weaker shake during a stronger one does not lower it");
    fx_shake(&FX, 2, 50, 125);
    CHECK(FX.shakeAmp == 2 && FX.shakeLen == 50 && FX.shakeStart == 125, "a new shake after the old one ended takes over");
    fx_shake(&FX, 3, 10, 126);
    CHECK(FX.shakeAmp == 3, "a stronger shake replaces a weaker one");
}

int test_fx_run(void) {
    failures = 0;
    test_fx_burst_deterministic();
    test_fx_flood();
    test_fx_give_way();
    test_fx_equal_prio_replaces_oldest();
    test_fx_burst_full_pool();
    test_fx_counts();
    test_fx_hash_pinned();
    test_fx_expire();
    test_fx_flip_frames();
    test_fx_shake();
    return failures;
}
