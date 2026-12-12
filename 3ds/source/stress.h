// The stress build (`3ds/tools/build.sh stress` -> holdfast_stress.3dsx, -DSTRESS): a scripted 80 s run that measures frame
// cost and audio under the worst case the game can reach, and writes sdmc:/3ds/Holdfast/stress.txt for the owner to send back.
// The run, as the GBA's: day 70, a full board of level III-IV cats, tips off, sound and music on; 20 s at each night speed
// (1x, 2x, 4x) under Storm, then 20 s at 4x under Festival (active from the phase's start, with its night-start confetti), a Rat King
// burst every 5 s, the crowd kept at 240 mice. The player's keys and touches are ignored during the run (HOME still exits).
// All of it is platform-free except stress_draw_done; the shipped build compiles none of this (stress.c is empty without
// -DSTRESS, and the host tests build it with -DSTRESS_HOST).
#ifndef HOLDFAST_STRESS_H
#define HOLDFAST_STRESS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "session.h"

#define STRESS_PHASES 4
#define STRESS_PHASE_FRAMES 1200    // 20 s at 60 frames a second
#define STRESS_MAX_SAMPLES 1400     // CPU samples kept for the percentile (a phase never needs more than 1200)
#define STRESS_REFRESH_MS 16.7f     // one display refresh
#define STRESS_MISSED_MS (1.5f * STRESS_REFRESH_MS)   // a loop period over this is a missed refresh (the frame took two refreshes)
#define STRESS_BURST_FRAMES 300     // a Rat King burst every 5 s

// One frame's times, all from svcGetSystemTick except drawMs (citro3d's own: FrameBegin after its sync wait to FrameEnd, the CPU
// building the draw commands) and gpuMs (citro3d's drawing time).
//   logicMs: the top of the loop to just before C3D_FrameBegin: input, session_frame (game, fx, night and weather steps), audio pushes.
//   periodMs: from the top of the previous loop to the top of this one: what the player sees (a refresh is 16.7 ms).
// The frame's cost is logicMs + drawMs (the wait for the refresh in C3D_FrameBegin is not cost).
typedef struct { float logicMs, drawMs, gpuMs, periodMs; } StressFrame;

typedef struct { float min, mean, max, p95; } StressStat;

typedef struct {
    const char *name; int frames;
    StressStat logic, draw, frame, period;   // frame = logic + draw
    float gpuMean, gpuMax;
    int missed;                     // frames whose loop period was over STRESS_MISSED_MS
    float partMean; int partMax;    // live particles
    uint32_t underruns;             // audio underruns during the phase
    float thrMean, thrMax;          // the audio thread's render ms per buffer, over this phase
} StressPhase;

typedef struct {
    float v[4][STRESS_MAX_SAMPLES]; int n, frames;   // samples kept for the percentiles: logic, draw, frame, period
    float sum[4], mn[4], mx[4], gpuSum, gpuMax;
    int missed; long partSum; int partMax;
} StressAcc;

// One frame's audio numbers. ok: NDSP is up (else no sound and no audio numbers). underruns: the total so far. count, sumMs, maxMs: the
// audio thread's buffers rendered since the previous frame, their render time added up and their longest (ms).
typedef struct { bool ok; uint32_t underruns; uint32_t count; float sumMs, maxMs; } StressAudio;

typedef struct {
    int frame, phase;
    bool measuring, done, needSpeed;
    uint32_t nextId, underrunBase, rng;
    uint32_t thrCount; float thrSum, thrMax;   // this phase's audio thread totals
    StressAcc acc;
    StressPhase res[STRESS_PHASES];
} Stress;

void stress_acc_reset(StressAcc *a);
void stress_acc_add(StressAcc *a, const StressFrame *f, int particles);
void stress_acc_result(const StressAcc *a, const char *name, StressPhase *out);   // the audio fields are left 0
// The report text for `count` phases; returns its length (the text is cut to fit n). audio false: no NDSP, so the audio
// fields say so instead of showing zeros.
int stress_format(char *out, size_t n, const char *date, int fxCap, bool audio, const StressPhase *ph, int count);

void stress_start(Stress *r, Session *s);                      // sets the scene: day 70, the board, tips off, Storm
void stress_input(Stress *r, Session *s, Input *in);           // before session_frame: drops the player's input (the run is scripted), keeps the scene, starts the night, sets the speed
// After the frame: this frame's times (and the audio thread's numbers). Records it when the frame counts;
// true once, when the last phase is complete.
bool stress_after(Stress *r, Session *s, const StressFrame *f, const StressAudio *au);
int stress_report(const Stress *r, char *out, size_t n, const char *date, int fxCap, bool audio);

#ifdef STRESS
#include <citro2d.h>
void stress_draw_init(C2D_Font font);   // before the frame loop: parses the messages with the app's font (NULL: the default)
void stress_draw_done(bool written);   // the bottom screen's message: done, or that stress.txt could not be written
#endif

#endif
