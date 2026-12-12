// Host tests for the floating field words (floattext.c).
#include "floattext.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, msg); failures++; } } while (0)

static void test_floattext_life(void) {
    FloatTexts f; floattext_clear(&f);
    floattext_push(&f, "+3 moves", 100, 80, 0xFFFFFF, 10);
    const FloatText *t = &f.t[0];
    CHECK(fabsf(floattext_y(t, 10) - 80) < 0.01f, "starts where it was pushed");
    CHECK(fabsf(floattext_y(t, 70) - 64) < 0.01f, "rises 16 px over 60 frames");
    CHECK(floattext_alpha(t, 10) > 0.8f && floattext_alpha(t, 10) <= 0.85f, "opaque (at most 0.85) at the start");
    CHECK(floattext_alpha(t, 40) == FLOAT_ALPHA && floattext_alpha(t, 45) == FLOAT_ALPHA, "full strength at +30 (it holds)");
    CHECK(floattext_alpha(t, 58) < FLOAT_ALPHA && floattext_alpha(t, 58) > floattext_alpha(t, 64), "then fades over the last 24");
    CHECK(floattext_alpha(t, 5) == 0.0f, "nothing before its start");
    CHECK(floattext_alpha(t, 70) == 0.0f, "gone at +60");
    CHECK(floattext_alpha(t, 69) > 0.0f && floattext_alpha(t, 69) < floattext_alpha(t, 50), "fading to the end");
    for (uint32_t fr = 10; fr < 70; fr++) CHECK(floattext_alpha(t, fr) <= 0.85f, "never above 0.85");
    floattext_step(&f, 69); CHECK(f.n == 1, "live at +59");
    floattext_step(&f, 70); CHECK(f.n == 0, "dropped at +60");
    floattext_push(&f, "later", 0, 0, 0, 100);
    floattext_step(&f, 90); CHECK(f.n == 1, "a word that has not started yet is kept");
}

static void test_floattext_cap(void) {
    FloatTexts f; floattext_clear(&f);
    char s[8];
    for (int i = 0; i < 5; i++) { snprintf(s, sizeof s, "w%d", i); floattext_push(&f, s, (float)i, 0, 0, (uint32_t)i); }
    CHECK(f.n == 4, "4 live at most");
    CHECK(floattext_find(&f, "w0") < 0, "the first gave way");
    CHECK(strcmp(f.t[0].text, "w1") == 0 && strcmp(f.t[3].text, "w4") == 0, "the rest keep their order");
    floattext_push(&f, "a very long word indeed, longer than the buffer", 0, 0, 0, 9);
    CHECK(strlen(f.t[3].text) < sizeof f.t[3].text, "long text is cut, not overrun");
}

int test_floattext_run(void) {
    test_floattext_life();
    test_floattext_cap();
    return failures;
}
