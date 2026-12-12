#include "puppet.h"
#include <math.h>

#define TAU 6.2831853f

static uint32_t hash(uint32_t x) { x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; x ^= x >> 16; return x; }
static float clamp01(float u) { return u < 0 ? 0 : u > 1 ? 1 : u; }
float ease_out_back(float u) { const float c1 = 1.70158f, c3 = c1 + 1; float v = u - 1; return 1 + c3 * v * v * v + c1 * v * v; }
float ease_out_cubic(float u) { float v = 1 - u; return 1 - v * v * v; }
static float ease_in_out(float u) { return u < 0.5f ? 2 * u * u : 1 - (-2 * u + 2) * (-2 * u + 2) / 2; }
static float wave(uint32_t frame, uint32_t seed, float period) { return sinf(TAU * (float)((frame + (seed & 1023)) % 100000) / period); }

// Eyes open, or shut for 7 frames every 2.5-5 s.
static void blink(Pose *p, uint32_t seed, uint32_t frame) {
    uint32_t period = 150 + hash(seed) % 150, off = hash(seed ^ 0x9E37u) % period;
    bool shut = (frame + off) % period < 7;
    p->role[ROLE_EYES].hidden = shut;
    p->role[ROLE_EYES_SHUT].hidden = !shut;
}

void puppet_open_eyes(Pose *p) {
    p->role[ROLE_EYES].hidden = false;
    p->role[ROLE_EYES_SHUT].hidden = true;
}

// A cat at rest: it blinks; with full idle it breathes, sways its tail, twitches an ear and its glow pulses (the Ice
// Cat also shivers).
static void cat_idle(Pose *p, uint32_t seed, uint32_t frame, bool fullIdle, bool ice) {
    pose_rest(p);
    blink(p, seed, frame);
    p->role[ROLE_MUZZLE].hidden = true;
    p->role[ROLE_PUFF].hidden = true;
    if (fullIdle) {
        float b = wave(frame, seed, 160);
        p->role[ROLE_BODY].sy = 1 + 0.03f * b;
        p->role[ROLE_BODY].sx = 1 - 0.015f * b;
        p->role[ROLE_HEAD].angle = 0.035f * wave(frame, seed * 3, 220);
        p->role[ROLE_TAIL].angle = 0.22f * wave(frame, seed * 7, 90);
        if (ice) p->role[ROLE_BODY].dx = 0.3f * wave(frame, hash(seed ^ 0x1CE5u), 6);   // the Ice Cat shivers: 10 Hz, its own phase
        p->role[ROLE_GLOW].alpha = 0.8f + 0.2f * wave(frame, seed, 120);
        // An ear twitch every few seconds.
        uint32_t period = 240 + hash(seed * 5) % 200, k = (frame + hash(seed)) % period;
        if (k < 10) p->role[(hash(seed + frame / period) & 1) ? ROLE_EAR_L : ROLE_EAR_R].angle =
            ((hash(seed + frame / period) & 1) ? -0.35f : 0.35f) * sinf((float)k / 10 * 3.14159f);
    }
}

// The Tower Cat's paw swipe.
static void tower_shot(Pose *p, uint32_t frame, const PuppetTimes *t) {
    if (!t->shot || frame < t->shot || frame - t->shot >= PUPPET_SHOT_FRAMES) return;
    float f = (float)(frame - t->shot), up;
    if (f < 4) up = ease_out_cubic(f / 4);
    else if (f < 6) up = 1;
    else up = 1 - ease_in_out((f - 6) / (PUPPET_SHOT_FRAMES - 6));
    p->role[ROLE_PAW_R].angle = -2.3f * up;
    p->role[ROLE_BODY].angle = 0.08f * up;
    p->role[ROLE_HEAD].angle += -0.06f * up;
    p->role[ROLE_BODY].sy *= 1 - 0.04f * up;
}

// A cat that shoots sideways faces the side it last shot (the whole cat mirrored).
static void face_shot_side(Pose *p, const PuppetTimes *t) {
    if (t->shotDir < 0) p->role[ROLE_BODY].sx = -p->role[ROLE_BODY].sx;
}

// The Gun Cat's shot kicks the popgun up around its grip (out in 3 frames, back in 9) and pops a cork star at the
// muzzle for 4 frames.
static void gun_shot(Pose *p, uint32_t frame, const PuppetTimes *t) {
    face_shot_side(p, t);
    if (!t->shot || frame < t->shot || frame - t->shot >= PUPPET_SHOT_FRAMES) return;
    uint32_t k = frame - t->shot;
    float f = (float)k, kick;
    if (f < 3) kick = ease_out_cubic(f / 3);
    else if (f < 12) kick = 1 - ease_in_out((f - 3) / 9);
    else kick = 0;
    p->role[ROLE_GUN].angle = -0.5f * kick;
    p->role[ROLE_BODY].sy *= 1 - 0.03f * kick;
    if (k >= 1 && k < 5) {
        static const float POP[4] = {0.7f, 1.15f, 1.0f, 0.8f};
        PartPose *m = &p->role[ROLE_MUZZLE];
        m->hidden = false;
        m->sx = m->sy = POP[k - 1];
        m->alpha = k == 4 ? 0.6f : 1;
    }
}

// The Archer Cat's shot: draw (the paw, resting on the string, pulls back 0.9 rad over 5 frames; the string follows
// it and the bow tilts 0.15), release (all snap back in 2), settle (the bow wobbles to rest in 11).
// The string is two halves, each turning around its nock so its end stays on the paw. Design units (Cats.swift):
// the string runs x = 40, from the top nock y = 44 to the bottom nock y = 92, and the paw rests on it at (40, 77),
// turning around its pivot (47, 64) under the chin.
static void string_follows_paw(Pose *p, float pawAngle) {
    const float qx = 47, qy = 64, rx = 40 - qx, ry = 77 - qy, sx = 40, top = 44, bot = 92;
    float c = cosf(pawAngle), s = sinf(pawAngle);
    float px = qx + rx * c - ry * s, py = qy + rx * s + ry * c;   // where the paw is now
    p->role[ROLE_STRING_U].angle = atan2f(-(px - sx), py - top);   // the upper half hangs from its nock down to the paw
    p->role[ROLE_STRING_L].angle = atan2f(px - sx, bot - py);      // the lower half rises from its nock up to the paw
}

static void archer_shot(Pose *p, uint32_t frame, const PuppetTimes *t) {
    face_shot_side(p, t);
    if (!t->shot || frame < t->shot || frame - t->shot >= PUPPET_SHOT_FRAMES) return;
    float f = (float)(frame - t->shot), paw, bow;
    if (f <= 5) { paw = ease_in_out(f / 5); bow = paw; }
    else if (f < 7) { paw = bow = 1 - (f - 5) / 2; }
    else { paw = 0; bow = -0.3f * sinf(TAU * (f - 7) / 8) * (1 - (f - 7) / 11); }   // the bow's recoil, dying away
    p->role[ROLE_PAW_R].angle = -0.9f * paw;
    p->role[ROLE_BOW].angle = 0.15f * bow;
    string_follows_paw(p, p->role[ROLE_PAW_R].angle);
    p->role[ROLE_HEAD].angle += 0.03f * paw;
}

// The Ice Cat's shot: it blows a frost puff in front of its mouth that grows from 0.3 to 1.1 and fades over 12 frames (to 0 over the last 4, never cut)
// (big and bright at once, so it reads at game size), and its head tips forward 0.1 rad and back.
static void ice_shot(Pose *p, uint32_t frame, const PuppetTimes *t) {
    if (!t->shot || frame < t->shot || frame - t->shot >= PUPPET_SHOT_FRAMES) return;
    uint32_t k = frame - t->shot;
    float f = (float)k, tip;
    if (f < 4) tip = ease_out_cubic(f / 4);
    else if (f < 8) tip = 1;
    else tip = 1 - ease_in_out((f - 8) / (PUPPET_SHOT_FRAMES - 8));
    p->role[ROLE_HEAD].angle += 0.1f * tip;
    if (k < 12) {
        PartPose *m = &p->role[ROLE_PUFF];
        m->hidden = false;
        m->sx = m->sy = 0.3f + 0.8f * ease_out_cubic(f / 11);
        // Full at first, easing to 0.56 by frame 7, then fading to nothing over the last 4 frames (no step over 0.14).
        m->alpha = k < 4 ? 1 : k < 8 ? 1 - 0.11f * (f - 3) : 0.56f * (float)(12 - k) / 4;
    }
}

// Reactions, shared by every cat that has eyes (the four families and the Iceberg Cat). A base hit: the cat squashes
// (sy 0.9) and shuts its eyes for 8 frames. A cheer after a night with no damage: two 3 px hops over 30 frames, eyes
// shut happy, each cat starting 0-19 frames late (by its tile id) so the board never hops in step. A glance (full
// idle only): the eyes shift 1 px toward the nearest mouse. lookY: -1 up, 1 down.
#define CHEER_HOP_FRAMES 15
#define CHEER_STAGGER 20
static void cat_reactions(Pose *p, uint32_t seed, uint32_t frame, const PuppetTimes *t, bool fullIdle) {
    bool shut = false;
    if (t->flinch && frame >= t->flinch && frame - t->flinch < 8) {
        p->role[ROLE_BODY].sy *= 0.9f;
        shut = true;
    }
    if (t->cheer) {
        uint32_t start = t->cheer + hash(seed ^ 0xC4EE5u) % CHEER_STAGGER;
        if (frame >= start && frame - start < 2 * CHEER_HOP_FRAMES) {
            float u = (float)((frame - start) % CHEER_HOP_FRAMES) / CHEER_HOP_FRAMES;
            p->role[ROLE_BODY].dy -= 3 * sinf(3.14159f * u);
            shut = true;
        }
    }
    if (shut) {
        p->role[ROLE_EYES].hidden = true;
        p->role[ROLE_EYES_SHUT].hidden = false;
    }
    if (fullIdle && t->lookY) p->role[ROLE_EYES].dy = p->role[ROLE_EYES_SHUT].dy = (float)t->lookY;
}

// The merge pop: the cat springs up from small with a wobble on a growing card, then its level stars pop in.
static void cat_pop(Pose *p, uint32_t frame, const PuppetTimes *t) {
    if (!t->pop || frame < t->pop || frame - t->pop >= PUPPET_POP_FRAMES) return;
    float f = (float)(frame - t->pop);
    float u = clamp01(f / 20), s = 0.2f + 0.8f * ease_out_back(u), wob = 0.16f * sinf(TAU * u) * (1 - u);
    p->role[ROLE_BODY].sx *= s * (1 - wob);
    p->role[ROLE_BODY].sy *= s * (1 + wob);
    float c = 0.6f + 0.4f * ease_out_back(clamp01(f / 14));
    p->role[ROLE_CARD].sx = p->role[ROLE_CARD].sy = c;
    p->role[ROLE_GLOW].alpha *= clamp01(f / 20);
    for (int i = 0; i < 4; i++) {
        float start = 6 * (float)i;   // the level stars appear one by one, 6 frames apart
        PartPose *st = &p->role[ROLE_STAR1 + i];
        if (f < start) { st->hidden = true; continue; }
        float k = 0.2f + 0.8f * ease_out_back(clamp01((f - start) / 8));
        st->sx = st->sy = k;
    }
}

// A sparkle that pulses for 24 frames every 2-4 s (its own period and phase from the seed): it swells, turns a
// little and fades away. Hidden the rest of the time.
static void glint_pulse(Pose *p, uint32_t k) {
    PartPose *g = &p->role[ROLE_GLINT];
    if (k >= 24) { g->hidden = true; return; }
    float u = (float)k / 24, s = sinf(3.14159f * u);
    g->hidden = false;
    g->sx = g->sy = 0.25f + 0.85f * s;
    g->alpha = s;
    g->angle = 0.8f * u;
}
static void glint(Pose *p, uint32_t seed, uint32_t frame) {
    uint32_t period = 120 + hash(seed * 3 + 1) % 120;
    glint_pulse(p, (frame + hash(seed ^ 0xA5C3u)) % period);
}

// A chest at rest: the lid shut; with full idle its glint pulses (the Gold Chest's glow too).
static void chest_idle(Pose *p, uint32_t seed, uint32_t frame, bool fullIdle) {
    pose_rest(p);
    p->role[ROLE_GLINT].hidden = true;
    if (!fullIdle) return;
    glint(p, seed, frame);
    p->role[ROLE_GLOW].alpha = 0.8f + 0.2f * wave(frame, seed, 120);
}

// Opening a chest: the lid flips back around its hinge, -1.9 rad in 8 frames, and stays there.
static void chest_open(Pose *p, uint32_t frame, const PuppetTimes *t) {
    if (!t->open || frame < t->open) return;
    p->role[ROLE_LID].angle = -1.9f * ease_out_cubic(clamp01((float)(frame - t->open) / 8));
    p->role[ROLE_GLINT].hidden = true;
}

// The raw tiles at rest (only full idle moves them): the yarn's thread swings, the catnip's leaves sway, the feather
// sways, the ice cube glints and the coin turns on its edge once in 3 s (sx = cos, never quite edge-on so it never
// vanishes).
static void raw_idle(Pose *p, Tile t, uint32_t frame, bool fullIdle) {
    uint32_t seed = t.id;
    pose_rest(p);
    p->role[ROLE_GLINT].hidden = true;
    if (!fullIdle) return;
    switch (t.kind) {
    case K_SENTRY:
        p->role[ROLE_BALL].angle = 0.05f * wave(frame, seed, 200);
        p->role[ROLE_THREAD].angle = 0.18f * wave(frame, seed * 3, 110);
        break;
    case K_LAUNCHER:
        p->role[ROLE_BODY].angle = 0.04f * wave(frame, seed * 3, 170);
        p->role[ROLE_LEAF].angle = 0.11f * wave(frame, seed, 130);
        break;
    case K_LANCER:
        p->role[ROLE_BODY].angle = 0.09f * wave(frame, seed, 150);
        break;
    case K_FROST:
        glint(p, seed, frame);
        break;
    case K_CACHE: {
        float c = cosf(TAU * (float)((frame + hash(seed) % 180) % 180) / 180);
        p->role[ROLE_ITEM].sx = fabsf(c) < 0.1f ? (c < 0 ? -0.1f : 0.1f) : c;
        break;
    }
    }
}

// An iceberg cat at rest: it blinks like the cats; with full idle berg and cat bob on the water (dy +-0.8 px, 4 s,
// phase from the tile id) and the level IV glow pulses. The cat rides the berg (its child), so one dy moves both.
static void iceberg_idle(Pose *p, Tile t, uint32_t frame, bool fullIdle) {
    pose_rest(p);
    blink(p, t.id, frame);
    if (!fullIdle) return;
    p->role[ROLE_ITEM].dy = 0.8f * wave(frame, t.id, 240);
    p->role[ROLE_GLOW].alpha = 0.8f + 0.2f * wave(frame, t.id, 120);
}

void puppet_tile(Pose *p, Tile t, uint32_t frame, const PuppetTimes *pt, bool fullIdle) {
    static const PuppetTimes none = {0};
    if (!pt) pt = &none;
    if (t.tier == 0) { raw_idle(p, t, frame, fullIdle); return; }
    if (t.kind == K_CACHE) {
        chest_idle(p, t.id, frame, fullIdle);
        chest_open(p, frame, pt);
        cat_pop(p, frame, pt);
        return;
    }
    if (t.kind == K_ICEBERG) {   // no shots: icebergs only slow mice
        iceberg_idle(p, t, frame, fullIdle);
        cat_reactions(p, t.id, frame, pt, fullIdle);
        cat_pop(p, frame, pt);
        return;
    }
    cat_idle(p, t.id, frame, fullIdle, t.kind == K_FROST);
    if (t.kind == K_SENTRY) tower_shot(p, frame, pt);
    else if (t.kind == K_LAUNCHER) gun_shot(p, frame, pt);
    else if (t.kind == K_LANCER) archer_shot(p, frame, pt);
    else if (t.kind == K_FROST) ice_shot(p, frame, pt);
    cat_reactions(p, t.id, frame, pt, fullIdle);
    cat_pop(p, frame, pt);
}

// How each mouse type walks: the legs' period in frames and stride in px, and how far the body bounces (px) on each step.
typedef struct { float period, stride, bounce; } Gait;
static const Gait GAIT[E_COUNT] = {
    {16, 1.2f, 0},      // Mouse
    {10, 1.4f, 0},      // Shrew: quick and twitchy
    {22, 1.0f, 1.2f},   // Rat: heavy
    {28, 1.6f, 2},      // Rat King: stomps
};

bool puppet_mouse_footfall(int type, uint32_t seed, uint32_t frame) {
    if (type != E_BOSS) return false;
    uint32_t half = (uint32_t)(GAIT[E_BOSS].period / 2), t = frame + seed * 5;   // |sin| peaks at a quarter of the period, then every half
    return t % half == half / 2;
}

void puppet_mouse(Pose *p, int type, uint32_t seed, uint32_t frame, int flash, bool slowed) {
    if (type < 0 || type >= E_COUNT) type = E_GRUNT;
    const Gait *gt = &GAIT[type];
    pose_rest(p);
    uint32_t t = frame + seed * 5;
    // The Shrew hitches: every 7th step, by seed, it hangs for a frame.
    if (type == E_RUNNER && t % 10 == 0 && t > 0 && (t / 10) % 7 == hash(seed) % 7) t--;
    float ph = TAU * (float)(t % 100000) / gt->period, s = sinf(ph);
    p->role[ROLE_LEG_FL].dy = p->role[ROLE_LEG_BR].dy = -gt->stride * s;
    p->role[ROLE_LEG_FR].dy = p->role[ROLE_LEG_BL].dy = gt->stride * s;
    p->role[ROLE_BODY].angle = 0.07f * s;
    p->role[ROLE_HEAD].angle = -0.05f * s;
    p->role[ROLE_TAIL].angle = 0.35f * sinf(ph + 1);
    p->role[ROLE_EAR_L].angle = 0.1f * s;
    p->role[ROLE_EAR_R].angle = -0.1f * s;
    p->role[ROLE_BODY].dy = gt->bounce * fabsf(s);   // down on each footfall
    p->role[ROLE_GLINT].hidden = true;
    if (type == E_BRUTE) glint_pulse(p, (frame + hash(seed ^ 0x5A17u)) % 180);   // its plate catches the light every 3 s
    if (type == E_BOSS) {
        p->role[ROLE_CROWN].dy = fabsf(sinf(ph - 0.5f));   // the crown bobs a px after each stomp
        p->role[ROLE_CAPE].angle = 0.12f * sinf(ph + 1.2f);
    }
    if (slowed) {
        p->frost = 1;
        p->role[ROLE_BODY].dx = ((frame + seed) >> 1 & 1) ? -0.4f : 0.4f;   // 15 Hz
    }
    if (flash > 0) { p->flash = 0.85f; p->role[ROLE_BODY].dy = 1.5f; }
}

// The guide: blinks like a cat, bobs gently (a 3 s breath: body 0.5 px, head a touch more and late, the spyglass arm
// and the tail sway). Talking: a syllable every 8 frames (7.5 Hz); the open mouth's height changes with each one, the
// head dips and lifts with it and nods a little.
void puppet_guide_pose(Pose *p, uint32_t frame, bool talking, uint32_t seed) {
    pose_rest(p);
    blink(p, seed, frame);
    float b = wave(frame, seed, 180);
    p->role[ROLE_BODY].dy = -0.25f * b;
    p->role[ROLE_HEAD].dy = -0.15f * wave(frame, seed, 180 + 6);
    p->role[ROLE_PAW_R].angle = 0.05f * wave(frame, seed * 3, 240);
    p->role[ROLE_TAIL].angle = 0.12f * wave(frame, seed * 7, 130);
    p->role[ROLE_MOUTH_OPEN].hidden = true;
    if (!talking) return;
    const uint32_t SYLLABLE = 8;
    uint32_t k = frame % SYLLABLE, n = frame / SYLLABLE;
    bool open = k < 5;   // open for 5 frames, closed for 3
    p->role[ROLE_MOUTH].hidden = open;
    p->role[ROLE_MOUTH_OPEN].hidden = !open;
    if (open) {
        float size = 0.65f + 0.35f * (float)(hash(seed + n * 977u) % 100) / 99.0f;   // each syllable opens a different amount
        p->role[ROLE_MOUTH_OPEN].sy = size;
        p->role[ROLE_MOUTH_OPEN].sx = 0.85f + 0.15f * size;
    }
    float s = sinf(TAU * (float)k / (float)SYLLABLE);
    p->role[ROLE_HEAD].dy += 0.5f * s - 0.35f;   // dips with each syllable (about 1 px in all)
    p->role[ROLE_HEAD].angle = 0.03f * wave(frame, seed, 28);
}
