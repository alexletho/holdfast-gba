// 3DS audio: NDSP output fed by a render thread.
//
// One NDSP channel, 32 kHz stereo PCM16, four wave buffers of 256 frames (8 ms each), at most three queued (24 ms worst-case latency). The audio thread
// runs on core 2, else core 1, else the main core (see CORE1_LIMIT). It wakes when NDSP finishes a buffer or a request
// arrives, drains the command queue, renders into the free buffers up to the queue limit and hands them over. The main thread only pushes into the queue: no lock is ever held across rendering.
//
// Pause (APT suspend, sleep, HOME menu): the mixer fades out within one buffer and then renders nothing, so the music
// stands still; the thread idles. Resume clears every queued buffer (none of the old audio is replayed) and refills
// with a fade-in from the same song position.
//
// Without NDSP (ndspInit fails when there is no DSP firmware dump) audio_available() is false and everything else is a
// no-op. In the script build the thread then still runs on a timer, so the mixer output can be dumped.
#include "audio.h"
#include "audioq.h"
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BUF_FRAMES AUDIO_BUF_FRAMES
#define NBUF AUDIO_NBUF
// Where the thread runs, tried in this order: core 2 (New 3DS: free for applications), core 1 (the system core; an
// application gets only the share APT_SetAppCpuTimeLimit grants, 30 percent here: the synth needs about 25), then
// the main core, where it runs below the main thread's priority. The one it got is in audio_stats().core.
#define CORE1_LIMIT 30

static AudioQ queue;
static AudioMix mix;
static bool available;      // NDSP is up
static volatile bool stopThread;
static Thread thread;
static int threadCore = -1;
static volatile int pauseAck;   // set by the thread once a pause's fade-out has played (the hook waits for it, briefly)
static LightEvent wake;     // signalled by NDSP's frame callback and by commands
static ndspWaveBuf wbuf[NBUF];
static int16_t *pcm;        // linear memory, NBUF * BUF_FRAMES stereo frames
static aptHookCookie hookCookie;
static bool hooked;
static int lastMusic = -1, lastSound = -1, lastMusicOn = -1;   // main thread only: what was last sent

#ifdef STRESS
static uint32_t winMax, winSum, winCount;   // the same render times, since the last audio_window_take (stress build only)
#endif
static uint32_t statMax, statSum, statCount, statUnderruns;   // render time in microseconds; written by the thread

#ifdef SCRIPT
#define DUMP_SECONDS 10
#define DUMP_PATH "sdmc:/3ds/Holdfast/audio_dump.wav"
#define STATS_PATH "sdmc:/3ds/Holdfast/audio_stats.txt"
static int16_t *dump;       // the first DUMP_SECONDS of mixer output, interleaved stereo
static uint32_t dumpFrames;

static void dump_add(const int16_t *buf, int frames) {
    if (!dump) return;
    uint32_t room = SYNTH_RATE * DUMP_SECONDS - dumpFrames;
    uint32_t n = (uint32_t)frames < room ? (uint32_t)frames : room;
    memcpy(dump + dumpFrames * 2, buf, n * 4);
    dumpFrames += n;
}

static void put32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i)); }
static void put16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }

static void dump_write(void) {
    if (!dump || !dumpFrames) return;
    FILE *f = fopen(DUMP_PATH, "wb");
    if (!f) return;
    uint8_t h[44];
    uint32_t bytes = dumpFrames * 4;
    memcpy(h, "RIFF", 4); put32(h + 4, 36 + bytes); memcpy(h + 8, "WAVEfmt ", 8);
    put32(h + 16, 16); put16(h + 20, 1); put16(h + 22, 2); put32(h + 24, SYNTH_RATE); put32(h + 28, SYNTH_RATE * 4);
    put16(h + 32, 4); put16(h + 34, 16); memcpy(h + 36, "data", 4); put32(h + 40, bytes);
    fwrite(h, 1, sizeof h, f);
    fwrite(dump, 1, bytes, f);
    fclose(f);
}
#else
static inline void dump_add(const int16_t *buf, int frames) { (void)buf; (void)frames; }
#endif

static uint32_t now_us(void) { return (uint32_t)(svcGetSystemTick() / (SYSCLOCK_ARM11 / 1000000u)); }

static void apply_commands(void) {
    AudioCmd cmds[AQ_RING + AQ_SLOTS];
    int n = audioq_pop_all(&queue, cmds, AQ_RING + AQ_SLOTS);
    for (int i = 0; i < n; i++) audiomix_apply(&mix, cmds[i]);
}

// Drains the queue into the mixer, then renders one buffer; records how long that took.
static void render_buffer(int16_t *out) {
    uint32_t t0 = now_us();
    apply_commands();
    bool live = audiomix_render(&mix, out, BUF_FRAMES);
    uint32_t dt = now_us() - t0;
    if (live) {
        if (dt > __atomic_load_n(&statMax, __ATOMIC_RELAXED)) __atomic_store_n(&statMax, dt, __ATOMIC_RELAXED);
        __atomic_fetch_add(&statSum, dt, __ATOMIC_RELAXED);
        __atomic_fetch_add(&statCount, 1, __ATOMIC_RELAXED);
#ifdef STRESS
        if (dt > __atomic_load_n(&winMax, __ATOMIC_RELAXED)) __atomic_store_n(&winMax, dt, __ATOMIC_RELAXED);
        __atomic_fetch_add(&winSum, dt, __ATOMIC_RELAXED);
        __atomic_fetch_add(&winCount, 1, __ATOMIC_RELAXED);
#endif
    }
    dump_add(out, BUF_FRAMES);
}

static void ndsp_frame_done(void *data) {
    (void)data;
    LightEvent_Signal(&wake);
}

static int queued_count(void) {
    int q = 0;
    for (int i = 0; i < NBUF; i++) if (wbuf[i].status != NDSP_WBUF_DONE) q++;
    return q;
}

// Pause: the DSP is about to be stopped by libctru's own hook, so what is queued ahead would never play and the cut would
// click. Instead take the audio the DSP is about to play (we rendered it), clear the queue, and queue just that, faded
// out over 8 ms. The mixer is then frozen at its current position with its gain at zero, ready to fade in.
static void pause_now(int next) {
    if (available) {
        int16_t tmp[BUF_FRAMES * 2];
        memset(tmp, 0, sizeof tmp);
        int first = next;   // the oldest queued buffer: the first not-done one counting on from `next`
        for (int k = 0; k < NBUF; k++) { int i = (next + k) % NBUF; if (wbuf[i].status != NDSP_WBUF_DONE) { first = i; break; } }
        int pos = (int)ndspChnGetSamplePos(0);
        if (pos < 0 || pos >= BUF_FRAMES) pos = 0;
        int have = 0;
        for (int k = 0; k < NBUF && have < BUF_FRAMES; k++) {
            int i = (first + k) % NBUF;
            if (wbuf[i].status == NDSP_WBUF_DONE) break;
            int from = k == 0 ? pos : 0, n = BUF_FRAMES - from;
            if (n > BUF_FRAMES - have) n = BUF_FRAMES - have;
            memcpy(tmp + have * 2, pcm + i * BUF_FRAMES * 2 + from * 2, (size_t)n * 4);
            have += n;
        }
        audio_fade_out(tmp, tmp, BUF_FRAMES);
        ndspChnWaveBufClear(0);
        for (int i = 0; i < NBUF; i++) wbuf[i].status = NDSP_WBUF_DONE;
        // The fade goes into `next`, a buffer that was never queued, so the DSP cannot be playing it while the clear applies.
        memcpy(pcm + next * BUF_FRAMES * 2, tmp, sizeof tmp);
        DSP_FlushDataCache(pcm + next * BUF_FRAMES * 2, BUF_FRAMES * 4);
        ndspChnWaveBufAdd(0, &wbuf[next]);
        for (int t = 0; t < AUDIO_PAUSE_WAIT_MS && wbuf[next].status != NDSP_WBUF_DONE; t++) svcSleepThread(1000000LL);   // bounded: the DSP may be stopped
    }
    mix.gain = 0.0f;
    __atomic_store_n(&pauseAck, 1, __ATOMIC_RELEASE);
}

static void thread_main(void *arg) {
    (void)arg;
    bool running = true;     // the thread is feeding buffers (false while paused)
    bool primed = false;     // buffers have been queued since start/resume (an empty queue before that is no underrun)
    int next = 0;            // the buffer to queue next, in play order
    while (!stopThread) {
        LightEvent_WaitTimeout(&wake, 50 * 1000 * 1000LL);
        if (stopThread) break;
        apply_commands();   // every wakeup, so a request is never stuck behind the buffers
        if (mix.paused) {
            if (running) { pause_now(next); running = false; }
            else __atomic_store_n(&pauseAck, 1, __ATOMIC_RELEASE);   // already paused (a second pause request): acknowledge at once, the hook must not wait out its time
            continue;
        }
        if (!running) {   // resuming: nothing old is replayed; the mixer fades in from zero at its frozen position
            if (available) ndspChnWaveBufClear(0);
            for (int i = 0; i < NBUF; i++) wbuf[i].status = NDSP_WBUF_DONE;
            next = 0;
            primed = false;
            running = true;
        }
        if (available) {
            int queued = queued_count();
            if (primed && queued == 0) __atomic_fetch_add(&statUnderruns, 1, __ATOMIC_RELAXED);   // the DSP ran dry before we came back
            for (int n = audio_to_render(queued); n > 0 && wbuf[next].status == NDSP_WBUF_DONE; n--) {
                int16_t *out = pcm + next * BUF_FRAMES * 2;
                render_buffer(out);
                DSP_FlushDataCache(out, BUF_FRAMES * 4);
                ndspChnWaveBufAdd(0, &wbuf[next]);
                next = (next + 1) % NBUF;
            }
            primed = true;
        } else {
            // No NDSP: still render in real time (the script build dumps it); the output is thrown away.
            static int16_t scratch[BUF_FRAMES * 2];
            render_buffer(scratch);
            svcSleepThread(1000000000LL * BUF_FRAMES / SYNTH_RATE);
        }
    }
}

static void apt_hook(APT_HookType hook, void *param) {
    (void)param;
    switch (hook) {
    case APTHOOK_ONSUSPEND:
    case APTHOOK_ONSLEEP: audio_pause(true); break;
    case APTHOOK_ONRESTORE:
    case APTHOOK_ONWAKEUP: audio_pause(false); break;
    default: break;
    }
}

void audio_init(void) {
    audioq_init(&queue);
    audiomix_init(&mix, SYNTH_RATE);
    LightEvent_Init(&wake, RESET_ONESHOT);
    available = R_SUCCEEDED(ndspInit());
    if (available) {
        pcm = linearAlloc(NBUF * BUF_FRAMES * 4);
        if (!pcm) { ndspExit(); available = false; }
    }
    if (available) {
        ndspSetOutputMode(NDSP_OUTPUT_STEREO);
        ndspChnReset(0);
        ndspChnSetInterp(0, NDSP_INTERP_LINEAR);
        ndspChnSetRate(0, SYNTH_RATE);
        ndspChnSetFormat(0, NDSP_FORMAT_STEREO_PCM16);
        float m[12] = {1.0f, 1.0f};
        ndspChnSetMix(0, m);
        memset(pcm, 0, NBUF * BUF_FRAMES * 4);
        memset(wbuf, 0, sizeof wbuf);
        for (int i = 0; i < NBUF; i++) {
            wbuf[i].data_vaddr = pcm + i * BUF_FRAMES * 2;
            wbuf[i].nsamples = BUF_FRAMES;
            wbuf[i].status = NDSP_WBUF_DONE;
        }
        ndspSetCallback(ndsp_frame_done, NULL);
    }
    bool wantThread = available;
#ifdef SCRIPT
    dump = malloc((size_t)SYNTH_RATE * DUMP_SECONDS * 4);
    wantThread = true;   // the dump needs the mixer even without NDSP
#endif
    if (wantThread) {
        s32 prio = 0x30;
        svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
        thread = threadCreate(thread_main, NULL, 32 * 1024, audio_thread_prio(2, prio), 2, false);   // New 3DS
        if (thread) threadCore = 2;
        if (!thread) {
            APT_SetAppCpuTimeLimit(CORE1_LIMIT);
            thread = threadCreate(thread_main, NULL, 32 * 1024, audio_thread_prio(1, prio), 1, false);
            if (thread) threadCore = 1;
        }
        if (!thread) {   // the main core: below the main thread, so it never takes time from a frame
            thread = threadCreate(thread_main, NULL, 32 * 1024, audio_thread_prio(0, prio), 0, false);
            if (thread) threadCore = 0;
        }
        if (!thread && available) { ndspSetCallback(NULL, NULL); ndspExit(); linearFree(pcm); pcm = NULL; available = false; }
    }
    aptHook(&hookCookie, apt_hook, NULL);
    hooked = true;
    if (thread) LightEvent_Signal(&wake);
}

bool audio_available(void) { return available; }

void audio_sfx(uint8_t id) {
    if (!thread) return;
    if (audioq_push(&queue, (AudioCmd){AQ_SFX, id})) LightEvent_Signal(&wake);
}

void audio_music(int song) {
    if (!thread || song == lastMusic) return;
    lastMusic = song;
    audioq_push(&queue, (AudioCmd){AQ_MUSIC, (uint8_t)song});
}

void audio_settings(bool soundOn, bool musicOn) {
    if (!thread) return;
    int s = soundOn ? 1 : 0, m = soundOn && musicOn ? 1 : 0;   // music plays only when neither sound nor music is off
    if (s != lastSound) { lastSound = s; audioq_push(&queue, (AudioCmd){AQ_SFX_ON, (uint8_t)s}); }
    if (m != lastMusicOn) { lastMusicOn = m; audioq_push(&queue, (AudioCmd){AQ_MUSIC_ON, (uint8_t)m}); }
}

void audio_pause(bool paused) {
    if (!thread) return;
    if (paused) __atomic_store_n(&pauseAck, 0, __ATOMIC_RELEASE);
    audioq_push(&queue, (AudioCmd){paused ? AQ_PAUSE : AQ_RESUME, 0});
    LightEvent_Signal(&wake);
    // Called from the APT hook, just before libctru's own hook stops the DSP: give the fade-out a bounded moment to
    // play (at most AUDIO_HOOK_WAIT_MS), never longer, whatever state the DSP or the thread is in.
    if (paused) for (int t = 0; t < AUDIO_HOOK_WAIT_MS && !__atomic_load_n(&pauseAck, __ATOMIC_ACQUIRE); t++) svcSleepThread(1000000LL);
}

AudioStats audio_stats(void) {
    AudioStats st = {0};
    uint32_t count = __atomic_load_n(&statCount, __ATOMIC_RELAXED);
    st.underruns = __atomic_load_n(&statUnderruns, __ATOMIC_RELAXED);
    st.threadMsMax = (float)__atomic_load_n(&statMax, __ATOMIC_RELAXED) / 1000.0f;
    st.threadMsMean = count ? (float)__atomic_load_n(&statSum, __ATOMIC_RELAXED) / (float)count / 1000.0f : 0.0f;
    st.dropped = audioq_dropped(&queue);
    st.core = threadCore;   // kept after the thread ends, for the stats file
    return st;
}

#ifdef STRESS
AudioWindow audio_window_take(void) {
    AudioWindow w;
    w.count = __atomic_exchange_n(&winCount, 0, __ATOMIC_RELAXED);
    w.sumMs = (float)__atomic_exchange_n(&winSum, 0, __ATOMIC_RELAXED) / 1000.0f;
    w.maxMs = (float)__atomic_exchange_n(&winMax, 0, __ATOMIC_RELAXED) / 1000.0f;
    return w;
}
#endif

void audio_exit(void) {
    if (hooked) { aptUnhook(&hookCookie); hooked = false; }
    if (thread) {
        stopThread = true;
        LightEvent_Signal(&wake);
        threadJoin(thread, U64_MAX);
        threadFree(thread);
        thread = NULL;
    }
#ifdef SCRIPT
    AudioStats st = audio_stats();
    FILE *f = fopen(STATS_PATH, "wb");
    if (f) {
        fprintf(f, "core %d\nndsp %d\nunderruns %u\nthread_ms_max %.3f\nthread_ms_mean %.3f\nbuffers %u\nsfx_dropped %u\ndump_frames %u\n",
                st.core, available ? 1 : 0, (unsigned)st.underruns, (double)st.threadMsMax, (double)st.threadMsMean,
                (unsigned)statCount, (unsigned)st.dropped, (unsigned)dumpFrames);
        fclose(f);
    }
    dump_write();
    free(dump);
    dump = NULL;
#endif
    if (available) {
        ndspChnReset(0);
        ndspSetCallback(NULL, NULL);
        ndspExit();
        linearFree(pcm);
        pcm = NULL;
        available = false;
    }
}
