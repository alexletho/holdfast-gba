#include "fx.h"
#include <math.h>
#include <string.h>

#define TAU 6.2831853f
#define SHAKE_MAX 4.0f

// The same integer hash as puppet.c's (that one is static there).
uint32_t fx_hash(uint32_t x) { x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; x ^= x >> 16; return x; }

float fx_rand(uint32_t *seed) {
    *seed = *seed * 1664525u + 1013904223u;
    return (float)(fx_hash(*seed) >> 8) / 16777216.0f;
}

void fx_reset(Fx *fx) { memset(fx, 0, sizeof *fx); }

static const struct { uint8_t frames, frameLen; } FLIP_TABLE[FXF_COUNT] = {
    {6, 3}, {6, 3}, {5, 5}, {6, 7}, {5, 3},   // poof, splash, merge, chest, dust: as many frames as the art (fx sheet) has
};

Particle *fx_spawn(Fx *fx, uint8_t kind, uint8_t prio, uint32_t frame) {
    if (prio > FXPRIO_GLOW) prio = FXPRIO_GLOW;
    int slot;
    if (fx->n < FX_CAP) slot = fx->n++;
    else {
        int low = 0;
        while (low < 4 && !fx->cnt[low]) low++;
        if (low > prio) return NULL;   // O(1): everything live outranks this spawn
        slot = fx->cursor % fx->n;     // the victim: next particle of the lowest live priority, scanning on from the last one
        while (fx->p[slot].prio != low) slot = slot + 1 == fx->n ? 0 : slot + 1;
        fx->cursor = slot + 1;
        fx->cnt[low]--;
    }
    fx->cnt[prio]++;
    Particle *p = &fx->p[slot];
    memset(p, 0, sizeof *p);
    p->s0 = p->s1 = 1; p->a0 = p->a1 = 1; p->life = 60; p->color = 0xFFFFFFFFu;
    p->start = frame; p->kind = kind; p->prio = prio;
    return p;
}

void fx_burst(Fx *fx, uint8_t kind, uint8_t prio, int count, float x, float y, float speed, uint32_t seed, uint32_t frame) {
    fx_burst_styled(fx, kind, prio, count, x, y, speed, seed, frame, 0xFFFFFFFFu, false, 0, 0);
}

void fx_burst_styled(Fx *fx, uint8_t kind, uint8_t prio, int count, float x, float y, float speed, uint32_t seed, uint32_t frame,
                     uint32_t color, bool add, float ay, uint16_t tag) {
    uint32_t s = fx_hash(seed);
    for (int i = 0; i < count; i++) {
        float ang = fx_rand(&s) * TAU, sp = speed * (0.4f + 0.6f * fx_rand(&s));
        float life = 20.0f + 20.0f * fx_rand(&s), rot = fx_rand(&s) * TAU, vrot = (fx_rand(&s) - 0.5f) * 0.3f;
        Particle *p = fx_spawn(fx, kind, prio, frame);
        if (!p) return;   // every live particle outranks this burst: the rest would be refused too
        p->x = x; p->y = y; p->vx = cosf(ang) * sp; p->vy = sinf(ang) * sp;
        p->rot = rot; p->vrot = vrot; p->s0 = 1; p->s1 = 0.3f; p->a0 = 1; p->a1 = 0;
        p->life = (uint16_t)life;
        p->color = color; p->add = add; p->ay = ay; p->tag = tag;   // set on the slot fx_spawn returned, wherever a full pool put it
    }
}

Flip *fx_flip(Fx *fx, uint8_t kind, float x, float y, uint32_t frame, uint32_t seed) {
    if (kind >= FXF_COUNT) return NULL;
    int slot = -1;
    for (int i = 0; i < FX_FLIPS; i++) if (!fx->f[i].live) { slot = i; break; }
    if (slot < 0) {   // a full ring replaces its oldest
        slot = 0;
        for (int i = 1; i < FX_FLIPS; i++) if (fx->f[i].start < fx->f[slot].start) slot = i;
    }
    uint32_t s = fx_hash(seed);
    Flip *f = &fx->f[slot];
    memset(f, 0, sizeof *f);
    f->x = x; f->y = y; f->scale = 0.9f + 0.2f * fx_rand(&s); f->rot = (fx_rand(&s) - 0.5f) * 0.6f;
    f->start = frame; f->kind = kind; f->frames = FLIP_TABLE[kind].frames; f->frameLen = FLIP_TABLE[kind].frameLen;
    f->live = 1; f->tint = 0xFFFFFFFFu;
    return f;
}

int fx_flip_frame(const Flip *f, uint32_t frame) {
    if (!f->live || !f->frameLen) return -1;
    uint32_t k = frame < f->start ? 0 : (frame - f->start) / f->frameLen;
    return k >= f->frames ? -1 : (int)k;
}

void fx_step(Fx *fx, uint32_t frame) {
    int w = 0;
    memset(fx->cnt, 0, sizeof fx->cnt);
    for (int i = 0; i < fx->n; i++) {
        Particle p = fx->p[i];
        if (frame < p.start) { fx->cnt[p.prio]++; fx->p[w++] = p; continue; }   // not started yet (a delayed spawn): kept as is
        if (frame - p.start >= p.life) continue;   // expired
        p.vx += p.ax; p.vy += p.ay;
        p.x += p.vx; p.y += p.vy; p.rot += p.vrot;
        fx->cnt[p.prio]++;
        fx->p[w++] = p;
    }
    fx->n = w;
    for (int i = 0; i < FX_FLIPS; i++)
        if (fx->f[i].live && fx_flip_frame(&fx->f[i], frame) < 0) fx->f[i].live = 0;
}

static float shake_now(const Fx *fx, uint32_t frame) {
    if (fx->shakeAmp <= 0 || !fx->shakeLen || frame < fx->shakeStart) return 0;
    uint32_t t = frame - fx->shakeStart;
    if (t >= fx->shakeLen) return 0;
    return fx->shakeAmp * (1.0f - (float)t / fx->shakeLen);
}

void fx_shake(Fx *fx, float amp, int frames, uint32_t frame) {
    if (amp <= 0 || frames <= 0) return;
    if (amp > SHAKE_MAX) amp = SHAKE_MAX;
    if (frames > 65535) frames = 65535;
    if (amp < shake_now(fx, frame)) return;   // a weaker shake never lowers a stronger one
    fx->shakeAmp = amp; fx->shakeStart = frame; fx->shakeLen = (uint16_t)frames;
}

void fx_shake_offset(const Fx *fx, uint32_t frame, float *dx, float *dy) {
    float a = shake_now(fx, frame);
    if (a <= 0) { *dx = *dy = 0; return; }
    uint32_t h = fx_hash(frame * 2654435761u + 0x5A4Eu);
    // each axis within +-a/sqrt(2), so the offset's length never passes a
    *dx = ((float)(h & 0xFFFF) / 32767.5f - 1.0f) * a * 0.7071f;
    *dy = ((float)(h >> 16) / 32767.5f - 1.0f) * a * 0.7071f;
}

void fx_flash(Fx *fx, float amp, int frames, uint32_t frame) {
    if (amp <= 0 || frames <= 0) return;
    if (amp > FX_FLASH_MAX) amp = FX_FLASH_MAX;
    if (frames > 65535) frames = 65535;
    if (amp < fx_flash_alpha(fx, frame)) return;
    fx->flashAmp = amp; fx->flashStart = frame; fx->flashLen = (uint16_t)frames;
}

float fx_flash_alpha(const Fx *fx, uint32_t frame) {
    if (fx->flashAmp <= 0 || !fx->flashLen || frame < fx->flashStart) return 0;
    uint32_t t = frame - fx->flashStart;
    return t >= fx->flashLen ? 0 : fx->flashAmp * (1.0f - (float)t / fx->flashLen);
}

void fx_shake_pixels(const Fx *fx, uint32_t frame, int *dx, int *dy) {
    float fx_, fy_;
    fx_shake_offset(fx, frame, &fx_, &fy_);
    *dx = (int)lroundf(fx_); *dy = (int)lroundf(fy_);
    if (shake_now(fx, frame) > 0 && !*dx && !*dy) {
        uint32_t h = fx_hash(frame * 2246822519u + 0x91Fu);
        if (h & 1) *dx = h & 2 ? 1 : -1; else *dy = h & 2 ? 1 : -1;
    }
}
