#include "fxfeed.h"
#include <math.h>
#include <string.h>
#include "puppet.h"
#include "layout.h"

// A burst's particles, tinted (the white art takes a colour) and optionally additive; set as each slot is allocated.
static void burst(Fx *fx, uint8_t kind, uint8_t prio, int count, float x, float y, float speed, uint32_t seed, uint32_t frame,
                  uint32_t color, bool add, float ay, uint16_t tag) {
    fx_burst_styled(fx, kind, prio, count, x, y, speed, seed, frame, color, add, ay, tag);
}

// Everything goes, but the lightning gap holds: the next strike time survives (a strike, the title, Continue is still 120 frames apart).
void fxfeed_reset(Fx *fx, Weather *w) { uint32_t next = w->nextFlash; fx_reset(fx); weather_reset(w); w->nextFlash = next; }
void fxfeed_phase(Fx *fx) { fx->shakeAmp = 0; fx->shakeLen = 0; }

// Where the piece with this id sits now: its board cell, the iceberg lane, the cell it is about to be written to, or where its mover lands.
static bool piece_centre(const BoardAnim *a, uint16_t id, float *x, float *y) {
    for (int r = 0; r < BH; r++)
        for (int c = 0; c < BW; c++)
            if (a->board[r][c].id == id) { *x = (float)(cell_x(c) + CELLPX / 2); *y = (float)(cell_y(r) + CELLPX / 2); return true; }
    for (int c = 0; c < BW; c++)
        if (a->water[c].id == id) { *x = (float)(cell_x(c) + CELLPX / 2); *y = (float)(cell_y(WATER_ROW) + CELLPX / 2); return true; }
    for (int i = 0; i < a->nWrites; i++)   // a merged piece lands on the board only at the phase's end: its cell is the write's
        if (a->writes[i].t.id == id) { *x = (float)(cell_x(a->writes[i].x) + CELLPX / 2); *y = (float)(cell_y(a->writes[i].y) + CELLPX / 2); return true; }
    for (int i = 0; i < a->nMovers; i++)
        if (a->movers[i].tile.id == id) { *x = (float)(a->movers[i].x1 + CELLPX / 2); *y = (float)(a->movers[i].y1 + CELLPX / 2); return true; }
    return false;
}

// The merge flip is started at the pop's own frame and tagged with the piece's id, so a live one with that start and tag
// is this pop already fired (wherever the piece has moved to since).
static bool merge_already(const Fx *fx, uint32_t start, uint16_t id) {
    for (int i = 0; i < FX_FLIPS; i++) {
        const Flip *f = &fx->f[i];
        if (f->live && f->kind == FXF_MERGE && f->start == start && f->tag == id) return true;
    }
    return false;
}

// Pops whose frame has come (frames can pass unseen: the pause and help screens count frames too) fire once, while their
// flipbook would still be on screen (25 frames); a pop older than that is stale and never fires.
#define MERGE_FLIP_FRAMES 25
void fxfeed_day(Fx *fx, const BoardAnim *a, uint32_t frame) {
    for (int i = 0; i < a->nPops; i++) {
        uint32_t at = a->pops[i].frame;
        if (at > frame || frame - at >= MERGE_FLIP_FRAMES) continue;
        float x, y;
        if (merge_already(fx, at, a->pops[i].id) || !piece_centre(a, a->pops[i].id, &x, &y)) continue;
        uint32_t seed = a->pops[i].id * 2654435761u + at;
        Flip *fl = fx_flip(fx, FXF_MERGE, x, y, at, seed);
        if (fl) fl->tag = a->pops[i].id;
        burst(fx, FXP_SPARK, FXPRIO_DECOR, 10, x, y, 2.4f, seed ^ 0x5EEDu, frame, 0xFFE070u, true, 0.05f, 0);
    }
    fxfeed_day_actions(fx, a, frame);
}

// ---- Day actions: a chest opening, bonus moves, a toss into the sea, a Yarn healing the wall ----
// Each trigger has a frame (its cause arrives then) and fires once while that frame is under `win` frames old: frames can
// pass unseen (pause, help), and the mark left on what it spawns (a flip's start and tag, a particle's tag) says it fired.
static bool particle_fired(const Fx *fx, uint8_t kind, uint16_t tag, uint32_t at) {
    for (int i = 0; i < fx->n; i++) if (fx->p[i].kind == kind && fx->p[i].tag == tag && fx->p[i].start >= at) return true;
    return false;
}
static bool flip_fired(const Fx *fx, uint8_t kind, uint32_t at, uint16_t tag) {
    for (int i = 0; i < FX_FLIPS; i++) if (fx->f[i].live && fx->f[i].kind == kind && fx->f[i].start == at && fx->f[i].tag == tag) return true;
    return false;
}
static bool due(uint32_t at, uint32_t frame, uint32_t win) { return at && at <= frame && frame - at < win; }
static uint16_t mark(uint32_t at, int a, int b) { return (uint16_t)((at * 31u + (uint32_t)(a * 7 + b * 3 + 1000)) | 1u); }

// Eight coins spring up from the chest, then drift to the moves counter (x 200, y 240) as the cue: a straight pull with a toss up first.
static void chest_coins(Fx *fx, float x, float y, uint16_t tag, uint32_t frame) {
    uint32_t seed = fx_hash(tag * 2246822519u + 7);
    for (int i = 0; i < 8; i++) {
        Particle *p = fx_spawn(fx, FXP_COIN, FXPRIO_DECOR, frame);
        if (!p) return;
        float life = 36.0f + 3.0f * (float)i;
        p->life = (uint16_t)life; p->tag = tag;
        p->x = x + (fx_rand(&seed) - 0.5f) * 10; p->y = y;
        p->vy = -3.5f - 1.5f * fx_rand(&seed);
        p->vx = (200.0f - p->x) / life + (fx_rand(&seed) - 0.5f) * 0.8f;   // lands near the counter, not on one point
        p->ay = 2.0f * (240.0f - y - p->vy * life) / (life * (life + 1));   // the pool adds ay to vy, then vy to y, each frame
        p->s0 = 1; p->s1 = 0.7f; p->a0 = 1; p->a1 = 0.3f;
    }
}

static void day_movers(Fx *fx, const BoardAnim *a, uint32_t frame) {
    for (int i = 0; i < a->nMovers; i++) {
        const Mover *m = &a->movers[i];
        uint16_t id = m->tile.id;
        float cx = (float)(m->x0 + CELLPX / 2), cy = (float)(m->y0 + CELLPX / 2);
        if (m->style == 2 && due(boardanim_mover_open(m), frame, 25) && !flip_fired(fx, FXF_CHEST, m->start, id)) {
            Flip *fl = fx_flip(fx, FXF_CHEST, cx, cy, m->start, id * 2654435761u);
            if (fl) fl->tag = id;
            chest_coins(fx, cx, cy, id, frame);
        }
        uint32_t sp = boardanim_mover_splash(m);
        if (due(sp, frame, 18) && !flip_fired(fx, FXF_SPLASH, sp, id)) {   // 18: the splash's own length
            Flip *fl = fx_flip(fx, FXF_SPLASH, cx, m->y0 >= cell_y(WATER_ROW) ? cy + 6 : (float)(BA_SCREEN_H - 14), sp, id * 40503u);
            if (fl) fl->tag = id;
        }
        uint32_t land = m->style == 1 ? m->start + (uint32_t)(m->dur > 0 ? m->dur - 1 : 0) : 0;   // a Yarn arrives in the wall
        if (due(land, frame, 25) && !particle_fired(fx, FXP_HEART, id, land)) {
            Particle *p = fx_spawn(fx, FXP_HEART, FXPRIO_DECOR, frame);
            if (p) {
                p->x = (float)(m->x1 + CELLPX / 2); p->y = (float)(m->y1 + WALLH / 2 + 5); p->vy = 0.05f; p->ay = 0;   // stays in the wall slot, easing down a couple of px
                p->life = 40; p->tag = id; p->s0 = 1.0f; p->s1 = 1.6f; p->a0 = 1; p->a1 = 0;   // pops up in size, then fades
            }
        }
    }
}

static void day_bonus(Fx *fx, const BoardAnim *a, uint32_t frame) {
    for (int i = 0; i < a->nBonus; i++) {
        uint32_t at = a->bonus[i].frame;
        uint16_t tag = mark(at, a->bonus[i].x, a->bonus[i].y);
        if (!due(at, frame, 20) || particle_fired(fx, FXP_SPARK, tag, at)) continue;
        float x = a->bonus[i].x >= 0 ? (float)(cell_x(a->bonus[i].x) + CELLPX / 2) : (float)(cell_x(BW / 2) + CELLPX / 2);   // the combo has no cell: the middle
        float y = a->bonus[i].y >= 0 ? (float)(cell_y(a->bonus[i].y) + CELLPX / 2) : (float)(cell_y(BH / 2) + CELLPX / 2);
        burst(fx, FXP_SPARK, FXPRIO_DECOR, 6, x, y, 2.0f, tag * 2654435761u, frame, 0xFFD040u, true, 0.04f, tag);
    }
}

void fxfeed_day_actions(Fx *fx, const BoardAnim *a, uint32_t frame) {
    day_movers(fx, a, frame);
    day_bonus(fx, a, frame);
}

// ---- Night: deaths poof, wall bites crumble dust and shake, the Rat King's steps and burst ----
// At 4x speed one call carries four steps of events, so the flipbooks (they share a 64-slot ring) are limited to the
// newest NIGHT_FLIPS of them; every event still adds its particles, and the pool gives way when it is full.
#define NIGHT_FLIPS 24

static void wall_bite(Fx *fx, float x, uint16_t id, uint32_t frame, bool flip) {
    uint32_t seed = fx_hash(id * 40503u + frame + 0xB17Eu);
    if (flip) fx_flip(fx, FXF_DUST, x, (float)(WALLH - 4), frame, seed);
    for (int i = 0; i < 4; i++) {   // crumbs shaken loose from the wall, falling
        Particle *p = fx_spawn(fx, FXP_DUST, FXPRIO_DECOR, frame);
        if (!p) return;
        p->x = x + (fx_rand(&seed) - 0.5f) * 20; p->y = (float)(WALLH - 8);
        p->vx = (fx_rand(&seed) - 0.5f) * 0.8f; p->vy = 0.2f + 0.4f * fx_rand(&seed); p->ay = 0.08f;
        p->life = (uint16_t)(18 + 8 * fx_rand(&seed)); p->s0 = 0.8f; p->s1 = 0.4f; p->a0 = 0.9f; p->a1 = 0;
    }
}

// ---- Shots ----
// The shot sprite flies from the cat to the target's depth over SHOT_FRAMES (layout.h; fieldview.c draws it, at
// age/SHOT_FRAMES of the way, age 0..SHOT_FRAMES-1). The trail sparks are spawned now with a start in the future: one
// per frame of the flight, each placed where the sprite is on the frame it starts, so the trail never leads the sprite.
// The impact's 5 sparks start when the sprite arrives. A pending particle is not drawn, aged or moved (fx_step).
// An Archer's arrow leaves a denser streak (5 sparks, aligned with the arrow, a little longer lived).
static void shot_fx(Fx *fx, const CEvent *c, uint32_t frame) {
    float x0 = (float)(cell_x(c->x) + CELLPX / 2), y0 = (float)(cell_y(c->y) + CELLPX / 2);
    float x1 = (float)(cell_x(c->value) + CELLPX / 2), y1 = (float)depth_y(c->ey);
    uint32_t seed = fx_hash((uint32_t)(c->x * 31 + c->y * 17 + c->value * 7) + frame * 2654435761u + (uint32_t)c->enemyId * 40503u);
    // Colour per family: Tower warm gold, Gun orange, Archer pale wood, Ice cold blue.
    static const uint32_t COL[4] = {0xFFE890u, 0xFFB050u, 0xE8D8B0u, 0xB8E8FFu};
    uint32_t col = COL[c->kind <= K_FROST ? c->kind : 0];
    bool arrow = c->kind == K_LANCER;
    float ang = atan2f(y1 - y0, x1 - x0);
    int sparks = arrow ? 5 : 4;
    for (int i = 1; i <= sparks; i++) {   // flight frames 1..sparks (the sprite is drawn on frames 0..SHOT_FRAMES-1)
        Particle *p = fx_spawn(fx, FXP_SPARK, FXPRIO_DECOR, frame + (uint32_t)i);
        if (!p) break;
        float f = (float)i / SHOT_FRAMES;
        p->x = x0 + (x1 - x0) * f; p->y = y0 + (y1 - y0) * f;
        if (!arrow) { p->x += (fx_rand(&seed) - 0.5f) * 2; p->y += (fx_rand(&seed) - 0.5f) * 2; }
        p->life = (uint16_t)(arrow ? 8 : 6); p->tag = FXFEED_TRAIL_TAG; p->color = col; p->add = 1;
        p->s0 = arrow ? 0.9f : 0.7f; p->s1 = 0.3f; p->a0 = 0.8f; p->a1 = 0;
        p->rot = arrow ? ang : fx_rand(&seed) * 6.2831853f;
    }
    for (int i = 0; i < 5; i++) {   // the impact, when the sprite lands
        float a = fx_rand(&seed) * 6.2831853f, sp = 1.8f * (0.4f + 0.6f * fx_rand(&seed)), life = 10.0f + 6.0f * fx_rand(&seed);
        Particle *p = fx_spawn(fx, FXP_SPARK, FXPRIO_DECOR, frame + SHOT_FRAMES);
        if (!p) break;
        p->x = x1; p->y = y1; p->vx = cosf(a) * sp; p->vy = sinf(a) * sp; p->ay = 0.03f; p->rot = fx_rand(&seed) * 6.2831853f;
        p->s0 = 1; p->s1 = 0.3f; p->a0 = 1; p->a1 = 0; p->life = (uint16_t)life; p->tag = FXFEED_IMPACT_TAG; p->color = col; p->add = 1;
    }
    if (c->kind == K_SENTRY) {   // the paw swipe's ring pulse, out from the cat over 10 frames
        Particle *p = fx_spawn(fx, FXP_RING, FXPRIO_DECOR, frame);
        if (p) { p->x = x0; p->y = y0; p->life = 10; p->s0 = 0.4f; p->s1 = 1.5f; p->a0 = 0.8f; p->a1 = 0; p->color = 0xFFF0B0u; }
    } else if (c->kind == K_LAUNCHER) {   // the popgun's flash at the muzzle, 3 frames, glowing
        Particle *p = fx_spawn(fx, FXP_MUZZLE, FXPRIO_GLOW, frame);
        if (p) { p->x = x0 + (c->value < c->x ? -10.0f : 10.0f); p->y = y0 - 4; p->life = 3; p->add = 1; p->s0 = 1.0f; p->s1 = 0.7f; p->a0 = 1; p->a1 = 0.5f; }
    } else if (c->kind == K_FROST) {   // four flakes drift off the frost puff
        for (int i = 0; i < 4; i++) {
            Particle *p = fx_spawn(fx, FXP_SNOW, FXPRIO_DECOR, frame);
            if (!p) break;
            p->x = x0 + (fx_rand(&seed) - 0.5f) * 6; p->y = y0 + (fx_rand(&seed) - 0.5f) * 4;
            p->vx = (fx_rand(&seed) - 0.5f) * 1.0f; p->vy = -0.3f - 0.4f * fx_rand(&seed); p->ay = 0.03f;
            p->life = (uint16_t)(14 + 8 * fx_rand(&seed)); p->color = 0xDDF4FFu; p->s0 = 0.8f; p->s1 = 0.4f; p->a0 = 1; p->a1 = 0;
        }
    }
}

float fxfeed_lane_warning(uint32_t frame) { return 0.15f * (0.7f + 0.3f * sinf(6.2831853f * (float)(frame % 150) / 150.0f)); }

void fxfeed_night(Fx *fx, const Game *g, const CEvent *ev, int n, uint32_t frame) {
    int flips = 0;
    for (int i = 0; i < n; i++) flips += (ev[i].type == CE_DIED || ev[i].type == CE_BASEHIT) && ev[i].x >= 0 && ev[i].x < BW;
    int skip = flips > NIGHT_FLIPS ? flips - NIGHT_FLIPS : 0;
    for (int i = 0; i < n; i++) {
        if (ev[i].type == CE_SHOT) {
            if (ev[i].x >= 0 && ev[i].x < BW && ev[i].y >= 0 && ev[i].y < BH && ev[i].value >= 0 && ev[i].value < BW) shot_fx(fx, &ev[i], frame);
            continue;
        }
        if ((ev[i].type != CE_DIED && ev[i].type != CE_BASEHIT && ev[i].type != CE_BURST) || ev[i].x < 0 || ev[i].x >= BW) continue;
        float x = (float)(cell_x(ev[i].x) + CELLPX / 2), y = (float)(depth_y(ev[i].ey) + 2);
        uint32_t seed = (uint32_t)ev[i].enemyId * 40503u + frame;
        if (ev[i].type == CE_BURST) {   // the Rat King bursts: a white flash, a hard shake, sparks
            fx_flash(fx, FX_FLASH_MAX, 12, frame);
            fx_shake(fx, 4, 20, frame);
            burst(fx, FXP_SPARK, FXPRIO_DECOR, 14, x, y, 3.2f, seed ^ 0xB0057u, frame, 0xFFE8A0u, true, 0.05f, 0);
            continue;
        }
        bool flip = true;
        if (skip > 0) { skip--; flip = false; }   // older than the newest NIGHT_FLIPS: particles only
        if (ev[i].type == CE_BASEHIT) {
            fx_shake(fx, 2, 8, frame);
            wall_bite(fx, x, ev[i].enemyId, frame, flip);
            continue;
        }
        if (flip) fx_flip(fx, FXF_POOF, x, y, frame, seed);
        burst(fx, FXP_DUST, FXPRIO_DECOR, 6, x, y, 1.6f, seed ^ 0xD057u, frame, 0xFFFFFFFFu, false, 0.04f, 0);
    }
    for (int i = 0; i < g->nEnemies; i++)   // the Rat King stomps: a 1 px shake on each footfall
        if (g->enemies[i].type == E_BOSS && puppet_mouse_footfall(E_BOSS, g->enemies[i].id, frame)) fx_shake(fx, 1, 4, frame);
}
