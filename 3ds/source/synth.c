// Sound-effect synth: a port of source/sfx.c. The note sequencer (start_part, sfx_update) is the GBA's code
// line for line, but instead of writing sound registers it sets the state of four modelled DMG channels,
// which are then rendered at 32 kHz. Hardware behaviour kept:
//   squares: 50% duty, frequency register 2048 - 131072/hz (so the pitch is quantised as on the GBA),
//            hardware volume envelope: one step down every fade/64 s, restarted by each note
//   wave:    32 four-bit samples (SFX_WAVE), volume 100/75/50/25/0 % from the 0-15 level, no hardware fade
//   noise:   15-bit LFSR (the GBA code always clears the width bit), clock 524288 / r / 2^(s+1) Hz with r = 0 as 0.5,
//            output high while bit 0 is 0, seed 0x7FFF on each note, same envelope as the squares
// Cleaner than the GBA: squares are box-filtered over each sample (no aliasing), the wave table is interpolated,
// the noise is averaged over the LFSR clocks inside a sample, and the output is stereo with a small fixed pan.
// Music (source/music.c): three voices (sine lead, sine music-box arpeggio, triangle bass), each with its own envelope and
// volume, stepped once per 60 Hz tick exactly as the GBA's tick() (integer envelopes, fades, loop at the {0,0} marker);
// the oscillators are Q32 phase accumulators at the output rate (the GBA's PITCH table, rescaled from 10512 Hz so notes
// keep their Hz) reading the 256-entry SINE_ROM / triangle, here interpolated between entries.
// Mix balance (derived from the GBA's registers): SOUNDCNT_L 0xFF66 puts the four DMG channels at master volume 6 (7/8 of
// 8 steps), SOUNDCNT_H = 0x0002 | 0x0300 | 0x0800 sets them to 100% and Direct Sound A to 50% (bit 2 clear), both sides.
// In the mixer's units a DMG channel at level 15 swings +-7.5 steps x 7 = +-52.5, and an 8-bit Direct Sound sample is
// x4 at 100%, so x2 at 50%: +-127 -> +-254. An sfx channel at full level is +-1 in this file's channel units = +-GAIN,
// so one hardware unit is GAIN / 52.5 and one music sample unit 2 x GAIN / 52.5. The GBA mixes the voices as
// (w0*a0 + w1*a1 + w2*a2) >> 9, so a voice contributes w * amp * (2 / 512) * GAIN / 52.5.
// The result is that day music peaks at about a quarter of full scale, below a pair of full-volume effect channels.
// Declick: each channel's gain ramps linearly (full scale in 1.5 ms) whenever its volume changes or a note starts or is cut,
// and a retrigger keeps the oscillator phase while the channel is still sounding, so nothing steps in the output.
#include "synth.h"

static uint16_t sq_freq(int hz) { if (hz < 64) hz = 64; return (uint16_t)(2048 - 131072 / hz); }
static uint16_t wave_freq(int hz) { if (hz < 32) hz = 32; return (uint16_t)(2048 - 65536 / hz); }

// What the frequency registers work out to, in Hz.
static float sq_hz(uint16_t reg) { int d = 2048 - reg; return 131072.0f / (float)(d < 1 ? 1 : d); }
static float wave_hz(uint16_t reg) { int d = 2048 - reg; return 65536.0f / (float)(d < 1 ? 1 : d); }

// Wave channel has no hardware fade: volume steps 100%, 75%, 50%, 25%, off from a 0-15 level.
// Stored as 4 (100%) .. 1 (25%), 0 off.
static void wave_volume(Synth *s, int level) {
    s->chan[3].vol = level >= 13 ? 4 : level >= 10 ? 3 : level >= 6 ? 2 : level >= 2 ? 1 : 0;
}

static float noise_hz(int pitch) {
    int r = pitch & 7, sh = (pitch >> 4) & 15;
    float base = r ? 524288.0f / (float)r : 1048576.0f;   // divider 0 counts as 0.5
    return base / (float)(2 << sh);
}

static void start_note(Synth *s, int ch, SynthVoice *v) {
    const Note *n = v->note;
    SynthChan *c = &s->chan[ch];
    v->hz = n->pitch;
    int vol = v->quiet ? n->vol / 3 : n->vol;   // the echo plays at a third of the volume
    v->level = (uint8_t)vol;
    v->fadeTick = 0;
    v->age = 0;
    if (c->amp == 0) c->phase = 0;   // keep the phase when retriggering a sounding channel: no jump
    c->envAcc = 0;
    if (ch == 1 || ch == 2) {
        c->vol = vol;
        c->fade = n->fade;
        c->freq = sq_hz(sq_freq(n->pitch));
    } else if (ch == 3) {
        wave_volume(s, vol);
        c->fade = 0;
        c->freq = wave_hz(wave_freq(n->pitch));
    } else {
        c->vol = vol;
        c->fade = n->fade;
        c->lfsr = 0x7FFF;
        c->last = (c->lfsr & 1) ? -1.0f : 1.0f;   // the seed's own output level
        c->nphase = 0;
        c->nfreq = noise_hz(n->pitch & 0xF7);
    }
}

static void silence(Synth *s, int ch) {
    s->chan[ch].vol = 0;
    s->chan[ch].fade = 0;
}

void synth_init(Synth *s, uint32_t rate) {
    *s = (Synth){0};
    s->rate = rate ? rate : SYNTH_RATE;
    s->rampStep = 1000.0f / (1.5f * (float)s->rate);
    s->enabled = true;
    s->chan[4].lfsr = 0x7FFF;
    s->musOn = true;
    s->musRamp = 255.0f * 1000.0f / (1.5f * (float)s->rate);   // amplitude 0..255 in 1.5 ms
    for (int i = 0; i < 256; i++) {
        s->wave[W_SINE][i] = SINE_ROM[i];
        int tri = i < 64 ? i * 2 : i < 192 ? 255 - i * 2 : i * 2 - 512;   // -128..127 triangle
        s->wave[W_TRI][i] = (int8_t)(tri > 127 ? 127 : tri < -127 ? -127 : tri);
    }
    s->wave[W_SINE][256] = s->wave[W_SINE][0];
    s->wave[W_TRI][256] = s->wave[W_TRI][0];
}

void synth_sfx_enable(Synth *s, bool on) {
    s->enabled = on;
    if (!on) for (int ch = 1; ch <= 4; ch++) { silence(s, ch); s->voice[ch].note = 0; }
}

static void start_part(Synth *s, int ch, const Note *notes, int prio, int wait, int quiet) {
    if (!notes) return;
    SynthVoice *v = &s->voice[ch];
    if (v->note && v->prio > prio) return;   // something more important is playing here
    v->note = notes;
    v->left = notes->frames;
    v->prio = (uint8_t)prio;
    v->wait = (uint8_t)wait;
    v->quiet = (uint8_t)quiet;
    if (!wait) start_note(s, ch, v);
}

void synth_sfx(Synth *s, int id) {
    if (!s->enabled || id < 0 || id >= SFX_COUNT) return;
    const Effect *e = &EFFECTS[id];
    start_part(s, e->a.ch, e->a.notes, e->prio, 0, 0);
    start_part(s, e->b.ch, e->b.notes, e->prio, 0, 0);
    // Echo the melody (the wave-voice part) on square channel 1, if that channel isn't already in use by this effect.
    const Part *mel = e->a.ch == 3 ? &e->a : e->b.ch == 3 ? &e->b : 0;
    if (e->echo && mel && e->a.ch != 1 && e->b.ch != 1) start_part(s, 1, mel->notes, e->prio, e->echo, 1);
}

// One 60 Hz tick of the note clock (sfx_update).
static void update(Synth *s) {
    for (int ch = 1; ch <= 4; ch++) {
        SynthVoice *v = &s->voice[ch];
        SynthChan *c = &s->chan[ch];
        if (!v->note) continue;
        if (v->wait) { if (--v->wait == 0) start_note(s, ch, v); continue; }   // echo waiting to come in
        const Note *n = v->note;
        // Gentle vibrato on long notes of the wave voice, after a moment.
        if (ch == 3 && !n->slide && n->frames >= 14 && ++v->age > 8) {
            int wob = ((v->age >> 2) & 3) == 0 ? 0 : ((v->age >> 2) & 3) == 1 ? 1 : ((v->age >> 2) & 3) == 2 ? 0 : -1;
            c->freq = wave_hz(wave_freq(v->hz + wob * (v->hz / 90)));
        }
        // Pitch slide (square and wave channels).
        if (n->slide && ch != 4) {
            int hz = v->hz + n->slide;
            v->hz = (uint16_t)(hz < 40 ? 40 : hz);
            if (ch == 3) c->freq = wave_hz(wave_freq(v->hz));
            else c->freq = sq_hz(sq_freq(v->hz));
        }
        // Soft fade on the wave channel (the others fade in hardware).
        if (ch == 3 && n->fade && v->level > 0 && ++v->fadeTick >= n->fade) {
            v->fadeTick = 0;
            v->level--;
            wave_volume(s, v->level);
        }
        if (v->left > 0 && --v->left > 0) continue;
        v->note++;
        if (!v->note->frames) {   // effect finished: squares and noise ring out on their envelope; the wave voice stops
            v->note = 0;
            if (ch == 3) wave_volume(s, 0);
            continue;
        }
        v->left = v->note->frames;
        start_note(s, ch, v);
    }
}

// Hardware volume envelope: one step down every fade/64 s.
static void env_step(Synth *s, SynthChan *c) {
    if (!c->fade || c->vol <= 0) return;
    c->envAcc += 64;
    int period = c->fade * (int)s->rate;
    if (c->envAcc >= period) { c->envAcc -= period; c->vol--; }
}

// Mean of a 50% square over one sample: the box-filtered square, in -1..1.
// (Box filtering at 32 kHz leaves high squares aliased; on purpose, it keeps the GBA's bright edge.)
static float square_cov(float x0, float inc) {
    float x1 = x0 + inc;
    // F(x): area under the square (high for the first half of each cycle) from 0 to x.
    int i0 = (int)x0, i1 = (int)x1;
    float f0 = (float)i0 * 0.5f + ((x0 - (float)i0) < 0.5f ? (x0 - (float)i0) : 0.5f);
    float f1 = (float)i1 * 0.5f + ((x1 - (float)i1) < 0.5f ? (x1 - (float)i1) : 0.5f);
    return 2.0f * (f1 - f0) / inc - 1.0f;
}

static float chan_sample(Synth *s, int ch) {
    SynthChan *c = &s->chan[ch];
    float rate = (float)s->rate;
    // Declick: move the gain toward what the hardware volume asks for, at most rampStep per sample.
    float target = ch == 3 ? (float)c->vol * 0.25f : (float)c->vol / 15.0f;
    if (c->amp < target) { c->amp += s->rampStep; if (c->amp > target) c->amp = target; }
    else if (c->amp > target) { c->amp -= s->rampStep; if (c->amp < target) c->amp = target; }
    float unit = 0;
    if (ch == 1 || ch == 2) {
        if (c->amp > 0) unit = square_cov(c->phase, c->freq / rate);
        float p = c->phase + c->freq / rate;
        c->phase = p - (float)(int)p;
        env_step(s, c);
    } else if (ch == 3) {
        if (c->amp > 0) {
            float pos = c->phase * 32.0f;
            int i = (int)pos;
            float fr = pos - (float)i;
            int i2 = (i + 1) & 31;
            int a = (SFX_WAVE[i >> 1] >> ((i & 1) ? 0 : 4)) & 15;
            int b = (SFX_WAVE[i2 >> 1] >> ((i2 & 1) ? 0 : 4)) & 15;
            unit = ((float)a + ((float)b - (float)a) * fr - 7.5f) / 7.5f;
        }
        float p = c->phase + c->freq / rate;
        c->phase = p - (float)(int)p;
    } else {
        float sum = 0;
        int clocks = 0;
        c->nphase += c->nfreq / rate;
        while (c->nphase >= 1.0f) {
            c->nphase -= 1.0f;
            unsigned x = (unsigned)((c->lfsr ^ (c->lfsr >> 1)) & 1);
            c->lfsr = (uint16_t)((c->lfsr >> 1) | (x << 14));
            c->last = (c->lfsr & 1) ? -1.0f : 1.0f;   // output is high while bit 0 is 0
            sum += c->last;
            clocks++;
        }
        unit = clocks ? sum / (float)clocks : c->last;
        env_step(s, c);
    }
    return unit * c->amp;
}

// Small fixed pan per channel, left gain + right gain = 2 (same loudness as mono).
static const float PAN[5] = {0, -0.2f, 0.2f, 0.0f, 0.1f};
#define GAIN (0.19f * 32767.0f)

// ---- Music ----
#define LIM_K 20000.0f   // soft limiter: linear up to here...
#define LIM_M 32500.0f   // ...then bends smoothly toward this ceiling (never reaches full scale)

static void music_start_song(Synth *s, int song) {
    s->musCur = (uint8_t)song;
    for (int v = 0; v < 3; v++) {
        s->mus[v].pos = song ? SONGS[song].t[v].steps : 0;
        s->mus[v].left = 0;
        s->mus[v].env = 0;
    }
}

// Q32 phase step of a MIDI note at the output rate: the GBA's (PITCH, shifted by octave) scaled from 10512 Hz
// (16777216 / 1596 cycles) so the note has the same frequency.
static uint32_t music_inc(const Synth *s, int n) {
    int oct = n / 12 - 5;
    uint32_t inc = PITCH[n % 12];
    inc = oct >= 0 ? inc << oct : inc >> -oct;
    uint64_t den = 1596ull * s->rate;
    return (uint32_t)(((uint64_t)inc * 16777216ull + den / 2) / den);
}

// One 60 Hz tick of the music (music.c's tick): fades, note starts, envelopes and the amplitudes the voices aim for.
static void music_tick(Synth *s) {
    int target = (s->musOn && s->musWant == s->musCur && s->musCur) ? 64 : 0;
    if (s->musMaster > target) s->musMaster = (int16_t)(s->musMaster - 2); else if (s->musMaster < target) s->musMaster++;
    if (s->musMaster <= 0 && s->musCur != s->musWant) music_start_song(s, s->musWant);
    if (!s->musCur) { for (int v = 0; v < 3; v++) s->mus[v].amp = 0; return; }
    const Song *song = &SONGS[s->musCur];
    for (int v = 0; v < 3; v++) {
        MusVoice *o = &s->mus[v];
        const Track *t = &song->t[v];
        if (o->left == 0) {
            if (!o->pos->len) o->pos = t->steps;   // loop
            const Step *st = o->pos++;
            o->left = (uint16_t)(st->len * song->stepFrames);
            o->lastStep = 0;
            if (st->note) {
                o->inc = music_inc(s, st->note);
                o->env = t->env == ENV_PLUCK ? 255 : 0;
            } else o->lastStep = 1;   // a rest: let the last note die away
        }
        int e = o->env;
        if (o->lastStep || o->left <= 3) e = e * 3 / 4;                         // release (no clicks between notes)
        else if (t->env == ENV_PLUCK) e = e * 238 >> 8;                          // music box: ping, then fade
        else if (t->env == ENV_LEAD) { if (o->left + 6 >= (uint16_t)(o->pos[-1].len * song->stepFrames) && e < 255) e += 40; else if (e > 150) e = e * 252 >> 8; }
        else { if (e < 200 && o->left + 3 >= (uint16_t)(o->pos[-1].len * song->stepFrames)) e += 70; else if (e > 120) e = e * 250 >> 8; }
        if (e > 255) e = 255;
        o->env = (int16_t)e;
        o->amp = (uint8_t)((e * t->vol * s->musMaster) >> 14);
        o->left--;
    }
}

// Music for one output sample (the sum over the voices in `mask`, in output units, before the limiter).
// Each voice's gain moves toward its tick amplitude at most musRamp per sample, so a ping, a release or a fade never steps.
static float music_sample(Synth *s, unsigned mask) {
    float acc = 0;
    for (int v = 0; v < 3; v++) {
        MusVoice *o = &s->mus[v];
        float tg = s->musCur ? (float)o->amp : 0.0f;
        if (o->gain < tg) { o->gain += s->musRamp; if (o->gain > tg) o->gain = tg; }
        else if (o->gain > tg) { o->gain -= s->musRamp; if (o->gain < tg) o->gain = tg; }
        if (o->gain > 0 && (mask & (0x10u << v))) {
            const int8_t *w = s->wave[SONGS[s->musCur].t[v].wave];
            unsigned i = o->phase >> 24;
            float fr = (float)((o->phase >> 8) & 0xFFFF) * (1.0f / 65536.0f);
            acc += ((float)w[i] + (float)(w[i + 1] - w[i]) * fr) * o->gain;
        }
        o->phase += o->inc;
    }
    return acc;
}

// Soft limiter: identity up to LIM_K, then a smooth bend (first derivative continuous) toward LIM_M.
float synth_soft_limit(float x) {
    float a = x < 0 ? -x : x;
    if (a > LIM_K) {
        float u = (a - LIM_K) / (LIM_M - LIM_K);
        a = LIM_K + (LIM_M - LIM_K) * u / (1.0f + u);
    }
    return x < 0 ? -a : a;
}

void synth_music(Synth *s, int song) { if (song >= 0 && song < MUS_COUNT) s->musWant = (uint8_t)song; }
void synth_music_enable(Synth *s, bool on) { s->musOn = on; }

#define MUSIC_UNIT (2.0f / 512.0f * GAIN / 52.5f)   // output per (wave sample x amp), see the derivation above


void synth_render(Synth *s, int16_t *out, int frames) { synth_render_mask(s, out, frames, SYNTH_MASK_ALL); }

void synth_render_mask(Synth *s, int16_t *out, int frames, unsigned mask) {
    for (int i = 0; i < frames; i++) {
        float l = 0, r = 0;
        for (int ch = 1; ch <= 4; ch++) {
            float v = chan_sample(s, ch);
            if (!(mask & (1u << (ch - 1)))) continue;
            l += v * (1.0f - PAN[ch]);
            r += v * (1.0f + PAN[ch]);
        }
        l *= GAIN; r *= GAIN;
        float m = music_sample(s, mask) * MUSIC_UNIT;   // centred
        l = synth_soft_limit(l + m); r = synth_soft_limit(r + m);
        out[2 * i] = (int16_t)l;
        out[2 * i + 1] = (int16_t)r;
        s->tickAcc += 60;
        if (s->tickAcc >= s->rate) { s->tickAcc -= s->rate; update(s); music_tick(s); }
    }
}
