#include "weather.h"
#include <math.h>
#include <string.h>
#include "layout.h"

#define FLASH_FRAMES 12
#define RAIN_LIFE 30

void weather_reset(Weather *w) { memset(w, 0, sizeof *w); w->seed = 0x57A0F1u; }

// Rain: slanted streaks falling from above the screen. 4 spawns every 3 frames at night (40 live), 2 by day (20 live,
// pale and see-through, so by day they never hide a tile).
static void storm_rain(Weather *w, Fx *fx, bool night, uint32_t frame) {
    int spawns = night ? 1 + (frame % 3 == 0) : (frame % 3 != 2);
    for (int i = 0; i < spawns; i++) {
        Particle *p = fx_spawn(fx, FXP_RAIN, FXPRIO_WEATHER, frame);
        if (!p) return;
        p->x = -30.0f + 460.0f * fx_rand(&w->seed);
        p->y = -10.0f + 60.0f * fx_rand(&w->seed);
        p->vx = -2.6f; p->vy = 9.0f + 2.0f * fx_rand(&w->seed);
        p->rot = atanf(-p->vx / p->vy);   // the streak leans along its fall
        p->life = RAIN_LIFE;
        p->s0 = p->s1 = 1.2f + 0.4f * fx_rand(&w->seed);
        p->a0 = p->a1 = night ? 0.8f : 0.25f;
        p->color = 0xB8D0FFu;
    }
}

// The day's looks are quieter than the night's: a particle every few frames more rarely (well under half the live count) and
// faint (<= DAY_ALPHA), so what they cross never stops being readable. Night values are in the functions below.
#define DAY_ALPHA 0.25f
static float alpha_of(bool night, float nightA) { return night ? nightA : DAY_ALPHA; }

// Cold Snap: flakes drifting down, swaying a little. 1 per 2 frames at night (about 70 live), 1 per 5 by day (about 28).
static void cold_snow(Weather *w, Fx *fx, bool night, uint32_t frame) {
    if (frame % (night ? 2 : 5)) return;
    Particle *p = fx_spawn(fx, FXP_SNOW, FXPRIO_WEATHER, frame);
    if (!p) return;
    p->x = -10.0f + 420.0f * fx_rand(&w->seed); p->y = -8.0f;
    p->vx = (fx_rand(&w->seed) - 0.5f) * 0.8f; p->vy = 0.9f + 0.6f * fx_rand(&w->seed);
    p->ax = (fx_rand(&w->seed) - 0.5f) * 0.004f;
    p->life = 140;
    p->s0 = p->s1 = 1.6f + 1.0f * fx_rand(&w->seed);
    p->a0 = alpha_of(night, 0.75f); p->a1 = p->a0;
    p->color = 0xFFFFFFu;
}

// Tailwind: leaves blowing across from the left, tumbling. 1 per 6 frames at night (about 18 live), 1 per 14 by day.
static void tail_leaves(Weather *w, Fx *fx, bool night, uint32_t frame) {
    if (frame % (night ? 6 : 14)) return;
    Particle *p = fx_spawn(fx, FXP_LEAF, FXPRIO_WEATHER, frame);
    if (!p) return;
    p->x = -14.0f; p->y = 10.0f + 200.0f * fx_rand(&w->seed);
    p->vx = 3.4f + 1.6f * fx_rand(&w->seed); p->vy = (fx_rand(&w->seed) - 0.3f) * 0.9f;
    p->ay = (fx_rand(&w->seed) - 0.5f) * 0.02f;
    p->rot = 6.28f * fx_rand(&w->seed); p->vrot = (fx_rand(&w->seed) - 0.5f) * 0.3f;
    p->life = 110;
    p->s0 = p->s1 = 1.0f + 0.5f * fx_rand(&w->seed);
    p->a0 = p->a1 = alpha_of(night, 0.9f);
}

// A twinkle on a chest: a star that swells and fades on a random spot of a random chest's cell. Nothing when there is no chest.
static void chest_glint(Weather *w, Fx *fx, const Game *g, bool night, uint32_t frame) {
    int n = 0, cx[BW * BH], cy[BW * BH];
    for (int r = 0; r < BH; r++)
        for (int c = 0; c < BW; c++) if (g->board[r][c].id && g->board[r][c].kind == K_CACHE) { cx[n] = c; cy[n] = r; n++; }
    if (!n) return;
    int k = (int)(fx_rand(&w->seed) * (float)n); if (k >= n) k = n - 1;
    Particle *p = fx_spawn(fx, FXP_STAR, FXPRIO_DECOR, frame);
    if (!p) return;
    p->x = (float)cell_x(cx[k]) + 6.0f + 20.0f * fx_rand(&w->seed);
    p->y = (float)cell_y(cy[k]) + 4.0f + 18.0f * fx_rand(&w->seed);
    p->vrot = 0.05f; p->life = 24;
    p->s0 = 0.6f; p->s1 = 1.5f;
    p->a0 = alpha_of(night, 0.9f); p->a1 = 0;
    p->add = 1;
    p->color = 0xFFE890u;
}

// Fireflies by the scenery strips at night: slow warm dots that drift and fade (additive).
static void firefly(Weather *w, Fx *fx, uint32_t frame) {
    Particle *p = fx_spawn(fx, FXP_FIREFLY, FXPRIO_WEATHER, frame);
    if (!p) return;
    bool left = fx_rand(&w->seed) < 0.5f;
    p->x = left ? 6.0f + 70.0f * fx_rand(&w->seed) : (float)cell_x(BW) + 12.0f + 70.0f * fx_rand(&w->seed);
    p->y = 50.0f + 150.0f * fx_rand(&w->seed);
    p->vx = (fx_rand(&w->seed) - 0.5f) * 0.3f; p->vy = (fx_rand(&w->seed) - 0.5f) * 0.3f;
    p->life = 150; p->s0 = 0.9f; p->s1 = 0.6f; p->a0 = 0.9f; p->a1 = 0;
    p->add = 1; p->color = 0xE8FF90u;
}

// Festival: a burst of confetti from the top, a big one when the night starts and a smaller, fainter one at dawn.
static void confetti(Weather *w, Fx *fx, bool night, uint32_t frame) {
    static const uint32_t COL[5] = {0xFF5A5Au, 0xFFD040u, 0x5AD05Au, 0x5AB0FFu, 0xE070FFu};
    int count = night ? 36 : 16;
    for (int i = 0; i < count; i++) {
        Particle *p = fx_spawn(fx, FXP_CONFETTI, FXPRIO_DECOR, frame);
        if (!p) return;
        p->x = 20.0f + 360.0f * fx_rand(&w->seed); p->y = -6.0f - 30.0f * fx_rand(&w->seed);
        p->vx = (fx_rand(&w->seed) - 0.5f) * 1.2f; p->vy = 1.2f + 1.4f * fx_rand(&w->seed);
        p->rot = 6.28f * fx_rand(&w->seed); p->vrot = (fx_rand(&w->seed) - 0.5f) * 0.4f;
        p->life = (uint16_t)(90 + 40 * fx_rand(&w->seed));
        p->s0 = 1.4f; p->s1 = 1.0f;
        p->a0 = alpha_of(night, 1.0f); p->a1 = night ? 0.5f : 0.1f;
        p->color = COL[(int)(fx_rand(&w->seed) * 5) % 5];
    }
}

void weather_step(Weather *w, Fx *fx, const Game *g, bool night, bool idleFull, uint32_t frame) {
    if (!w->seed) w->seed = 0x57A0F1u;
    uint8_t phase = night ? 2 : 1;
    bool changed = w->phase && w->phase != phase;   // a night starts or a dawn comes (not on the first frame seen)
    w->phase = phase;
    if (g->event != w->event) {   // the last strike's time stays, so the 120-frame gap holds across events; only the flash on screen stops
        w->event = g->event;
        if (w->event == EVT_STORM) {   // a new storm's first strike comes soon, but never inside the gap
            uint32_t first = frame + 40 + (uint32_t)(60 * fx_rand(&w->seed));
            if (w->nextFlash < first) w->nextFlash = first;
        }
    }
    // The event's own weather always plays; only the ambient effects below wait for full idle.
    switch (w->event) {
    case EVT_STORM: storm_rain(w, fx, night, frame); break;
    case EVT_COLD: cold_snow(w, fx, night, frame); break;
    case EVT_TAILWIND: tail_leaves(w, fx, night, frame); break;
    case EVT_BOUNTY: if (frame % (night ? 14 : 30) == 0) chest_glint(w, fx, g, night, frame); break;
    case EVT_FESTIVAL: if (changed) confetti(w, fx, night, frame); break;
    default: break;
    }
    if (idleFull) {
        if (w->event != EVT_BOUNTY && frame % (night ? 50 : 100) == 0) chest_glint(w, fx, g, night, frame);
        if (night && frame % 24 == 0) firefly(w, fx, frame);
    }
    if (w->event == EVT_STORM && frame >= w->nextFlash) {
        w->flashStart = frame;
        w->nextFlash = frame + WEATHER_FLASH_GAP + (uint32_t)(240 * fx_rand(&w->seed));
    }
}

// A strike: bright at once, fading over 12 frames with a flicker (a dip, then a second pulse).
float weather_flash(const Weather *w, uint32_t frame) {
    if (w->event != EVT_STORM || !w->flashStart || frame < w->flashStart || frame - w->flashStart >= FLASH_FRAMES) return 0;
    uint32_t t = frame - w->flashStart;
    float a = WEATHER_FLASH_MAX * (1.0f - (float)t / FLASH_FRAMES);
    return t >= 3 && t < 5 ? a * 0.2f : a;
}

uint8_t weather_prop(const Weather *w) {
    switch (w->event) {
    case EVT_FOG: return WPROP_FOG;
    case EVT_HEAT: return WPROP_SHIMMER;
    case EVT_MOON: return WPROP_MOON;
    case EVT_SWARM: case EVT_IRON: case EVT_MOB: return WPROP_BANNER;
    case EVT_QUAKE: return WPROP_CRACKS;
    case EVT_FESTIVAL: return WPROP_LANTERNS;
    default: return WPROP_NONE;
    }
}

uint32_t weather_banner_color(const Weather *w) {
    switch (w->event) {
    case EVT_SWARM: return 0xF09030u;   // orange: the fast ones
    case EVT_IRON: return 0x8AA0C8u;    // steel blue
    case EVT_MOB: return 0xD04848u;     // red: the boss's mob
    default: return 0;
    }
}

float weather_fog(const Weather *w, const Game *g, int row, bool night) {
    (void)w;
    if (night || !game_preview_hidden(g) || row != BH - 1) return 0;
    return 0.9f;
}

float weather_moon(const Weather *w, uint32_t frame) {
    if (w->event != EVT_MOON) return 0;
    return 0.85f + 0.15f * sinf((float)(frame % 100000) * 0.03f);   // breathes slowly
}
