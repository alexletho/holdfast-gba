// Host tests for the stress run (3ds/source/stress.c): the accumulator, the report text, and the scripted run's phases.
#include "stress.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, msg); failures++; } } while (0)

// The report for fixed numbers: every field, one block per phase, the audio fields when there is sound.
static void test_stress_report_format(void) {
    StressPhase ph[2] = {
        {"Storm night 1x", 1200, {0.51f, 1.04f, 2.96f, 1.9f}, {2.14f, 4.52f, 9.93f, 7.2f}, {2.7f, 5.6f, 12.4f, 9.1f}, {16.6f, 16.7f, 33.4f, 16.9f},
         3.04f, 6.5f, 3, 412.44f, 988, 2, 1.21f, 3.4f},
        {"Festival night 4x", 1199, {1.0f, 2.0f, 4.04f, 3.0f}, {5.0f, 8.0f, 13.96f, 12.0f}, {6.0f, 10.0f, 18.0f, 15.0f}, {16.6f, 17.5f, 50.1f, 33.3f},
         7.77f, 11.1f, 41, 1000.0f, 600, 0, 2.0f, 5.55f},
    };
    static char out[4096];
    int n = stress_format(out, sizeof out, "Dec  8 2026", 600, true, ph, 2);
    const char *want =
        "Holdfast stress test\n"
        "build: Dec  8 2026   FX_CAP: 600\n"
        "audio: ok\n"
        "ms per frame: logic = input, game, effects and night steps; draw = building the draw commands; frame = logic + draw\n"
        "loop period = one pass of the loop (a refresh is 16.7 ms); missed refresh = period over 25.1 ms\n"
        "\n"
        "Phase 1: Storm night 1x, 1200 frames\n"
        "  logic ms: min 0.5  mean 1.0  max 3.0  p95 1.9\n"
        "  draw ms: min 2.1  mean 4.5  max 9.9  p95 7.2\n"
        "  frame ms: min 2.7  mean 5.6  max 12.4  p95 9.1\n"
        "  loop period ms: min 16.6  mean 16.7  max 33.4  p95 16.9\n"
        "  missed refreshes: 3\n"
        "  gpu ms: mean 3.0  max 6.5\n"
        "  particles: mean 412.4  max 988\n"
        "  audio underruns: 2\n"
        "  audio thread ms: mean 1.2  max 3.4\n"
        "\n"
        "Phase 2: Festival night 4x, 1199 frames\n"
        "  logic ms: min 1.0  mean 2.0  max 4.0  p95 3.0\n"
        "  draw ms: min 5.0  mean 8.0  max 14.0  p95 12.0\n"
        "  frame ms: min 6.0  mean 10.0  max 18.0  p95 15.0\n"
        "  loop period ms: min 16.6  mean 17.5  max 50.1  p95 33.3\n"
        "  missed refreshes: 41\n"
        "  gpu ms: mean 7.8  max 11.1\n"
        "  particles: mean 1000.0  max 600\n"
        "  audio underruns: 0\n"
        "  audio thread ms: mean 2.0  max 5.6\n";
    CHECK(strcmp(out, want) == 0, "report text, with sound");
    CHECK(n == (int)strlen(want), "report length is returned");

    n = stress_format(out, sizeof out, "Dec  8 2026", 600, false, ph, 1);
    want =
        "Holdfast stress test\n"
        "build: Dec  8 2026   FX_CAP: 600\n"
        "audio: no sound (NDSP unavailable)\n"
        "ms per frame: logic = input, game, effects and night steps; draw = building the draw commands; frame = logic + draw\n"
        "loop period = one pass of the loop (a refresh is 16.7 ms); missed refresh = period over 25.1 ms\n"
        "\n"
        "Phase 1: Storm night 1x, 1200 frames\n"
        "  logic ms: min 0.5  mean 1.0  max 3.0  p95 1.9\n"
        "  draw ms: min 2.1  mean 4.5  max 9.9  p95 7.2\n"
        "  frame ms: min 2.7  mean 5.6  max 12.4  p95 9.1\n"
        "  loop period ms: min 16.6  mean 16.7  max 33.4  p95 16.9\n"
        "  missed refreshes: 3\n"
        "  gpu ms: mean 3.0  max 6.5\n"
        "  particles: mean 412.4  max 988\n"
        "  audio underruns: no sound (NDSP unavailable)\n"
        "  audio thread ms: no sound (NDSP unavailable)\n";
    CHECK(strcmp(out, want) == 0, "report text, no NDSP: no zeros that look like data");

    char tiny[40];
    n = stress_format(tiny, sizeof tiny, "Dec  8 2026", 600, true, ph, 2);
    CHECK(strlen(tiny) < sizeof tiny, "a small buffer is cut, not overrun");
    (void)n;
}

static void test_stress_acc(void) {
    static StressAcc a;
    stress_acc_reset(&a);
    // logic i/10, draw i, gpu 2i, period 16.7 except 5 loops at 30 ms and one at exactly 25.05 (not over)
    for (int i = 1; i <= 100; i++) {
        StressFrame f = {(float)i / 10.0f, (float)i, 2.0f * (float)i, i <= 5 ? 30.0f : 16.7f};
        stress_acc_add(&a, &f, i);
    }
    StressFrame extra = {0.0f, 17.0f, 1.0f, STRESS_MISSED_MS};
    stress_acc_add(&a, &extra, 0);
    StressPhase p;
    stress_acc_result(&a, "x", &p);
    CHECK(p.frames == 101, "frames counted");
    CHECK(p.draw.min == 1.0f && p.draw.max == 100.0f, "draw min and max");
    CHECK(fabsf(p.draw.mean - (5050.0f + 17.0f) / 101.0f) < 0.001f, "draw mean");
    CHECK(p.draw.p95 == 95.0f, "95th percentile (nearest rank) of 101 samples");
    CHECK(p.logic.min == 0.0f && fabsf(p.logic.max - 10.0f) < 0.001f && fabsf(p.logic.mean - 505.0f / 101.0f) < 0.001f, "logic min, max and mean");
    CHECK(fabsf(p.frame.min - 1.1f) < 0.001f && fabsf(p.frame.max - 110.0f) < 0.001f, "frame ms is logic + draw, per frame");
    CHECK(fabsf(p.frame.mean - (5050.0f * 1.1f + 17.0f) / 101.0f) < 0.001f, "frame mean");
    CHECK(p.period.max == 30.0f && p.period.min == 16.7f, "period min and max");
    CHECK(p.missed == 5, "missed refreshes: periods over 1.5 refreshes (exactly 1.5 is not over)");
    CHECK(p.gpuMax == 200.0f && fabsf(p.gpuMean - (10100.0f + 1.0f) / 101.0f) < 0.001f, "gpu mean and max");
    CHECK(p.partMax == 100 && fabsf(p.partMean - 5050.0f / 101.0f) < 0.001f, "particles mean and max");
    CHECK(strcmp(p.name, "x") == 0, "name kept");
    // a slow logic step shows in the frame even when the draw is quick (what C3D_GetProcessingTime alone missed)
    stress_acc_reset(&a);
    for (int i = 0; i < 10; i++) { StressFrame f = {6.0f, 8.0f, 1.0f, 33.4f}; stress_acc_add(&a, &f, 1); }
    stress_acc_result(&a, "z", &p);
    CHECK(p.frame.max == 14.0f && p.draw.max == 8.0f && p.missed == 10, "logic counts in the frame, and slow loops are missed refreshes");
    // full: extra samples still count in the sums but never overrun the sample array
    stress_acc_reset(&a);
    for (int i = 0; i < STRESS_MAX_SAMPLES + 50; i++) { StressFrame f = {1.0f, 5.0f, 5.0f, 16.7f}; stress_acc_add(&a, &f, 1); }
    stress_acc_result(&a, "y", &p);
    CHECK(p.frames == STRESS_MAX_SAMPLES + 50 && p.draw.p95 == 5.0f && p.frame.p95 == 6.0f, "more frames than samples is safe");
}

// The scripted run on the real session: the four phases, each of STRESS_PHASE_FRAMES frames, at night, with the
// right speed and event, a crowd of MAX_ENEMIES, bursts every 5 s, and a report at the end.
static Session S;
static Stress R;

static void test_stress_run(void) {
    session_init(&S);
    stress_start(&R, &S);
    CHECK(S.tipsOff == 1 && !S.soundOff && !S.musicOff, "tips off, sound and music on");
    CHECK(S.g.day == 70, "day 70");
    int deep = 0, cats = 0;
    for (int y = 0; y < BH; y++) for (int x = 0; x < BW; x++) { cats += S.g.board[y][x].id != 0; deep += S.g.board[y][x].tier >= 3; }
    CHECK(cats == BW * BH && deep == BW * BH, "a full board of level III-IV");
    int seenSpeed[5] = {0}, lastPhase = -1, minCrowd = 999, maxFx = 0;
    bool wrongNight = false, wrongEvent = false;
    long frames = 0;
    StressFrame fr = {1.5f, 5.0f, 4.0f, 16.7f};
    StressAudio au = {true, 0, 2, 2.0f, 1.5f};
    int confettiAtFestival = 0;   // per frame: 2 buffers, 2.0 ms in all, the longest 1.5 ms
    for (int i = 0; i < 20000 && !R.done; i++) {
        // the player mashing keys and touching the screen changes nothing: A, START, a speed button and a touch are all dropped
        Input in = {BTN_A | BTN_START, BTN_A | BTN_START, BTN_A | BTN_START, TA_MENU};
        stress_input(&R, &S, &in);
        if (R.measuring) CHECK(in.touch == TA_NONE && !((in.pressed | in.held | in.repeated) & (BTN_A | BTN_START)), "player input is dropped during the run");
        if (R.measuring && S.g.nEnemies < minCrowd) minCrowd = S.g.nEnemies;   // what the frame starts with
        session_frame(&S, &in);
        if (R.measuring) {
            if (S.g.phase != PH_NIGHT) wrongNight = true;
            if (S.g.event != (R.phase == 3 ? EVT_FESTIVAL : EVT_STORM)) wrongEvent = true;
            if (R.phase != lastPhase) { lastPhase = R.phase; seenSpeed[S.speed]++; }
            if (S.fx.n > maxFx) maxFx = S.fx.n;
            if (R.phase == 3 && R.acc.frames < 5)   // the Festival night's start: its confetti is in the pool
                for (int k = 0; k < S.fx.n; k++) confettiAtFestival += S.fx.p[k].kind == FXP_CONFETTI;
            frames++;
        }
        stress_after(&R, &S, &fr, &au);
    }
    CHECK(R.done, "the run ends");
    CHECK(frames == 4 * STRESS_PHASE_FRAMES, "4 phases of 20 s (1200 frames)");
    CHECK(!wrongNight, "every measured frame is at night");
    CHECK(!wrongEvent, "Storm for three phases, Festival for the last");
    CHECK(seenSpeed[1] == 1 && seenSpeed[2] == 1 && seenSpeed[4] == 2, "speeds 1x, 2x, 4x, 4x");
    CHECK(minCrowd == MAX_ENEMIES, "the crowd is kept at the cap");
    for (int p = 0; p < STRESS_PHASES; p++) {
        CHECK(R.res[p].frames == STRESS_PHASE_FRAMES, "each phase measured 1200 frames");
        CHECK(R.res[p].draw.max == 5.0f && R.res[p].logic.max == 1.5f && R.res[p].frame.max == 6.5f && R.res[p].gpuMean == 4.0f && R.res[p].missed == 0, "the numbers given are the numbers recorded");
    }
    CHECK(strstr(R.res[0].name, "Storm") && strstr(R.res[0].name, "1x") && strstr(R.res[3].name, "Festival") && strstr(R.res[3].name, "4x"), "phase names");
    CHECK(R.res[0].thrMax == 1.5f && fabsf(R.res[0].thrMean - 1.0f) < 0.001f && fabsf(R.res[3].thrMean - 1.0f) < 0.001f, "audio thread ms are per phase: mean sum/count, max of the frames");
    CHECK(maxFx > 0, "particles were live");
    CHECK(confettiAtFestival > 0, "the Festival phase starts with its confetti, as a real Festival night");
    static char out[4096];
    stress_report(&R, out, sizeof out, "Dec  8 2026", 1536, true);
    CHECK(strstr(out, "Phase 4: Festival night 4x") != NULL, "the report has all four phases");
}

int test_stress_run_all(void) {
    test_stress_report_format();
    test_stress_acc();
    test_stress_run();
    return failures;
}
