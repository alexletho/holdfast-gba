// The audio command queue and the pausable mixer; see audioq.h.
#include "audioq.h"
#include <string.h>

#define FADE_FRAMES 256

void audioq_init(AudioQ *q) { memset(q, 0, sizeof *q); }

static void slot_set(AudioQ *q, int i, uint32_t v) { __atomic_store_n(&q->slot[i], v, __ATOMIC_RELEASE); }

bool audioq_push(AudioQ *q, AudioCmd c) {
    switch (c.kind) {
    case AQ_MUSIC: slot_set(q, AQS_MUSIC, 0x100u | c.arg); return true;
    case AQ_SFX_ON: slot_set(q, AQS_SFX_ON, 0x100u | (c.arg ? 1u : 0u)); return true;
    case AQ_MUSIC_ON: slot_set(q, AQS_MUSIC_ON, 0x100u | (c.arg ? 1u : 0u)); return true;
    case AQ_PAUSE: slot_set(q, AQS_PAUSE, 0x200u | 1u); return true;
    case AQ_RESUME: slot_set(q, AQS_PAUSE, 0x200u); return true;
    case AQ_SFX: {
        uint32_t head = q->head;   // only this thread writes head
        uint32_t tail = __atomic_load_n(&q->tail, __ATOMIC_ACQUIRE);
        if (head - tail >= AQ_RING) { __atomic_fetch_add(&q->dropped, 1, __ATOMIC_RELAXED); return false; }
        q->ring[head & (AQ_RING - 1)] = c;
        __atomic_store_n(&q->head, head + 1, __ATOMIC_RELEASE);
        return true;
    }
    default: return false;
    }
}

int audioq_pop_all(AudioQ *q, AudioCmd *out, int max) {
    int n = 0;
    for (int i = 0; i < AQ_SLOTS && n < max; i++) {
        uint32_t v = __atomic_exchange_n(&q->slot[i], 0, __ATOMIC_ACQUIRE);
        if (!v) continue;
        uint8_t arg = (uint8_t)(v & 0xFF);
        switch (i) {
        case AQS_MUSIC: out[n++] = (AudioCmd){AQ_MUSIC, arg}; break;
        case AQS_SFX_ON: out[n++] = (AudioCmd){AQ_SFX_ON, arg}; break;
        case AQS_MUSIC_ON: out[n++] = (AudioCmd){AQ_MUSIC_ON, arg}; break;
        default: out[n++] = (AudioCmd){arg ? AQ_PAUSE : AQ_RESUME, 0}; break;
        }
    }
    uint32_t tail = q->tail;   // only this thread writes tail
    uint32_t head = __atomic_load_n(&q->head, __ATOMIC_ACQUIRE);
    while (tail != head && n < max) out[n++] = q->ring[tail++ & (AQ_RING - 1)];
    __atomic_store_n(&q->tail, tail, __ATOMIC_RELEASE);
    return n;
}

uint32_t audioq_dropped(const AudioQ *q) { return __atomic_load_n(&q->dropped, __ATOMIC_RELAXED); }

void audiomix_init(AudioMix *m, uint32_t rate) {
    memset(m, 0, sizeof *m);
    synth_init(&m->syn, rate);
    m->gain = 0.0f;   // the first sound fades in from zero
}

void audiomix_apply(AudioMix *m, AudioCmd c) {
    switch (c.kind) {
    case AQ_SFX: if (!m->paused) synth_sfx(&m->syn, c.arg); break;
    case AQ_MUSIC: synth_music(&m->syn, c.arg); break;
    case AQ_SFX_ON: synth_sfx_enable(&m->syn, c.arg != 0); break;
    case AQ_MUSIC_ON: synth_music_enable(&m->syn, c.arg != 0); break;
    case AQ_PAUSE: m->paused = true; break;
    case AQ_RESUME: m->paused = false; break;
    default: break;
    }
}

bool audiomix_render(AudioMix *m, int16_t *out, int frames) {
    if (m->paused && m->gain <= 0.0f) { memset(out, 0, (size_t)frames * 2 * sizeof *out); return false; }
    synth_render(&m->syn, out, frames);
    const float step = 1.0f / FADE_FRAMES, target = m->paused ? 0.0f : 1.0f;
    if (m->gain == target) return true;
    float g = m->gain;
    for (int i = 0; i < frames; i++) {
        if (g < target) { g += step; if (g > target) g = target; }
        else if (g > target) { g -= step; if (g < target) g = target; }
        out[2 * i] = (int16_t)(out[2 * i] * g);
        out[2 * i + 1] = (int16_t)(out[2 * i + 1] * g);
    }
    m->gain = g;
    return true;
}

float audio_worst_latency_ms(uint32_t rate) { return 1000.0f * (float)(AUDIO_BUF_FRAMES * AUDIO_QUEUE_MAX) / (float)rate; }

int audio_to_render(int queued) { return queued >= AUDIO_QUEUE_MAX ? 0 : AUDIO_QUEUE_MAX - queued; }

int audio_thread_prio(int core, int mainPrio) {
    if (core == 0) return mainPrio < 0x3F ? mainPrio + 1 : 0x3F;
    return mainPrio > 0x19 ? mainPrio - 1 : mainPrio;
}

void audio_fade_out(int16_t *dst, const int16_t *src, int frames) {
    for (int i = 0; i < frames; i++) {
        float g = 1.0f - (float)i / (float)(frames - 1);
        dst[2 * i] = (int16_t)(src[2 * i] * g);
        dst[2 * i + 1] = (int16_t)(src[2 * i + 1] * g);
    }
}
