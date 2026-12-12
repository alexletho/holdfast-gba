// One binary for the 3DS host tests: each test file reports its failure count.
// `test3ds --dump <save.dat>` instead prints what a 3DS save file holds (for checking the emulator's SD card).
#include <stdio.h>
#include <string.h>
#include "save3ds.h"

int test_session_run(void);
int test_save3ds_run(void);
int test_rig_run(void);
int test_dash_run(void);
int test_boardanim_run(void);
int test_nightanim_run(void);
int test_scissor_run(void);
int test_fx_run(void);
int test_fxfeed_run(void);
int test_light_run(void);
int test_weather_run(void);
int test_synth_run(void);
int test_audioq_run(void);
int test_coach_run(void);
int test_floattext_run(void);
int test_stress_run_all(void);

static int dump(const char *path) {
    static Session s;
    int r = save3ds_read(path, &s);
    if (r != SAVE_OK) { printf("%s: %s\n", path, r == SAVE_MISSING ? "missing" : "damaged"); return 1; }
    printf("day %d\nhasGame %d\nruns %d %d %d %d %d\n", s.g.day, s.hasGame ? 1 : 0,
           s.runs[0], s.runs[1], s.runs[2], s.runs[3], s.runs[4]);
    printf("phase %d moves %d hearts %d/%d\n", s.g.phase, s.g.moves, s.g.hearts, s.g.maxHearts);
    return 0;
}

int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "--dump")) return dump(argv[2]);
    int failures = test_session_run() + test_save3ds_run() + test_dash_run() + test_rig_run() + test_boardanim_run() + test_nightanim_run() + test_scissor_run() + test_fx_run() + test_fxfeed_run() + test_light_run() + test_weather_run() + test_synth_run() + test_audioq_run() + test_coach_run() + test_floattext_run() + test_stress_run_all();
    if (failures) { printf("%d FAILED\n", failures); return 1; }
    printf("all tests passed\n");
    return 0;
}
