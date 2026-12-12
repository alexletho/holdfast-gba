// Host tests for the audio command queue and the pausable mixer around the synth (audioq.c).
#include "audioq.h"
#include <stdio.h>
#include <string.h>

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, msg); failures++; } } while (0)

static AudioQ Q;
static AudioMix M;
static int16_t BUF[512 * 2];

// Review Focus 5: 300 commands with nobody popping. The ring reports full and drops SFX (counted); the newest
// settings and music commands are never lost, however many were pushed.
static void test_audio_queue_overflow(void) {
    audioq_init(&Q);
    int accepted = 0, refused = 0;
    for (int i = 0; i < 300; i++) {
        AudioCmd c;
        switch (i % 4) {
        case 0: c = (AudioCmd){AQ_SFX, (uint8_t)(i & 15)}; break;
        case 1: c = (AudioCmd){AQ_MUSIC, (uint8_t)(i % 3 + 1)}; break;
        case 2: c = (AudioCmd){AQ_SFX_ON, (uint8_t)(i & 1)}; break;
        default: c = (AudioCmd){AQ_MUSIC_ON, (uint8_t)((i >> 1) & 1)}; break;
        }
        if (audioq_push(&Q, c)) accepted++; else refused++;
    }
    CHECK(refused > 0, "a full ring reports full");
    CHECK(audioq_dropped(&Q) == (uint32_t)refused, "every refused request is counted");
    // The last of each kind pushed: i=297 music (297%3+1 = 1), i=298 sfx_on (298&1 = 0), i=299 music_on ((299>>1)&1 = 1).
    AudioCmd out[64];
    int n = audioq_pop_all(&Q, out, 64);
    int lastMusic = -1, lastSfxOn = -1, lastMusicOn = -1, sfx = 0;
    for (int i = 0; i < n; i++) {
        if (out[i].kind == AQ_MUSIC) lastMusic = out[i].arg;
        else if (out[i].kind == AQ_SFX_ON) lastSfxOn = out[i].arg;
        else if (out[i].kind == AQ_MUSIC_ON) lastMusicOn = out[i].arg;
        else if (out[i].kind == AQ_SFX) sfx++;
    }
    CHECK(lastMusic == 297 % 3 + 1, "the newest music command survives");
    CHECK(lastSfxOn == (298 & 1), "the newest sfx on/off survives");
    CHECK(lastMusicOn == ((299 >> 1) & 1), "the newest music on/off survives");
    CHECK(sfx > 0 && sfx <= AQ_RING, "the ring kept some sfx, no more than it holds");
    CHECK(audioq_pop_all(&Q, out, 64) == 0, "nothing left after popping");
    // It works again after a flood.
    CHECK(audioq_push(&Q, (AudioCmd){AQ_SFX, 3}), "pushes again once drained");
    CHECK(audioq_pop_all(&Q, out, 64) == 1 && out[0].kind == AQ_SFX && out[0].arg == 3, "and pops it");
    // Sfx keep their order.
    for (int i = 0; i < 5; i++) audioq_push(&Q, (AudioCmd){AQ_SFX, (uint8_t)i});
    n = audioq_pop_all(&Q, out, 64);
    CHECK(n == 5, "five in, five out");
    for (int i = 0; i < n; i++) CHECK(out[i].arg == i, "sfx order kept");
    // A small output buffer takes what fits and leaves the rest for the next call.
    for (int i = 0; i < 6; i++) audioq_push(&Q, (AudioCmd){AQ_SFX, (uint8_t)i});
    CHECK(audioq_pop_all(&Q, out, 4) == 4, "max respected");
    CHECK(audioq_pop_all(&Q, out, 4) == 2, "the rest follows");
    (void)accepted;
}

static int peak(const int16_t *b, int n) { int p = 0; for (int i = 0; i < n; i++) { int v = b[i] < 0 ? -b[i] : b[i]; if (v > p) p = v; } return p; }

static void run(int chunks, int16_t *last) {
    for (int i = 0; i < chunks; i++) { audiomix_render(&M, BUF, 512); }
    if (last) { last[0] = BUF[1022]; last[1] = BUF[1023]; }
}

// Review Focus 1: pause stops the sound and freezes the music; resume carries on from the same place with no jump.
static void test_audio_pause_resume(void) {
    audiomix_init(&M, 32000);
    audiomix_apply(&M, (AudioCmd){AQ_MUSIC, MUS_DAY});
    run(40, NULL);   // the song has faded in and is playing
    CHECK(peak(BUF, 1024) > 0, "the day tune is audible");
    // Pause: the next chunk fades out, then silence.
    audiomix_apply(&M, (AudioCmd){AQ_PAUSE, 0});
    int16_t before[2];
    audiomix_render(&M, BUF, 512);
    CHECK(BUF[2 * 400] == 0 && BUF[2 * 400 + 1] == 0 && BUF[1022] == 0, "the fade has reached silence inside one chunk");
    for (int i = 1; i < 256 * 2; i++) {   // the fade is a ramp: no step beyond 1/8 of full scale
        int d = BUF[i] - BUF[i - 2];
        CHECK(d < 4096 && d > -4096, "no click when pausing");
        if (d >= 4096 || d <= -4096) break;
    }
    const Step *pos0 = M.syn.mus[0].pos, *pos1 = M.syn.mus[1].pos, *pos2 = M.syn.mus[2].pos;
    uint32_t ph = M.syn.mus[0].phase, tick = M.syn.tickAcc;
    for (int k = 0; k < 20; k++) {
        audiomix_render(&M, BUF, 512);
        CHECK(peak(BUF, 1024) == 0, "paused output is silent");
    }
    CHECK(M.syn.mus[0].pos == pos0 && M.syn.mus[1].pos == pos1 && M.syn.mus[2].pos == pos2, "the music position does not move while paused");
    CHECK(M.syn.mus[0].phase == ph && M.syn.tickAcc == tick, "the oscillator and the note clock stand still");
    // Sounds asked for while paused are not kept for later.
    audiomix_apply(&M, (AudioCmd){AQ_SFX, SFX_MENU});
    // Resume: continues from the same step, ramping up from zero.
    audiomix_apply(&M, (AudioCmd){AQ_RESUME, 0});
    audiomix_render(&M, BUF, 512);
    before[0] = BUF[0]; before[1] = BUF[1];
    CHECK(before[0] > -4096 && before[0] < 4096, "the first sample after resume is near zero (no jump)");
    for (int i = 2; i < 1024; i++) {
        int d = BUF[i] - BUF[i - 2];
        if (d >= 4096 || d <= -4096) { CHECK(0, "no jump over 1/8 full scale on resume"); break; }
    }
    CHECK(peak(BUF, 1024) > 0, "sound is back");
    // Pause then resume straight away (before the fade ends) still works.
    audiomix_apply(&M, (AudioCmd){AQ_PAUSE, 0});
    audiomix_apply(&M, (AudioCmd){AQ_RESUME, 0});
    run(3, NULL);
    CHECK(peak(BUF, 1024) > 0, "pause+resume in one go leaves it playing");
}

// While paused the clock does not run, so resuming is a continuation: the song is where it was, not later.
static void test_audio_pause_continues_song(void) {
    Synth ref;
    AudioMix a;
    audiomix_init(&a, 32000);
    synth_init(&ref, 32000);
    audiomix_apply(&a, (AudioCmd){AQ_MUSIC, MUS_NIGHT});
    synth_music(&ref, MUS_NIGHT);
    static int16_t x[512 * 2], y[512 * 2];
    for (int i = 0; i < 30; i++) { audiomix_render(&a, x, 512); synth_render(&ref, y, 512); }
    audiomix_apply(&a, (AudioCmd){AQ_PAUSE, 0});
    audiomix_render(&a, x, 512); synth_render(&ref, y, 512);   // the fade-out chunk advances both alike
    for (int i = 0; i < 100; i++) audiomix_render(&a, x, 512);   // paused for a long time
    audiomix_apply(&a, (AudioCmd){AQ_RESUME, 0});
    audiomix_render(&a, x, 512); synth_render(&ref, y, 512);
    int same = 1;
    for (int i = 512; i < 1024; i++) if (x[i] != y[i]) { same = 0; break; }   // past the 256-frame fade-in the two agree
    CHECK(same, "after the pause the song carries on exactly where the paused synth stood");
}

static void test_audio_settings_apply(void) {
    audiomix_init(&M, 32000);
    audiomix_apply(&M, (AudioCmd){AQ_MUSIC_ON, 0});
    audiomix_apply(&M, (AudioCmd){AQ_MUSIC, MUS_DAY});
    run(60, NULL);
    CHECK(peak(BUF, 1024) == 0, "music off: silent");
    audiomix_apply(&M, (AudioCmd){AQ_MUSIC_ON, 1});
    run(60, NULL);
    CHECK(peak(BUF, 1024) > 0, "music on again: audible");
    audiomix_apply(&M, (AudioCmd){AQ_MUSIC, MUS_NONE});
    run(60, NULL);
    CHECK(peak(BUF, 1024) == 0, "no song: silent");
    audiomix_apply(&M, (AudioCmd){AQ_SFX, SFX_MENU});
    audiomix_render(&M, BUF, 512);
    CHECK(peak(BUF, 1024) > 0, "a sound plays");
}

// The latency promise (fix 1): at most AUDIO_QUEUE_MAX buffers of AUDIO_BUF_FRAMES wait ahead of the speaker.
static void test_audio_latency(void) {
    CHECK(audio_worst_latency_ms(32000) <= 24.0f + 0.01f, "a request reaches the speaker within 24 ms");
    CHECK(audio_worst_latency_ms(32000) >= 8.0f, "and the figure is not zero");
    CHECK(AUDIO_BUF_FRAMES * AUDIO_NBUF > AUDIO_BUF_FRAMES * AUDIO_QUEUE_MAX, "there is a spare buffer beyond the queue limit");
    CHECK(AUDIO_BUF_FRAMES >= 256, "fade-out (256 frames) fits one buffer");
    // Refill rule: how many buffers to render when `queued` are waiting.
    CHECK(audio_to_render(0) == AUDIO_QUEUE_MAX && audio_to_render(AUDIO_QUEUE_MAX) == 0 && audio_to_render(AUDIO_QUEUE_MAX + 1) == 0
          && audio_to_render(1) == AUDIO_QUEUE_MAX - 1, "refill only up to the queue limit");
}

// Fix 2: core priorities. Core 2 and core 1 outrank the main thread; the main core's fallback runs below it.
static void test_audio_thread_prio(void) {
    CHECK(audio_thread_prio(2, 0x30) < 0x30, "core 2: above the main thread");
    CHECK(audio_thread_prio(1, 0x30) < 0x30, "core 1: above the main thread");
    CHECK(audio_thread_prio(0, 0x30) > 0x30, "main core: below the main thread");
    CHECK(audio_thread_prio(0, 0x3F) <= 0x3F, "never beyond the lowest priority");
    CHECK(audio_thread_prio(2, 0x18) >= 0x18, "never above the reserved range");
}

// Fix 3: the pause fade is a ramp over the audio the DSP was about to play.
static void test_audio_fade_out(void) {
    int16_t a[256 * 2], b[256 * 2];
    for (int i = 0; i < 512; i++) a[i] = 20000;
    audio_fade_out(b, a, 256);
    CHECK(b[0] >= 19000 && b[1] >= 19000, "starts at (nearly) full level, no jump from what was playing");
    CHECK(b[510] == 0 && b[511] == 0, "ends silent");
    int ok = 1;
    for (int i = 2; i < 512; i++) if (b[i] > b[i - 2]) ok = 0;
    CHECK(ok, "falls steadily");
    for (int i = 2; i < 512; i++) { int d = b[i] - b[i - 2]; if (d > 200 || d < -200) { ok = 0; break; } }
    CHECK(ok, "in small steps");
    audio_fade_out(a, a, 256);   // in place
    CHECK(a[0] == b[0] && a[300] == b[300], "works in place");
}

static void test_audio_pause_wait(void) {
    CHECK(AUDIO_PAUSE_FADE_MS == 8, "the fade is one 8 ms buffer");
    CHECK(AUDIO_PAUSE_WAIT_MS > AUDIO_PAUSE_FADE_MS + 2 * AUDIO_DSP_FRAME_MS, "the thread waits for fade + 2 DSP frames");
    CHECK(AUDIO_HOOK_WAIT_MS > AUDIO_PAUSE_WAIT_MS, "the hook outwaits the thread");
    CHECK(AUDIO_HOOK_WAIT_MS <= 30, "and stays a short bounded wait");
}

int test_audioq_run(void) {
    test_audio_pause_wait();
    test_audio_latency();
    test_audio_thread_prio();
    test_audio_fade_out();
    test_audio_queue_overflow();
    test_audio_pause_resume();
    test_audio_pause_continues_song();
    test_audio_settings_apply();
    return failures;
}
