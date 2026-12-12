// Host tests for the sound-effect synth (synth.c): every effect sounds and ends, priorities, pitch, on/off, determinism.
#include "synth.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, msg); failures++; } } while (0)

#define FRAME 533   // samples per 60 Hz frame at 32 kHz (533.3)
#define MAXS (SYNTH_RATE * 4)

static Synth S, S2;
static int16_t BUF[MAXS * 2], BUF2[MAXS * 2];

static int peak(const int16_t *b, int frames) {
    int p = 0;
    for (int i = 0; i < frames * 2; i++) { int v = b[i] < 0 ? -b[i] : b[i]; if (v > p) p = v; }
    return p;
}

static int ring_frames(int vol, int fade) { return (vol * fade * 60 + 63) / 64; }   // envelope: one step per fade/64 s

// Frame at which a part has surely ended: a wave voice stops with its last note; squares and noise ring out on their envelope.
// `quiet`: the echo plays the notes on a square at a third of the volume. 9999 = never ends (held last note).
static int part_end(const Part *p, int delay, int quiet) {
    if (!p->notes) return 0;
    int t = 0;
    for (const Note *q = p->notes; q->frames; q++) {
        if (!(q + 1)->frames) {
            if (p->ch == 3 && !quiet) return delay + t + q->frames;
            int vol = quiet ? q->vol / 3 : q->vol;
            if (vol > 0 && !q->fade) return 9999;
            int ring = vol ? ring_frames(vol, q->fade) : 0;
            return delay + t + (ring > q->frames ? ring : q->frames);
        }
        t += q->frames;
    }
    return 0;
}

static int effect_end(const Effect *e) {
    int n = part_end(&e->a, 0, 0), m = part_end(&e->b, 0, 0);
    if (m > n) n = m;
    const Part *mel = e->a.ch == 3 ? &e->a : e->b.ch == 3 ? &e->b : 0;
    if (e->echo && mel && e->a.ch != 1 && e->b.ch != 1) {
        m = part_end(mel, e->echo, 1);
        if (m > n) n = m;
    }
    return n;
}

static void test_synth_each_sfx(void) {
    for (int id = 0; id < SFX_COUNT; id++) {
        const Effect *e = &EFFECTS[id];
        int end = effect_end(e);
        char m[96];
        snprintf(m, sizeof m, "sfx %d ends (no held last note)", id);
        CHECK(end < 200, m);
        if (end >= 200) continue;
        synth_init(&S, SYNTH_RATE);
        synth_sfx(&S, id);
        synth_render(&S, BUF, 2 * 534);
        snprintf(m, sizeof m, "sfx %d sounds within 2 frames", id);
        CHECK(peak(BUF, 2 * 534) > 0, m);
        // Render to the end + 3 frames; the frame after must be silent.
        synth_init(&S, SYNTH_RATE);
        synth_sfx(&S, id);
        int from = (end + 3) * 533 + end / 3 * 1;   // frames are 533.33 samples
        int total = from + FRAME;
        if (total > MAXS) total = MAXS;
        synth_render(&S, BUF, total);
        snprintf(m, sizeof m, "sfx %d is silent within its length + echo + 3 frames", id);
        CHECK(peak(BUF + (size_t)(total - FRAME) * 2, FRAME) == 0, m);
    }
}

// Render `pre` samples, play `a`, render `mid`, play `b` (if >= 0), render the rest, to `out`.
static void play2m(Synth *s, int16_t *out, int total, int a, int mid, int b, unsigned mask) {
    synth_init(s, SYNTH_RATE);
    synth_sfx(s, a);
    synth_render_mask(s, out, mid, mask);
    if (b >= 0) synth_sfx(s, b);
    synth_render_mask(s, out + (size_t)mid * 2, total - mid, mask);
}
static void play2(Synth *s, int16_t *out, int total, int a, int mid, int b) { play2m(s, out, total, a, mid, b, 0xF); }

static void test_synth_priority(void) {
    int total = 100 * FRAME;
    // A match (prio 3) is not cut by a shot (prio 1) 5 frames later: output identical to match-only.
    play2(&S, BUF, total, SFX_MATCH, 5 * FRAME, SFX_SHOOT);
    play2(&S2, BUF2, total, SFX_MATCH, 5 * FRAME, -1);
    CHECK(memcmp(BUF, BUF2, (size_t)total * 4) == 0, "a shot does not interrupt a match");
    // A shot then a match: the match replaces it (the tail equals a match played after the same silence/offset).
    play2(&S, BUF, total, SFX_SHOOT, FRAME, SFX_MATCH);
    // (square 1 keeps its oscillator phase through a retrigger to avoid a click, so compare channels 2-4.)
    play2m(&S, BUF, total, SFX_SHOOT, FRAME, SFX_MATCH, 0xE);
    synth_init(&S2, SYNTH_RATE);
    synth_render_mask(&S2, BUF2, FRAME, 0xE);
    synth_sfx(&S2, SFX_MATCH);
    synth_render_mask(&S2, BUF2 + (size_t)FRAME * 2, total - FRAME, 0xE);
    CHECK(memcmp(BUF + (size_t)20 * FRAME * 2, BUF2 + (size_t)20 * FRAME * 2, (size_t)(total - 20 * FRAME) * 4) == 0,
          "a match replaces a shot");
    play2m(&S, BUF, total, SFX_SHOOT, FRAME, SFX_MATCH, 1);
    CHECK(peak(BUF + (size_t)7 * FRAME * 2, 3 * FRAME) > 0, "the match's echo replaces the shot on square 1");
    CHECK(peak(BUF + (size_t)FRAME * 2, 3 * FRAME) > 0, "the match sounds");
    // Equal priority replaces (cursor then menu both prio 1 on wave).
    play2(&S, BUF, total, SFX_CURSOR, 0, SFX_MENU);
    play2(&S2, BUF2, total, SFX_MENU, 0, -1);
    CHECK(memcmp(BUF, BUF2, (size_t)total * 4) == 0, "equal priority replaces");
}

static void test_synth_pitch(void) {
    synth_init(&S, SYNTH_RATE);
    synth_sfx(&S, SFX_CURSOR);
    int n = 3 * FRAME - 10;   // the first note is 3 frames long
    synth_render(&S, BUF, n);
    int cnt = 0;
    double first = 0, last = 0;
    for (int i = 1; i < n; i++) {
        double a = BUF[(i - 1) * 2], b = BUF[i * 2];
        if (a <= 0 && b > 0) {
            double t = (i - 1) + (0 - a) / (b - a);
            if (!cnt) first = t;
            last = t;
            cnt++;
        }
    }
    CHECK(cnt >= 5, "enough zero crossings");
    double hz = cnt > 1 ? (cnt - 1) * SYNTH_RATE / (last - first) : 0;
    CHECK(hz > 880 * 0.98 && hz < 880 * 1.02, "cursor is A5 = 880 Hz +-2%");
}

static void test_synth_sfx_off(void) {
    synth_init(&S, SYNTH_RATE);
    synth_sfx_enable(&S, false);
    synth_sfx(&S, SFX_MATCH);
    synth_render(&S, BUF, 10 * FRAME);
    CHECK(peak(BUF, 10 * FRAME) == 0, "disabled: silence");
    synth_sfx_enable(&S, true);
    synth_sfx(&S, SFX_MATCH);
    synth_render(&S, BUF, 10 * FRAME);
    CHECK(peak(BUF, 10 * FRAME) > 0, "enabled again: sound");
    // Disabling mid-sound cuts it at once.
    synth_sfx_enable(&S, false);
    synth_render(&S, BUF, FRAME);
    CHECK(peak(BUF + 200, FRAME - 100) == 0, "disabling cuts a playing effect (after the 1.5 ms declick)");
    // Out-of-range ids are ignored.
    synth_sfx_enable(&S, true);
    synth_sfx(&S, -1);
    synth_sfx(&S, SFX_COUNT);
    synth_render(&S, BUF, FRAME);
    CHECK(peak(BUF, FRAME) == 0, "bad ids are ignored");
}

static void test_synth_deterministic(void) {
    int total = 40 * FRAME;
    play2(&S, BUF, total, SFX_BOSS_DIE, 3 * FRAME, SFX_HIT);
    play2(&S2, BUF2, total, SFX_BOSS_DIE, 3 * FRAME, SFX_HIT);
    CHECK(memcmp(BUF, BUF2, (size_t)total * 4) == 0, "two renders from init are identical");
    // Chunking does not change the output.
    synth_init(&S2, SYNTH_RATE);
    synth_sfx(&S2, SFX_BOSS_DIE);
    int pos = 0, chunk = 1;
    while (pos < 3 * FRAME) { int c = chunk < 3 * FRAME - pos ? chunk : 3 * FRAME - pos; synth_render(&S2, BUF2 + (size_t)pos * 2, c); pos += c; chunk = chunk * 3 + 1; }
    synth_sfx(&S2, SFX_HIT);
    while (pos < total) { int c = total - pos < 77 ? total - pos : 77; synth_render(&S2, BUF2 + (size_t)pos * 2, c); pos += c; }
    CHECK(memcmp(BUF, BUF2, (size_t)total * 4) == 0, "render chunk size does not matter");
}

static void test_synth_levels(void) {
    // Never clips, and the stereo pair carries the same loudness as mono would (both sides sound).
    for (int id = 0; id < SFX_COUNT; id++) {
        synth_init(&S, SYNTH_RATE);
        synth_sfx(&S, id);
        synth_render(&S, BUF, 20 * FRAME);
        CHECK(peak(BUF, 20 * FRAME) < 32000, "no clipping");
    }
    synth_init(&S, SYNTH_RATE);
    synth_sfx(&S, SFX_MATCH);
    synth_render(&S, BUF, 10 * FRAME);
    int l = 0, r = 0;
    for (int i = 0; i < 10 * FRAME; i++) { l |= BUF[i * 2] != 0; r |= BUF[i * 2 + 1] != 0; }
    CHECK(l && r, "both speakers sound");
}

#define GAIN 6225.7   // 0.19 * 32767: one full-scale channel with pan gain 1

// Left-channel frequency by rising zero crossings in samples [from, to).
static double hz_in(const int16_t *b, int from, int to) {
    int cnt = 0;
    double first = 0, last = 0;
    for (int i = from + 1; i < to; i++) {
        double a = b[(i - 1) * 2], c = b[i * 2];
        if (a < 0 && c >= 0) {
            double t = (i - 1) + (0 - a) / (c - a);
            if (!cnt) first = t;
            last = t;
            cnt++;
        }
    }
    return cnt > 2 ? (cnt - 1) * (double)SYNTH_RATE / (last - first) : 0;
}

static int last_nonzero(const int16_t *b, int n) {
    int l = -1;
    for (int i = 0; i < n; i++) if (b[i * 2] || b[i * 2 + 1]) l = i;
    return l;
}

static void render_mask(int id, int n, unsigned mask) {
    synth_init(&S, SYNTH_RATE);
    synth_sfx(&S, id);
    synth_render_mask(&S, BUF, n, mask);
}

static int within(double v, double want, double tol) { return v > want * (1 - tol) && v < want * (1 + tol); }

static void test_synth_envelope(void) {
    // Square: SFX_BONUS, ch1, second note vol 10 fade 3 from frame 4: silent after 4/60 s + 10 * 3/64 s.
    render_mask(SFX_BONUS, SYNTH_RATE, 1);
    int l = last_nonzero(BUF, SYNTH_RATE);
    double want = (4.0 / 60 + 10 * 3.0 / 64) * SYNTH_RATE;
    CHECK(l > want - 320 && l < want + 320, "square envelope decays one level per fade/64 s");
    // Noise: SFX_DIE, ch4, vol 6 fade 2: silent after 6 * 2/64 s.
    render_mask(SFX_DIE, SYNTH_RATE, 8);
    l = last_nonzero(BUF, SYNTH_RATE);
    want = 6 * 2.0 / 64 * SYNTH_RATE;
    CHECK(l > want - 160 && l < want + 160, "noise envelope decays one level per fade/64 s");
}

static void test_synth_echo(void) {
    int ids[2] = {SFX_MATCH, SFX_NIGHT};
    for (int k = 0; k < 2; k++) {
        const Effect *e = &EFFECTS[ids[k]];
        render_mask(ids[k], 12 * FRAME, 1);   // square 1 only: the echo
        int i0 = 0;
        while (i0 < 12 * FRAME && !BUF[i0 * 2]) i0++;
        int want = (e->echo * SYNTH_RATE + 59) / 60;   // the tick after `echo` frames
        CHECK(i0 >= want && i0 < want + 60, "echo starts `echo` frames after the effect");
        int vol = e->a.notes->vol / 3;
        int pk = peak(BUF + (size_t)(i0 + 100) * 2, 1500);
        double exp = vol / 15.0 * GAIN * 1.2;   // square 1 pan: left gain 1.2
        CHECK(pk > exp * 0.93 && pk < exp * 1.07, "echo plays at a third of the volume");
    }
}

static void test_synth_slide(void) {
    // SFX_PICK: wave C6, +12 Hz per frame. Frame 3 runs at 1047 + 36 Hz (the register quantises both).
    render_mask(SFX_PICK, 4 * FRAME, 4);
    double h0 = hz_in(BUF, 60, 520), h3 = hz_in(BUF, 1610, 2125);
    CHECK(within(h0, 65536.0 / (65536 / 1047), 0.02), "pick starts at C6");
    CHECK(within(h3, 65536.0 / (65536 / 1083), 0.02) && h3 > h0 * 1.02, "pick slides up 12 Hz per frame");
    // SFX_NOPE: square 2, E4 sliding -3 Hz per frame: frame 4 runs at 318 Hz.
    render_mask(SFX_NOPE, 5 * FRAME, 2);
    h0 = hz_in(BUF, 60, 520);
    double h4 = hz_in(BUF, 2150, 2650);
    CHECK(within(h0, 330, 0.02), "nope starts at E4");
    CHECK(within(h4, 318, 0.02) && h4 < h0 * 0.98, "nope slides down 3 Hz per frame");
}

static void test_synth_note_timing(void) {
    // SFX_MATCH square 2 (n_match2): G4, C5 and E5 for 4, 4 and 8 frames.
    render_mask(SFX_MATCH, 12 * FRAME, 2);
    CHECK(within(hz_in(BUF, 100, 2100), 392, 0.02), "match note 1 is G4");
    CHECK(within(hz_in(BUF, 2250, 4200), 524, 0.02), "match note 2 (C5) starts at frame 4");
    CHECK(within(hz_in(BUF, 2200, 2650), 524, 0.03), "match note 2 is C5 right after frame 4");
    CHECK(within(hz_in(BUF, 4400, 8000), 659, 0.02), "match note 3 (E5) starts at frame 8");
}

static void test_synth_vibrato(void) {
    // SFX_NIGHT wave: last note G3 for 36 frames from frame 30; the vibrato wobbles the pitch by hz/90 (2 Hz) after 8 ticks.
    render_mask(SFX_NIGHT, 56 * FRAME, 4);
    double base = hz_in(BUF, 32 * FRAME + 20, 37 * FRAME);        // ages 2-7: steady
    double lo = hz_in(BUF, 43 * FRAME, 46 * FRAME - 5);           // ages 13-15: -1 step
    double hi = hz_in(BUF, 51 * FRAME, 54 * FRAME - 5);           // ages 21-23: +1 step
    CHECK(within(base, 196.2, 0.01), "night's long note is G3 before the vibrato");
    CHECK(lo < base * 0.995 && hi > base * 1.005, "long wave notes get vibrato (down and up)");
    CHECK(hi > lo * 1.015 && hi < lo * 1.035, "vibrato depth is hz/90 each way");
    // A long note with a slide (or a short one) has none: SFX_PICK is steady apart from its slide; SFX_MENU is too short.
}

static int crossings(const int16_t *b, int from, int to) {
    int n = 0, prev = 0;
    for (int i = from; i < to; i++) {
        int v = b[i * 2];
        if (!v) continue;
        if (prev && ((v < 0) != (prev < 0))) n++;
        prev = v;
    }
    return n;
}

static void test_synth_noise(void) {
    // Deeper shift = slower LFSR clock = fewer crossings per second. The LFSR starts from all ones, so the first 15 clocks
    // are one long low run: the slow voices are measured after that.
    int fast[3] = {SFX_ARROW, SFX_DIE, SFX_SHOOT_BIG};   // 0x11 (131 kHz), 0x34 (8192 Hz), 0x43 (5461 Hz)
    double rate[5];
    for (int k = 0; k < 3; k++) {
        render_mask(fast[k], 4 * FRAME, 8);
        rate[k] = crossings(BUF, 0, 4 * FRAME) / (4.0 * FRAME / SYNTH_RATE);
    }
    render_mask(SFX_HIT, 24 * FRAME, 8);   // 0x76 (341 Hz)
    rate[3] = crossings(BUF, 4 * FRAME, 24 * FRAME) / (20.0 * FRAME / SYNTH_RATE);
    render_mask(SFX_BOSS_DIE, 44 * FRAME, 8);   // 0x86 (171 Hz)
    rate[4] = crossings(BUF, 4 * FRAME, 44 * FRAME) / (40.0 * FRAME / SYNTH_RATE);
    CHECK(rate[0] > rate[1] && rate[1] > rate[2] && rate[2] > rate[3] && rate[3] > rate[4] && rate[4] > 0, "noise crossings fall with the shift");
    CHECK(rate[3] > rate[4] * 1.4 && rate[3] < rate[4] * 2.8, "one shift step halves the noise clock");
    // The exact LFSR: 15 bits, seed 0x7FFF, feedback bit0 ^ bit1, output high while bit 0 = 0. Boss death is 0x86 (170.67 Hz).
    render_mask(SFX_BOSS_DIE, 20 * FRAME, 8);
    double clk = 524288.0 / 6 / 512;
    unsigned lfsr = 0x7FFF;
    int bad = 0;
    for (int k = 0; k < 40; k++) {
        int idx = (int)((k + 0.5) * SYNTH_RATE / clk);
        int want = (lfsr & 1) ? -1 : 1;
        if (idx >= 20 * FRAME || (BUF[idx * 2] < 0) != (want < 0) || !BUF[idx * 2]) bad++;
        unsigned x = (lfsr ^ (lfsr >> 1)) & 1;
        lfsr = (lfsr >> 1) | (x << 14);
    }
    CHECK(bad == 0, "noise follows the 15-bit LFSR sequence from the 0x7FFF seed");
    // Noise 0x34 (clock 524288/4/2^4 = 8192 Hz, four samples per clock): crossings equal the LFSR's output flips.
    render_mask(SFX_DIE, 4 * FRAME, 8);
    int n = crossings(BUF, 0, 4 * FRAME), clocks = (int)(4.0 * FRAME * 8192 / SYNTH_RATE), flips = 0;
    lfsr = 0x7FFF;
    for (int k = 0; k < clocks; k++) {
        unsigned x = (lfsr ^ (lfsr >> 1)) & 1, nl = (lfsr >> 1) | (x << 14);
        if ((nl ^ lfsr) & 1) flips++;
        lfsr = nl;
    }
    CHECK(n >= flips - 4 && n <= flips + 4, "noise 0x34 clocks at 524288/4/2^4 Hz");
}

static void test_synth_wave_levels(void) {
    // Level -> volume: 13+ 100%, 10-12 75%, 6-9 50%, 2-5 25%. First-frame peak of the first wave note.
    struct { int id; double scale; } t[] = {
        {SFX_BUILD, 1.0},    // vol 13
        {SFX_UPGRADE, 1.0},  // vol 14
        {SFX_MATCH, 0.75},   // vol 12
        {SFX_SELECT, 0.75},  // vol 11
        {SFX_SWAP, 0.5},     // vol 9
        {SFX_CURSOR, 0.5},   // vol 6 (fades a level per frame)
        {SFX_TALK, 0.25},    // vol 5
    };
    for (unsigned k = 0; k < sizeof t / sizeof t[0]; k++) {
        render_mask(t[k].id, FRAME, 4);
        int pk = peak(BUF + 60 * 2, FRAME - 80);
        char m[64];
        snprintf(m, sizeof m, "wave volume level map (sfx %d)", t[k].id);
        CHECK(pk > t[k].scale * GAIN * 0.96 && pk < t[k].scale * GAIN * 1.04, m);
    }
}

// Largest adjacent-sample change of the wave channel's contribution that a smooth signal can make, for an effect.
static double wave_bound(int id) {
    const Effect *e = &EFFECTS[id];
    int maxd = 0;
    for (int i = 0; i < 32; i++) {
        int a = (SFX_WAVE[i >> 1] >> ((i & 1) ? 0 : 4)) & 15, j = (i + 1) & 31;
        int b = (SFX_WAVE[j >> 1] >> ((j & 1) ? 0 : 4)) & 15;
        if (abs(a - b) > maxd) maxd = abs(a - b);
    }
    double fmax = 0;
    const Part *ps[2] = {&e->a, &e->b};
    for (int k = 0; k < 2; k++) {
        if (ps[k]->ch != 3 || !ps[k]->notes) continue;
        for (const Note *q = ps[k]->notes; q->frames; q++) {
            double f = q->pitch + (q->slide > 0 ? q->slide * q->frames : 0);
            if (f > fmax) fmax = f;
        }
    }
    // table slope per audio sample (with 4% for register quantisation and vibrato) + the declick ramp (1/48 of full scale)
    return ((maxd / 7.5) * 32 * fmax * 1.04 / SYNTH_RATE + 1000.0 / (1.5 * SYNTH_RATE)) * GAIN + 4;
}

static int max_jump(const int16_t *b, int n) {
    int m = 0;
    for (int i = 1; i < n; i++) { int d = abs(b[i * 2] - b[(i - 1) * 2]); if (d > m) m = d; }
    return m;
}

static void test_synth_declick(void) {
    static const int cuts[] = {611, 1500, 2301, 3333, 4777, 7000, 9100};
    for (int id = 0; id < SFX_COUNT; id++) {
        if (EFFECTS[id].a.ch != 3 && EFFECTS[id].b.ch != 3) continue;
        double bound = wave_bound(id);
        char m[96];
        render_mask(id, 100 * FRAME, 4);
        snprintf(m, sizeof m, "sfx %d: no click in the wave voice (%d > %.0f)", id, max_jump(BUF, 100 * FRAME), bound);
        CHECK(max_jump(BUF, 100 * FRAME) <= bound, m);
        for (unsigned c = 0; c < sizeof cuts / sizeof cuts[0]; c++) {
            synth_init(&S, SYNTH_RATE);
            synth_sfx(&S, id);
            synth_render_mask(&S, BUF, cuts[c], 4);
            synth_sfx_enable(&S, false);
            synth_render_mask(&S, BUF + (size_t)cuts[c] * 2, 3 * FRAME, 4);
            snprintf(m, sizeof m, "sfx %d: no click when cut at sample %d (%d > %.0f)", id, cuts[c], max_jump(BUF, cuts[c] + 3 * FRAME), bound);
            CHECK(max_jump(BUF, cuts[c] + 3 * FRAME) <= bound, m);
        }
    }
    // Priority replacement and retriggers.
    for (int a = 0; a < SFX_COUNT; a++)
        for (int b = 0; b < SFX_COUNT; b++) {
            double bound = wave_bound(a), bb = wave_bound(b);
            if (bb > bound) bound = bb;
            if (bound < 100) continue;
            int mid = 7 * FRAME + 123, total = 30 * FRAME;
            play2m(&S, BUF, total, a, mid, b, 4);
            char m[96];
            snprintf(m, sizeof m, "sfx %d then %d: no click at the retrigger", a, b);
            CHECK(max_jump(BUF, total) <= bound, m);
        }
}


// ---------------------------------------------------------------------------------------------------------------
// Music (the port of source/music.c). Measured from rendered output; nothing here reads the synth's internals except
// where a test says so.

#define MAXF 6200   // frames of 1/60 s measured per run

// Sample index where frame k's tick fires (the note clock is 60 Hz from the sample count).
static int fb(int k) { return (int)((long)k * SYNTH_RATE / 60 + (((long)k * SYNTH_RATE) % 60 ? 1 : 0)); }

typedef struct { Synth *s; int k, last, maxjump; double rms[MAXF]; int pk[MAXF], pk2[MAXF]; } Meas;
static Meas M;

static void meas_init(unsigned song) {
    synth_init(&S, SYNTH_RATE);
    memset(&M.rms, 0, sizeof M.rms); memset(&M.pk, 0, sizeof M.pk); memset(&M.pk2, 0, sizeof M.pk2);
    M.s = &S; M.k = 0; M.last = 0; M.maxjump = 0;
    if (song) synth_music(&S, (int)song);
}

// Render n more 1/60 s frames (k, k+1, ...) of the mask's voices, recording per-frame rms and peaks (left channel);
// pk2 skips the frame's first 60 samples (the 1.5 ms declick ramp after a tick).
static void meas(int n, unsigned mask) {
    for (int i = 0; i < n && M.k < MAXF; i++, M.k++) {
        int len = fb(M.k + 1) - fb(M.k), cnt = 0;
        synth_render_mask(M.s, BUF, len, mask);
        double e = 0;
        int pk = 0, pk2 = 0;
        for (int j = 0; j < len; j++) {
            int v = BUF[j * 2];
            e += (double)v * v;
            int a = abs(v);
            if (a > pk) pk = a;
            if (j >= 60 && a > pk2) pk2 = a;
            int d = abs(v - M.last);
            if (d > M.maxjump && (M.k || j)) M.maxjump = d;
            M.last = v;
            cnt++;
        }
        M.rms[M.k] = sqrt(e / cnt);
        M.pk[M.k] = pk;
        M.pk2[M.k] = pk2;
    }
}

#define MUS_UNIT (2.0 / 512.0 * GAIN / 52.5)   // output per (wave sample * amp): see synth.c's mix derivation

// Rising-edge times (in samples) of the left channel in [from, to).
static int edges(const int16_t *b, int from, int to, double *t, int max) {
    int cnt = 0;
    for (int i = from + 1; i < to && cnt < max; i++) {
        double a = b[(i - 1) * 2], c = b[i * 2];
        if (a < 0 && c >= 0) t[cnt++] = (i - 1) + (0 - a) / (c - a);
    }
    return cnt;
}

static double hz_rate(const int16_t *b, int from, int to, double rate) {
    static double t[40000];
    int n = edges(b, from, to, t, 40000);
    return n > 2 ? (n - 1) * rate / (t[n - 1] - t[0]) : 0;
}

// First time at or after `from` where the cycle length leaves +-10% of `ref` samples (a new note's pitch).
static double pitch_change(const int16_t *b, int from, int to, double ref) {
    static double t[40000];
    int n = edges(b, from, to, t, 40000);
    for (int i = 1; i < n; i++) { double d = t[i] - t[i - 1]; if (d < ref * 0.97 || d > ref * 1.03) return t[i]; }
    return -1;
}

static void test_synth_music_pitch_tempo(void) {
    // Day's lead (voice 1): C5 (MIDI 72, 523.25 Hz) for 4 steps of 22 frames, then E5 (MIDI 76, 659.26 Hz).
    synth_init(&S, SYNTH_RATE);
    synth_music(&S, MUS_DAY);
    synth_render_mask(&S, BUF, 80000, SYNTH_MASK_LEAD);
    CHECK(within(hz_rate(BUF, 20000, 40000, SYNTH_RATE), 523.25, 0.005), "day lead starts on C5 = 523.25 Hz");
    CHECK(within(hz_rate(BUF, 52000, 68000, SYNTH_RATE), 659.26, 0.005), "day lead's second note is E5 = 659.26 Hz");
    double at = pitch_change(BUF, 30000, 80000, SYNTH_RATE / 523.25);
    // The first 60 Hz tick comes after the first frame's samples, so a note boundary at tick T sounds from frame T + 1.
    double want = (4.0 * 22 + 1) * SYNTH_RATE / 60;   // 4 steps x stepFrames 22 frames
    CHECK(at > want - 70 && at < want + 70, "day's first lead note lasts 4 steps x 22 frames (tempo from stepFrames)");
    double at2 = pitch_change(BUF, (int)at + 2000, 80000, SYNTH_RATE / 659.26);
    CHECK(at2 > 0 && within(at2 - at, 2.0 * 22 * SYNTH_RATE / 60, 0.006), "the second note lasts 2 steps x 22 frames (E5 -> G5)");
    // Night: stepFrames 18, lead E5 for 8 steps then F5 (MIDI 77, 698.46 Hz).
    synth_init(&S, SYNTH_RATE);
    synth_music(&S, MUS_NIGHT);
    synth_render_mask(&S, BUF, 100000, SYNTH_MASK_LEAD);
    CHECK(within(hz_rate(BUF, 20000, 70000, SYNTH_RATE), 659.26, 0.005), "night lead starts on E5");
    at = pitch_change(BUF, 30000, 100000, SYNTH_RATE / 659.26);
    want = (8.0 * 18 + 1) * SYNTH_RATE / 60;
    CHECK(at > want - 70 && at < want + 70, "night's first lead note lasts 8 steps x 18 frames");
    CHECK(within(hz_rate(BUF, 80000, 98000, SYNTH_RATE), 698.46, 0.005), "night lead's second note is F5");
    // Day's bass (a triangle) starts on C3 (MIDI 48, 130.81 Hz).
    synth_init(&S, SYNTH_RATE);
    synth_music(&S, MUS_DAY);
    synth_render_mask(&S, BUF, 40000, SYNTH_MASK_BASS);
    CHECK(within(hz_rate(BUF, 20000, 40000, SYNTH_RATE), 130.81, 0.01), "day bass starts on C3 = 130.81 Hz");
    // The same Hz at another output rate (pitch is recomputed for the rate).
    synth_init(&S, 48000);
    synth_music(&S, MUS_DAY);
    synth_render_mask(&S, BUF, 60000, SYNTH_MASK_LEAD);
    CHECK(within(hz_rate(BUF, 30000, 60000, 48000), 523.25, 0.005), "lead is 523.25 Hz at 48 kHz too");
    synth_init(&S, 48000);
    synth_music(&S, MUS_DAY);
    synth_render_mask(&S, BUF, 120000, SYNTH_MASK_LEAD);
    at = pitch_change(BUF, 45000, 120000, 48000 / 523.25);
    CHECK(at > (4.0 * 22 + 1) * 48000 / 60 - 100 && at < (4.0 * 22 + 1) * 48000 / 60 + 100, "tempo is the same at 48 kHz");
}

// Amplitude (output peak) of voice envelope `e` (0-255) for a track of volume `vol` at full fade, as the GBA computes it.
static double amp_peak(int e, int vol, double wavepk) { return wavepk * ((e * vol * 64) >> 14) * MUS_UNIT; }

static void test_synth_music_envelopes(void) {
    // Day: lead vol 150 (ENV_LEAD), arp vol 110 (ENV_PLUCK), bass vol 120 (ENV_BASS). Per-frame peaks after a note start.
    // Lead: note {81, 4} starts at frame 176 (22+22+... = 8 steps of 22). Attack +40 a frame to 255, then a slow decay to ~150.
    meas_init(MUS_DAY);
    meas(270, SYNTH_MASK_LEAD);
    // (Tick T's note sounds from frame T + 1: p[0] is the note's first frame.)
    const int *p = M.pk2 + 177;
    CHECK(p[1] > 0, "lead sounds");
    CHECK(within(p[1] / (double)p[0], 80.0 / 40, 0.12), "lead attack: +40 a frame (frame 1 vs 0)");
    CHECK(within(p[3] / (double)p[1], 160.0 / 80, 0.08), "lead attack ramps up linearly (frame 3 vs 1)");
    CHECK(within(p[5] / (double)p[1], 240.0 / 80, 0.08), "lead attack ramps up linearly (frame 5 vs 1)");
    CHECK(within(p[6] / (double)p[1], 255.0 / 80, 0.08), "lead attack reaches full level at frame 6");
    CHECK(within(p[6], amp_peak(255, 150, 127), 0.012), "lead's loudest level matches the derived mix balance");
    CHECK(within(p[40] / (double)p[6], 150.0 / 255, 0.06), "lead decays toward 150/255 after the attack");
    CHECK(within(p[75] / (double)p[40], 1.0, 0.05), "lead holds that sustain level");
    CHECK(within(p[85] / (double)p[75], 0.75, 0.06) && within(p[86] / (double)p[75], 0.5625, 0.06) && within(p[87] / (double)p[75], 0.4219, 0.07),
          "lead releases x 3/4 a frame in the note's last 3 frames");
    // Pluck (arp): instant ping at 255 then x 238/256 a frame. Note {64, 2} starts at frame 88.
    meas_init(MUS_DAY);
    meas(140, SYNTH_MASK_ARP);
    p = M.pk2 + 89;
    int e = 255, ej[44];
    for (int j = 0; j < 44; j++) { e = e * 238 >> 8; ej[j] = e; }   // the envelope level of frame j (x 238/256, integer)
    CHECK(within(p[0], amp_peak(ej[0], 110, 127), 0.04), "pluck pings at once (frame 0 is near full level)");
    CHECK(within(p[10], amp_peak(ej[10], 110, 127), 0.04), "pluck decays x 238/256 a frame (frame 10)");
    CHECK(within(p[25], amp_peak(ej[25], 110, 127), 0.06), "pluck decays x 238/256 a frame (frame 25)");
    CHECK(p[10] / (double)p[0] < 0.6 && p[10] / (double)p[0] > 0.45, "pluck falls to about half in 10 frames");
    CHECK(p[42] < p[40] && p[43] == 0, "pluck dies away in the note's last frames");
    // Bass: note {55, 4} at frame 88: +70 a frame to 210 (three frames), decays x 250/256 toward 120.
    meas_init(MUS_DAY);
    meas(180, SYNTH_MASK_BASS);
    p = M.pk2 + 89;
    CHECK(within(p[1] / (double)p[0], 2.0, 0.12), "bass attack: +70 a frame");
    CHECK(within(p[2] / (double)p[0], 3.0, 0.1), "bass attack reaches 210 in three frames");
    CHECK(within(p[2], amp_peak(210, 120, 127), 0.04), "bass peak matches the derived mix balance (triangle wave)");
    CHECK(within(p[50] / (double)p[2], 120.0 / 210, 0.08), "bass decays toward 120/210");
    int eb = 210, bj[60];
    for (int j = 3; j < 60; j++) { if (eb > 120) eb = eb * 250 >> 8; bj[j] = eb; }   // x 250/256 a frame while above 120
    CHECK(within(p[10], amp_peak(bj[10], 120, 127), 0.03) && within(p[20], amp_peak(bj[20], 120, 127), 0.03), "bass decays x 250/256 a frame");
    CHECK(p[3] < p[2] * 1.02, "bass stops rising after the attack");
}

// Render `n` samples to BUF in pieces and discard them.
static void skip(Synth *sy, int n, unsigned mask) {
    while (n > 0) { int c = n < MAXS ? n : MAXS; synth_render_mask(sy, BUF, c, mask); n -= c; }
}
// Render `n` (<= MAXS) samples and return the lead-style frequency of what came out.
static double render_hz(Synth *sy, int n, unsigned mask) {
    synth_render_mask(sy, BUF, n, mask);
    return hz_rate(BUF, 0, n, SYNTH_RATE);
}

// Frames in the loop of a song: the length of its lead track (all three tracks are the same length).
static int loop_frames(int song) {
    const Song *sg = &SONGS[song];
    int n[3];
    for (int v = 0; v < 3; v++) { n[v] = 0; for (const Step *q = sg->t[v].steps; q->len; q++) n[v] += q->len; n[v] *= sg->stepFrames; }
    CHECK(n[0] == n[1] && n[1] == n[2], "a song's three tracks loop together");
    return n[0];
}

static void test_synth_music_loops(void) {
    CHECK(loop_frames(MUS_DAY) == 128 * 22 && loop_frames(MUS_NIGHT) == 128 * 18 && loop_frames(MUS_KING) == 64 * 14, "loop lengths from the tables");
    for (int song = MUS_DAY; song < MUS_COUNT; song++) {
        int L = loop_frames(song);
        meas_init((unsigned)song);
        meas(2 * L + 100, SYNTH_MASK_MUSIC);
        int dead = 0;
        for (int k = 100; k < L + 100; k++) if (M.pk[k] == 0) dead++;
        char m[128];
        snprintf(m, sizeof m, "song %d is never silent through its loop", song);
        CHECK(dead == 0, m);
        // Each voice's second pass has the loudness profile of its first (after the fade-in): same notes at the same
        // frames. (Voices are compared one at a time: the oscillators free-run, so a mix's rms shifts with relative phase.)
        for (int v = 0; v < 3; v++) {
            meas_init((unsigned)song);
            meas(2 * L + 100, 0x10u << v);
            double diff = 0, tot = 0;
            int bad = 0;
            for (int k = 100; k < L + 100; k++) {
                double a = M.rms[k], b = M.rms[k + L];
                diff += fabs(a - b); tot += a;
                if (fabs(a - b) > 0.3 * (a > b ? a : b)) bad++;
            }
            snprintf(m, sizeof m, "song %d voice %d repeats at the loop point (profile error %.3f, %d frames off)", song, v, diff / tot, bad);
            CHECK(diff / tot < 0.05 && bad <= L / 100, m);
        }
    }
    // The loop restarts on the first note: night's lead ends on B4 (493.88 Hz) and starts again on E5 (659.26 Hz);
    // the king's ends on C#5 (554.37 Hz) and starts on D5 (587.33 Hz).
    static const struct { int song, stepF, loopSteps; double before, after; } lp[2] = {{MUS_NIGHT, 18, 128, 493.88, 659.26}, {MUS_KING, 14, 64, 554.37, 587.33}};
    for (int q = 0; q < 2; q++) {
        int L = lp[q].loopSteps * lp[q].stepF;
        synth_init(&S, SYNTH_RATE);
        synth_music(&S, lp[q].song);
        skip(&S, fb(L - 50), SYNTH_MASK_LEAD);
        double h_end = render_hz(&S, fb(L - 12) - fb(L - 50), SYNTH_MASK_LEAD);
        skip(&S, fb(L + 20) - fb(L - 12), SYNTH_MASK_LEAD);
        double h_start = render_hz(&S, fb(L + 80) - fb(L + 20), SYNTH_MASK_LEAD);
        CHECK(within(h_end, lp[q].before, 0.008), "the lead's last note before the loop point");
        CHECK(within(h_start, lp[q].after, 0.008), "after one loop the lead is back on its first note");
    }
    // Day's lead ends on its opening note, so look at the envelope: a fresh attack starts at the loop point.
    meas_init(MUS_DAY);
    meas(128 * 22 + 20, SYNTH_MASK_LEAD);
    {
        int L = 128 * 22;
        CHECK(M.pk2[L + 1] > 0 && M.pk2[L + 1] < 2000 && M.pk2[L - 1] < M.pk2[L - 10] * 0.8, "day: the lead's release then a new attack right at the loop point");
        CHECK(within(M.pk2[L + 2] / (double)M.pk2[L + 1], 2.0, 0.12) && M.pk2[L + 7] > 3.5 * M.pk2[L + 1], "day: the attack climbs +40 a frame");
    }
}

static double blk(int k0) { double a = 0; for (int k = k0; k < k0 + 8; k++) a += M.rms[k] / 8; return a; }

static void test_synth_music_switch(void) {
    // Day -> night, asked for at frame 362 (no note changes for the next 40 frames): the level falls (master -2 a frame:
    // 32 frames), the song changes at silence, then it rises (+1 a frame).
    meas_init(MUS_DAY);
    meas(362, SYNTH_MASK_MUSIC);
    synth_music(&S, MUS_NIGHT);
    meas(200, SYNTH_MASK_MUSIC);
    CHECK(M.maxjump <= 4096, "song switch: no adjacent-sample step above 1/8 of full scale");
    CHECK(blk(363) > M.rms[355] * 0.4, "the music is steady before the switch");
    CHECK(blk(371) < blk(363) * 0.85 && blk(379) < blk(363) * 0.6 && blk(387) < blk(363) * 0.3, "falls while fading out");
    int zeros = 0, firstzero = -1;
    for (int k = 362; k < 560; k++) if (M.pk[k] == 0) { zeros++; if (firstzero < 0) firstzero = k; }
    CHECK(firstzero >= 393 && firstzero <= 396, "silent once the fade-out (32 frames) is done");
    CHECK(zeros >= 1 && zeros <= 3, "silent only briefly at the switch");
    CHECK(blk(398) < blk(414) && blk(414) < blk(430) && blk(430) < blk(446), "then rises again (fade-in 64 frames)");
    // The new song is night: its lead plays E5 for 8 x 18 frames from the switch.
    synth_init(&S, SYNTH_RATE);
    synth_music(&S, MUS_DAY);
    skip(&S, fb(362), SYNTH_MASK_LEAD);
    synth_music(&S, MUS_NIGHT);
    skip(&S, fb(396) - fb(362), SYNTH_MASK_LEAD);
    CHECK(within(render_hz(&S, fb(480) - fb(396), SYNTH_MASK_LEAD), 659.26, 0.01), "after the switch the night song's lead plays");
    // Asking for the song already playing does not fade; a bad id is ignored.
    meas_init(MUS_DAY);
    meas(200, SYNTH_MASK_MUSIC);
    synth_music(&S, MUS_DAY);
    synth_music(&S, 99);
    synth_music(&S, -1);
    meas(100, SYNTH_MASK_MUSIC);
    int low = 0;
    for (int k = 200; k < 300; k++) if (M.rms[k] < 0.3 * M.rms[150]) low++;
    CHECK(low < 20, "same song / bad ids: no fade");
}

static void test_synth_music_off(void) {
    meas_init(MUS_DAY);
    meas(200, SYNTH_MASK_MUSIC);
    double steady = M.rms[199];
    CHECK(steady > 0, "music sounds");
    synth_music_enable(&S, false);
    meas(80, SYNTH_MASK_MUSIC);
    CHECK(M.pk[205] > 0 && M.rms[210] > steady * 0.3 && M.rms[210] < steady * 1.2, "off fades out: still sounding 10 frames later");
    CHECK(M.pk[220] > 0, "off fades out: still sounding 20 frames later (32-frame fade)");
    for (int k = 235; k < 280; k++) if (M.pk[k]) { CHECK(0, "off: silent after the fade length"); break; }
    CHECK(M.maxjump <= 4096, "off: no click");
    synth_music_enable(&S, true);
    meas(100, SYNTH_MASK_MUSIC);
    CHECK(M.pk[285] > 0 && M.rms[285] < M.rms[330], "on again: fades back in");
    CHECK(M.maxjump <= 4096, "on again: no click");
    // MUS_NONE fades out the same way.
    meas_init(MUS_DAY);
    meas(200, SYNTH_MASK_MUSIC);
    synth_music(&S, MUS_NONE);
    meas(80, SYNTH_MASK_MUSIC);
    CHECK(M.pk[220] > 0, "MUS_NONE fades out: still sounding 20 frames later");
    for (int k = 235; k < 280; k++) if (M.pk[k]) { CHECK(0, "MUS_NONE: silent after the fade length"); break; }
    CHECK(M.maxjump <= 4096, "MUS_NONE: no click");
    // A new synth plays no music until asked; disabled music stays silent when a song is asked for.
    meas_init(0);
    meas(30, SYNTH_MASK_ALL);
    CHECK(M.pk[29] == 0, "no song: silence");
    synth_music_enable(&S, false);
    synth_music(&S, MUS_NIGHT);
    meas(100, SYNTH_MASK_ALL);
    CHECK(M.pk[129] == 0, "disabled: the song stays silent");
    synth_music_enable(&S, true);
    meas(100, SYNTH_MASK_ALL);
    CHECK(M.pk[229] > 0, "enabled: the song fades in");
    // Music and sfx are independent switches.
    synth_init(&S, SYNTH_RATE);
    synth_music(&S, MUS_DAY);
    synth_sfx_enable(&S, false);
    synth_render(&S, BUF, 100 * FRAME);
    CHECK(peak(BUF, 100 * FRAME) > 0, "sfx off does not silence the music");
    synth_init(&S, SYNTH_RATE);
    synth_music(&S, MUS_DAY);
    synth_music_enable(&S, false);
    synth_sfx(&S, SFX_MATCH);
    synth_render(&S, BUF, 10 * FRAME);
    CHECK(peak(BUF, 10 * FRAME) > 0, "music off does not silence the sfx");
}

static void test_synth_music_mix(void) {
    // Music is centred; effects and music add below the limiter's knee; the mask picks voices.
    synth_init(&S, SYNTH_RATE);
    synth_music(&S, MUS_DAY);
    synth_render_mask(&S, BUF, 200 * FRAME, SYNTH_MASK_MUSIC);
    int same = 1;
    for (int i = 0; i < 200 * FRAME; i++) if (BUF[2 * i] != BUF[2 * i + 1]) same = 0;
    CHECK(same, "music is centred (left = right)");
    // lead + a quiet effect == the lead alone + the effect alone (to rounding)
    int pre = 150 * FRAME + 7, n = 8 * FRAME;
    static int16_t both[2 * 8 * 540], sfxo[2 * 8 * 540], lead[2 * 8 * 540];
    unsigned masks[3] = {SYNTH_MASK_LEAD | SYNTH_MASK_SFX, SYNTH_MASK_SFX, SYNTH_MASK_LEAD};
    int16_t *dst[3] = {both, sfxo, lead};
    for (int k = 0; k < 3; k++) {
        synth_init(&S, SYNTH_RATE); synth_music(&S, MUS_DAY);
        skip(&S, pre, SYNTH_MASK_LEAD);
        synth_sfx(&S, SFX_CURSOR);
        synth_render_mask(&S, dst[k], n, masks[k]);
    }
    int worst = 0, nz = 0;
    for (int i = 0; i < 2 * n; i++) { int d = abs(both[i] - sfxo[i] - lead[i]); if (d > worst) worst = d; nz += lead[i] != 0; }
    { char mm[96]; snprintf(mm, sizeof mm, "music and effects add (worst error %d, %d nonzero)", worst, nz); CHECK(nz > n && worst <= 2, mm); }
    // Steady day music: the voices sum, so all three are louder than the lead alone, and music is quieter than a loud effect pair.
    meas_init(MUS_DAY);
    meas(300, SYNTH_MASK_LEAD);
    double rl = 0;
    for (int k = 200; k < 300; k++) rl += M.rms[k] / 100;
    meas_init(MUS_DAY);
    meas(300, SYNTH_MASK_MUSIC);
    double rm = 0;
    for (int k = 200; k < 300; k++) rm += M.rms[k] / 100;
    CHECK(rm > rl * 1.05, "the three voices mix");
    render_mask(SFX_BUILD, 40 * FRAME, SYNTH_MASK_SFX);   // wave 13 + square: a loud effect
    double es = 0;
    for (int i = 0; i < 10 * FRAME; i++) es += (double)BUF[2 * i] * BUF[2 * i];
    es = sqrt(es / (10 * FRAME));
    CHECK(rm < es * 1.0, "the music sits under the effects (rms below an effect's)");
}

static void test_synth_limiter(void) {
    int bad = 0;
    float prev = 0;
    for (int x = 0; x <= 400000; x += 7) {
        float y = synth_soft_limit((float)x);
        if (x <= 20000 && y != (float)x) bad++;             // transparent below the knee
        if (y < prev || y - prev > 7.0f * 1.001f) bad++;    // monotonic, and never steeper than 1:1 (smooth)
        if (y >= 32767.0f || synth_soft_limit((float)-x) != -y) bad++;   // below full scale, odd
        prev = y;
    }
    CHECK(bad == 0, "limiter: identity under 20000, monotonic, smooth, odd, always below full scale");
    CHECK(synth_soft_limit(1e9f) < 32500.1f && within(synth_soft_limit(40000.0f), 27692.0, 0.001), "limiter: bends toward 32500");
}

static void test_synth_no_clip(void) {
    // Review focus 2: the king's tune with the loudest effects on one frame; and day's tune with a match, a hit and a boss death
    // (the combination that clips hardest without the limiter). Soft limiter: nothing at full scale, no wrap.
    static const struct { int song, a, b, c; } sc[2] = {{MUS_KING, SFX_BOSS_DIE, SFX_GAMEOVER, SFX_HIT}, {MUS_DAY, SFX_MATCH, SFX_HIT, SFX_BOSS_DIE}};
    for (int q = 0; q < 2; q++) {
        meas_init((unsigned)sc[q].song);
        meas(120, SYNTH_MASK_ALL);
        synth_sfx(&S, sc[q].a);
        synth_sfx(&S, sc[q].b);
        synth_sfx(&S, sc[q].c);
        static int16_t out[2 * 120 * 540];
        int total = fb(240) - fb(120), clipped = 0, jump = 0, big = 0, pk = 0;
        synth_render_mask(&S, out, total, SYNTH_MASK_ALL);
        for (int i = 0; i < total; i++)
            for (int c = 0; c < 2; c++) {
                int v = out[2 * i + c];
                if (v >= 32767 || v <= -32767) clipped++;
                if (abs(v) > pk) pk = abs(v);
                if (i && abs(v - out[2 * (i - 1) + c]) > jump) jump = abs(v - out[2 * (i - 1) + c]);
                if (abs(v) > 20000) big++;
            }
        char m[128];
        snprintf(m, sizeof m, "scenario %d: clipped %d of %d samples", q, clipped, 2 * total);
        CHECK(clipped <= total / 500, m);
        snprintf(m, sizeof m, "scenario %d: no wrap, adjacent-sample jump %d < 16384", q, jump);
        CHECK(jump < 16384, m);
        snprintf(m, sizeof m, "scenario %d: loud enough to reach the limiter (%d samples above the knee, peak %d)", q, big, pk);
        CHECK(big > 100 && pk < 32767, m);
    }
    // Nothing playing: silence (the limiter adds nothing).
    synth_init(&S, SYNTH_RATE);
    synth_render(&S, BUF, 5 * FRAME);
    CHECK(peak(BUF, 5 * FRAME) == 0, "nothing playing: silence");
}

// Largest sample-to-sample change a song's three sine/triangle voices can make: slope of each at its highest note, plus the declick ramp.
static double music_bound(int song) {
    const Song *sg = &SONGS[song];
    double b = 0;
    for (int v = 0; v < 3; v++) {
        int maxn = 0;
        for (const Step *q = sg->t[v].steps; q->len; q++) if (q->note > maxn) maxn = q->note;
        double f = 440.0 * pow(2.0, (maxn - 69) / 12.0);
        double amp = amp_peak(255, sg->t[v].vol, 127);
        double slope = sg->t[v].wave == W_SINE ? 6.2832 * f / SYNTH_RATE : 4.0 * f / SYNTH_RATE;   // sine, or triangle (rises 2 per half cycle)
        b += amp * slope * 1.02 + amp_peak(255, sg->t[v].vol, 127) / 255.0 * (255.0 / 48);   // + the declick ramp: 255/48 of amp per sample
    }
    return b;
}

static void test_synth_music_declick(void) {
    // No song steps over what a smooth signal could do: note starts (pings), releases and the fades are all ramped.
    for (int song = MUS_DAY; song < MUS_COUNT; song++) {
        meas_init((unsigned)song);
        meas(1500, SYNTH_MASK_MUSIC);
        double bound = music_bound(song);
        char m[128];
        snprintf(m, sizeof m, "song %d: no click (largest step %d, bound %.0f)", song, M.maxjump, bound);
        CHECK(M.maxjump <= bound, m);
    }
}

static void test_synth_music_deterministic(void) {
    int total = 200 * FRAME;
    synth_init(&S, SYNTH_RATE); synth_music(&S, MUS_NIGHT);
    synth_render(&S, BUF, total);
    synth_init(&S2, SYNTH_RATE); synth_music(&S2, MUS_NIGHT);
    int pos = 0, chunk = 1;
    while (pos < total) { int c = chunk < total - pos ? chunk : total - pos; synth_render(&S2, BUF2 + (size_t)pos * 2, c); pos += c; chunk = chunk * 3 + 1; if (chunk > 5000) chunk = 3; }
    CHECK(memcmp(BUF, BUF2, (size_t)total * 4) == 0, "music: render chunk size does not matter");
}

int test_synth_run(void) {
    failures = 0;
    test_synth_each_sfx();
    test_synth_priority();
    test_synth_pitch();
    test_synth_sfx_off();
    test_synth_deterministic();
    test_synth_levels();
    test_synth_envelope();
    test_synth_echo();
    test_synth_slide();
    test_synth_note_timing();
    test_synth_vibrato();
    test_synth_noise();
    test_synth_wave_levels();
    test_synth_declick();
    test_synth_music_pitch_tempo();
    test_synth_music_envelopes();
    test_synth_music_loops();
    test_synth_music_switch();
    test_synth_music_off();
    test_synth_music_mix();
    test_synth_music_declick();
    test_synth_limiter();
    test_synth_no_clip();
    test_synth_music_deterministic();
    return failures;
}
