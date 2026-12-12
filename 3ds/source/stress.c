#if defined(STRESS) || defined(STRESS_HOST)
#include "stress.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../tests/scenarios.h"

#define NO_SOUND "no sound (NDSP unavailable)"

void stress_acc_reset(StressAcc *a) {
    memset(a, 0, sizeof *a);
    for (int k = 0; k < 4; k++) a->mn[k] = 1e9f;
}

void stress_acc_add(StressAcc *a, const StressFrame *f, int particles) {
    float v[4] = {f->logicMs, f->drawMs, f->logicMs + f->drawMs, f->periodMs};
    for (int k = 0; k < 4; k++) {
        if (a->n < STRESS_MAX_SAMPLES) a->v[k][a->n] = v[k];
        a->sum[k] += v[k];
        if (v[k] < a->mn[k]) a->mn[k] = v[k];
        if (v[k] > a->mx[k]) a->mx[k] = v[k];
    }
    if (a->n < STRESS_MAX_SAMPLES) a->n++;
    a->frames++;
    a->gpuSum += f->gpuMs;
    if (f->gpuMs > a->gpuMax) a->gpuMax = f->gpuMs;
    if (f->periodMs > STRESS_MISSED_MS) a->missed++;
    a->partSum += particles;
    if (particles > a->partMax) a->partMax = particles;
}

static int cmp_float(const void *x, const void *y) {
    float a = *(const float *)x, b = *(const float *)y;
    return (a > b) - (a < b);
}

void stress_acc_result(const StressAcc *a, const char *name, StressPhase *out) {
    memset(out, 0, sizeof *out);
    out->name = name;
    out->frames = a->frames;
    if (!a->frames) return;
    static float sorted[STRESS_MAX_SAMPLES];
    StressStat *dst[4] = {&out->logic, &out->draw, &out->frame, &out->period};
    for (int k = 0; k < 4; k++) {
        memcpy(sorted, a->v[k], (size_t)a->n * sizeof sorted[0]);
        qsort(sorted, (size_t)a->n, sizeof sorted[0], cmp_float);
        int rank = (95 * a->n + 99) / 100;   // nearest rank: ceil(0.95 n)
        dst[k]->p95 = sorted[(rank < 1 ? 1 : rank) - 1];
        dst[k]->min = a->mn[k]; dst[k]->max = a->mx[k]; dst[k]->mean = a->sum[k] / (float)a->frames;
    }
    out->gpuMean = a->gpuSum / (float)a->frames; out->gpuMax = a->gpuMax;
    out->missed = a->missed;
    out->partMean = (float)((double)a->partSum / a->frames); out->partMax = a->partMax;
}

int stress_format(char *out, size_t n, const char *date, int fxCap, bool audio, const StressPhase *ph, int count) {
    size_t len = 0;
    out[0] = 0;
#define PUT(...) do { if (len < n) { int w_ = snprintf(out + len, n - len, __VA_ARGS__); if (w_ > 0) len += (size_t)w_; } } while (0)
#define STAT(label, st) PUT("  " label ": min %.1f  mean %.1f  max %.1f  p95 %.1f\n", (double)(st).min, (double)(st).mean, (double)(st).max, (double)(st).p95)
    PUT("Holdfast stress test\nbuild: %s   FX_CAP: %d\naudio: %s\n", date, fxCap, audio ? "ok" : NO_SOUND);
    PUT("ms per frame: logic = input, game, effects and night steps; draw = building the draw commands; frame = logic + draw\n");
    PUT("loop period = one pass of the loop (a refresh is 16.7 ms); missed refresh = period over %.1f ms\n", (double)STRESS_MISSED_MS);
    for (int i = 0; i < count; i++) {
        const StressPhase *p = &ph[i];
        PUT("\nPhase %d: %s, %d frames\n", i + 1, p->name, p->frames);
        STAT("logic ms", p->logic);
        STAT("draw ms", p->draw);
        STAT("frame ms", p->frame);
        STAT("loop period ms", p->period);
        PUT("  missed refreshes: %d\n", p->missed);
        PUT("  gpu ms: mean %.1f  max %.1f\n", (double)p->gpuMean, (double)p->gpuMax);
        PUT("  particles: mean %.1f  max %d\n", (double)p->partMean, p->partMax);
        if (audio) {
            PUT("  audio underruns: %u\n", (unsigned)p->underruns);
            PUT("  audio thread ms: mean %.1f  max %.1f\n", (double)p->thrMean, (double)p->thrMax);
        } else {
            PUT("  audio underruns: " NO_SOUND "\n");
            PUT("  audio thread ms: " NO_SOUND "\n");
        }
    }
#undef STAT
#undef PUT
    if (len >= n) len = n ? n - 1 : 0;   // snprintf cut it: the text ends where the buffer does
    return (int)len;
}

int stress_report(const Stress *r, char *out, size_t n, const char *date, int fxCap, bool audio) {
    return stress_format(out, n, date, fxCap, audio, r->res, STRESS_PHASES);
}

// ---- The run -----------------------------------------------------------------------------------------------------

static const char *const PHASE_NAME[STRESS_PHASES] = {"Storm night 1x", "Storm night 2x", "Storm night 4x", "Festival night 4x"};
static const uint8_t PHASE_TOUCH[STRESS_PHASES] = {TA_SPEED1, TA_SPEED2, TA_SPEED4, TA_SPEED4};

static void set_event(Session *s, int event) {
    s->g.event = (uint8_t)event;
    s->lastEvent = (uint8_t)event;   // already announced: no modal tip over the run
}

void stress_start(Stress *r, Session *s) {
    memset(r, 0, sizeof *r);
    r->nextId = 4000;
    r->rng = 12345;
    s->tipsOff = 1; s->soundOff = 0; s->musicOff = 0;
    session_new_game(s, 7);
    s->wantSave = false;   // the stress run never writes the owner's save
    Game *g = &s->g;
    g->day = 70; g->moves = 0; g->phase = PH_DAY; g->bossLane = 4;
    for (int y = 0; y < BH; y++)
        for (int x = 0; x < BW; x++)
            g->board[y][x] = (Tile){(uint16_t)(1000 + y * BW + x), (uint8_t)((x + y) % 4), (uint8_t)(3 + (x + y) % 2)};   // Sentry, Gun, Lancer, Frost at level III-IV
    g->hearts = g->maxHearts = 60;
    set_event(s, EVT_STORM);
    boardanim_sync(&s->anim, g);
    light_reset(&s->light, false);
    stress_acc_reset(&r->acc);
    r->needSpeed = true;
}

// Keeps the crowd at MAX_ENEMIES (mice that reach the wall are replaced), the plan empty (the night runs on its own crowd) and
// the hearts full, so the night neither ends nor is lost.
static void keep_scene(Stress *r, Game *g) {
    g->nPlan = 0; g->nextSpawn = 0;
    g->hearts = g->maxHearts;
    while (g->nEnemies < MAX_ENEMIES) {
        uint16_t id = (uint16_t)r->nextId++;
        r->rng = r->rng * 1664525u + 1013904223u;   // seeded: any lane, and a short stagger at the sea edge, where real mice set off
        uint32_t h = r->rng >> 8;
        int32_t y = (WATER_ROW + SEA_DEPTH) * 65536 + (int32_t)(h % 65536);   // the game's spawn row, up to a row further out
        g->enemies[g->nEnemies++] = (Enemy){y, 200 * 256, 200 * 256, id, (uint8_t)((h >> 3) % E_BOSS), (uint8_t)((h >> 5) % BW), 0, 0};   // Mouse, Shrew or Rat: Rat Kings come only from the scheduled bursts
    }
}

void stress_input(Stress *r, Session *s, Input *in) {
    Game *g = &s->g;
    if (r->done) return;
    *in = (Input){0, 0, 0, TA_NONE};   // the run is scripted: the player's keys and touches change nothing (A would change the speed, START would pause)
    r->frame++;
    if (g->phase == PH_DAY) {   // the first 30 frames settle the board, then R starts the night (no moves left: no confirmation)
        if (r->frame >= 30 && r->frame % 10 == 0) { in->pressed |= BTN_R; in->held |= BTN_R; in->repeated |= BTN_R; }
        return;
    }
    if (g->phase != PH_NIGHT) return;
    keep_scene(r, g);
    if (r->needSpeed) {   // a phase starts: its speed (a touch on the speed button) and its event; this frame is not counted
        in->touch = PHASE_TOUCH[r->phase];
        if (r->phase == 3) {   // Festival as a real Festival night: active from the start, and the night's start (day -> night) is seen, so its confetti bursts
            set_event(s, EVT_FESTIVAL);
            s->weather.phase = 1;
        }
        r->needSpeed = false;
        r->measuring = false;
        return;
    }
    r->measuring = true;
    if (r->acc.frames % STRESS_BURST_FRAMES == 0) scen_burst(g);
}

bool stress_after(Stress *r, Session *s, const StressFrame *f, const StressAudio *au) {
    if (r->done || !r->measuring) return false;
    if (r->acc.frames == 0) { r->underrunBase = au->underruns; r->thrCount = 0; r->thrSum = r->thrMax = 0; }
    r->thrCount += au->count; r->thrSum += au->sumMs;
    if (au->maxMs > r->thrMax) r->thrMax = au->maxMs;
    stress_acc_add(&r->acc, f, s->fx.n);
    if (r->acc.frames < STRESS_PHASE_FRAMES) return false;
    StressPhase *p = &r->res[r->phase];
    stress_acc_result(&r->acc, PHASE_NAME[r->phase], p);
    p->underruns = au->ok ? au->underruns - r->underrunBase : 0;
    p->thrMean = r->thrCount ? r->thrSum / (float)r->thrCount : 0.0f; p->thrMax = r->thrMax;
    stress_acc_reset(&r->acc);
    r->measuring = false;
    r->needSpeed = true;
    if (++r->phase >= STRESS_PHASES) { r->done = true; return true; }
    return false;
}

#ifdef STRESS
#include <citro2d.h>
static C2D_TextBuf buf;
static C2D_Text t[4];

void stress_draw_init(C2D_Font font) {   // before the frame loop: the messages are parsed once, not inside a frame
    buf = C2D_TextBufNew(256);
    C2D_TextFontParse(&t[0], font, buf, "Stress test done \xE2\x80\x94 send stress.txt");
    C2D_TextFontParse(&t[1], font, buf, "(sdmc:/3ds/Holdfast/stress.txt)");
    C2D_TextFontParse(&t[2], font, buf, "Could not write stress.txt");
    C2D_TextFontParse(&t[3], font, buf, "Is the SD card writable?");
    for (int i = 0; i < 4; i++) C2D_TextOptimize(&t[i]);
}

void stress_draw_done(bool written) {   // drawn over whatever the bottom screen shows: a dark panel, then the message (z above the menus' 0.5)
    C2D_DrawRectSolid(10, 80, 0.9f, 300, 90, C2D_Color32(0x20, 0x30, 0x50, 0xFF));
    if (!written) {
        C2D_DrawText(&t[2], C2D_AlignCenter | C2D_WithColor, 160, 100, 0.95f, 0.6f, 0.6f, C2D_Color32(0xFF, 0x90, 0x80, 0xFF));
        C2D_DrawText(&t[3], C2D_AlignCenter | C2D_WithColor, 160, 130, 0.95f, 0.5f, 0.5f, C2D_Color32(0xFF, 0xB0, 0xA0, 0xFF));
        return;
    }
    C2D_DrawText(&t[0], C2D_AlignCenter | C2D_WithColor, 160, 100, 0.95f, 0.6f, 0.6f, C2D_Color32(0xFF, 0xFF, 0xFF, 0xFF));
    C2D_DrawText(&t[1], C2D_AlignCenter | C2D_WithColor, 160, 130, 0.95f, 0.45f, 0.45f, C2D_Color32(0xC0, 0xC8, 0xD8, 0xFF));
}
#endif
#endif
