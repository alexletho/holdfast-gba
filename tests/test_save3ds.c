// Host-side tests for the 3DS save file.
#include "save3ds.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, msg); failures++; } } while (0)

#define P "build/t_save.dat"
#define PTMP "build/t_save.dat.tmp"

static Session A, B, D;
static unsigned char bytes[65536];

static uint32_t sum_bytes(const unsigned char *p, size_t n) {
    uint32_t sum = 0x1234;
    for (size_t i = 0; i < n; i++) sum = sum * 31 + p[i];
    return sum;
}
static size_t slurp(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    size_t n = fread(bytes, 1, sizeof bytes, f);
    fclose(f);
    return n;
}
static void spit(const char *path, size_t n) {
    FILE *f = fopen(path, "wb");
    if (f) { fwrite(bytes, 1, n, f); fclose(f); }
}
static bool exists(const char *path) { FILE *f = fopen(path, "rb"); if (f) fclose(f); return f != NULL; }
static void fix_sum(size_t n) { uint32_t sum = sum_bytes(bytes, n - 4); memcpy(bytes + n - 4, &sum, 4); }

static void make_session(Session *s) {
    session_init(s);
    session_new_game(s, 7); (s)->coach.n = 0;   // (the opening tips are the coach tests' business)
    s->g.moves = 10;
    s->cx = 1; s->cy = 1;
    Input a = {BTN_A, BTN_A, BTN_A, 0}, r = {BTN_RIGHT, BTN_RIGHT, BTN_RIGHT, 0};
    session_frame(s, &a); session_frame(s, &r);
    s->cx = 3; s->cy = 2;
    session_frame(s, &a); session_frame(s, &r);
    int16_t runs[5] = {30, 12, 0, 0, 0};
    memcpy(s->runs, runs, sizeof runs);
    s->musicOff = 1; s->tipsOff = 1; s->firstMoveDone = 1; s->seen = 0x1234;
}

static bool is_defaults(const Session *s) {
    Session d;
    session_init(&d);
    return memcmp(&d, s, sizeof d) == 0;
}

static void test_save_round_trip(void) {
    make_session(&A);
    CHECK(A.hasGame && A.g.nextId > 0, "test session has a run");
    CHECK(save3ds_write(P, &A), "write succeeds");
    session_init(&B);
    CHECK(save3ds_read(P, &B) == SAVE_OK, "read ok");
    CHECK(memcmp(&A.g, &B.g, sizeof A.g) == 0, "game equal");
    CHECK(memcmp(A.runs, B.runs, sizeof A.runs) == 0 && B.runs[0] == 30 && B.runs[1] == 12, "runs equal");
    CHECK(B.musicOff == 1 && B.soundOff == 0 && B.tipsOff == 1 && B.firstMoveDone == 1 && B.seen == 0x1234, "settings equal");
    CHECK(B.hasGame, "hasGame equal");
    A.soundOff = 1; A.musicOff = 0; A.hasGame = false;
    CHECK(save3ds_write(P, &A), "overwrite succeeds");
    CHECK(save3ds_read(P, &B) == SAVE_OK && B.soundOff == 1 && B.musicOff == 0 && !B.hasGame, "overwrite read back");
}

static void test_save_damaged_and_missing(void) {
    remove("build/t_nothing.dat"); remove("build/t_nothing.dat.tmp");
    make_session(&B);   // a dirty session: failure must reset it
    CHECK(save3ds_read("build/t_nothing.dat", &B) == SAVE_MISSING, "missing file");
    CHECK(is_defaults(&B), "missing leaves defaults");

    make_session(&A);
    CHECK(save3ds_write(P, &A), "write");
    size_t n = slurp(P);
    CHECK(n > 100, "file has content");

    bytes[n / 2] ^= 0x40;
    spit(P, n);
    make_session(&B);
    CHECK(save3ds_read(P, &B) == SAVE_DAMAGED, "flipped byte");
    CHECK(is_defaults(&B), "flipped byte leaves defaults");

    spit(P, 10);
    make_session(&B);
    CHECK(save3ds_read(P, &B) == SAVE_DAMAGED, "truncated to 10 bytes");
    CHECK(is_defaults(&B), "truncated leaves defaults");

    spit(P, 0);
    CHECK(save3ds_read(P, &B) == SAVE_DAMAGED, "empty file");

    save3ds_write(P, &A); n = slurp(P);
    spit(P, n - 1);
    CHECK(save3ds_read(P, &B) == SAVE_DAMAGED, "one byte short");
    bytes[n] = 0;
    spit(P, n + 1);
    CHECK(save3ds_read(P, &B) == SAVE_DAMAGED, "one byte long");

    // Right checksum, wrong header fields: the header checks themselves must reject.
    save3ds_write(P, &A); n = slurp(P);
    uint16_t v = SAVE3DS_VERSION + 1;
    memcpy(bytes + 4, &v, 2); fix_sum(n); spit(P, n);
    make_session(&B);
    CHECK(save3ds_read(P, &B) == SAVE_DAMAGED, "a newer version");
    CHECK(is_defaults(&B), "a newer version leaves defaults");
    v = 1;   // a version 1 header on a file of this build's size
    save3ds_write(P, &A); n = slurp(P);
    memcpy(bytes + 4, &v, 2); fix_sum(n); spit(P, n);
    CHECK(save3ds_read(P, &B) == SAVE_DAMAGED, "version 1 header on a version 2 body");

    save3ds_write(P, &A); n = slurp(P);
    uint16_t sz = (uint16_t)(sizeof(Game) + 1);
    memcpy(bytes + 6, &sz, 2); fix_sum(n); spit(P, n);
    CHECK(save3ds_read(P, &B) == SAVE_DAMAGED, "wrong sizeof(Game)");

    save3ds_write(P, &A); n = slurp(P);
    bytes[0] ^= 1; fix_sum(n); spit(P, n);
    CHECK(save3ds_read(P, &B) == SAVE_DAMAGED, "wrong magic");

    save3ds_write(P, &A); n = slurp(P);
    bytes[8 + 4] = 2; fix_sum(n); spit(P, n);   // hasGame byte is not a bool
    CHECK(save3ds_read(P, &B) == SAVE_DAMAGED, "hasGame byte out of range");
    CHECK(is_defaults(&B), "bad hasGame leaves defaults");
}

static void test_save_atomic(void) {
    make_session(&A);
    remove(PTMP);
    CHECK(save3ds_write(P, &A), "first write");
    CHECK(!exists(PTMP), "no .tmp after a write");
    CHECK(save3ds_write(P, &A), "write over an existing file");
    CHECK(!exists(PTMP), "no .tmp after an overwrite");
}

static void test_save_tmp_fallback(void) {
    make_session(&A);
    CHECK(save3ds_write(P, &A), "write");
    size_t n = slurp(P);
    remove(P);
    spit(PTMP, n);   // power cut between remove and rename
    session_init(&B);
    CHECK(save3ds_read(P, &B) == SAVE_OK, "reads the .tmp when the file is missing");
    CHECK(memcmp(&A.g, &B.g, sizeof A.g) == 0 && B.runs[0] == 30, "fallback content");
    // A good file wins over a stale .tmp.
    A.runs[0] = 99;
    CHECK(save3ds_write(P, &A), "write again");
    spit(PTMP, n);
    CHECK(save3ds_read(P, &B) == SAVE_OK && B.runs[0] == 99, "file preferred over .tmp");
    remove(PTMP);
    // A damaged .tmp alone is not a save.
    remove(P);
    bytes[n / 2] ^= 1; spit(PTMP, n);
    make_session(&B);
    CHECK(save3ds_read(P, &B) == SAVE_DAMAGED && is_defaults(&B), "damaged .tmp alone");
    remove(PTMP);
}

static void test_save_makes_parent_folders(void) {
    make_session(&A);
    const char *file = "build/t_save_dirs/a/b/save.dat";
    remove(file);
    CHECK(save3ds_write(file, &A), "write into new nested folders");
    CHECK(save3ds_read(file, &D) == SAVE_OK, "read from nested folders");
    CHECK(save3ds_write(file, &A), "write when the folders exist");
    remove(file);
    rmdir("build/t_save_dirs/a/b"); rmdir("build/t_save_dirs/a"); rmdir("build/t_save_dirs");
}

static void test_save_write_failure(void) {
    make_session(&A);
    CHECK(save3ds_write(P, &A), "write");
    // A parent that is a file: nothing can be created there.
    CHECK(!save3ds_write(P "/x/save.dat", &A), "folder is a file");
    CHECK(!save3ds_write(P "/save.dat", &A), "parent is a file");
    // The target is a folder that can't be removed: the .tmp must not be left behind.
    mkdir("build/t_save_isdir", 0777);
    FILE *f = fopen("build/t_save_isdir/x", "wb"); if (f) fclose(f);
    CHECK(!save3ds_write("build/t_save_isdir", &A), "target is a folder");
    CHECK(!exists("build/t_save_isdir.tmp"), "failed write leaves no .tmp");
    remove("build/t_save_isdir/x");
    rmdir("build/t_save_isdir");
}

// A save whose checksum is right but whose counts would index past Game's arrays is damaged, not loaded.
static void test_save_counts_checked(void) {
    for (int k = 0; k < 10; k++) {
        make_session(&A);
        Game *g = &A.g;
        switch (k) {
        case 0: g->phase = PH_OVER + 1; break;
        case 1: g->nEnemies = MAX_ENEMIES + 1; break;
        case 2: g->nPlan = MAX_PLAN + 1; break;
        case 3: g->nextSpawn = (uint16_t)(g->nPlan + 1); break;
        case 4: g->nOffered = 4; break;
        case 5: g->event = EVT_COUNT; break;
        case 6: g->bossLane = BW + 1; break;
        case 7: g->nEnemies = 1; g->enemies[0].type = E_COUNT; break;
        case 8: g->nEnemies = 1; g->enemies[0].col = BW; break;
        case 9: g->nPlan = 2; g->nextSpawn = 0; g->plan[1].col = BW; break;
        }
        CHECK(save3ds_write(P, &A), "write a save with a bad count");
        make_session(&B);
        CHECK(save3ds_read(P, &B) == SAVE_DAMAGED, "a count out of range is damaged");
        CHECK(is_defaults(&B), "a bad count leaves defaults");
    }
    // The limits themselves are fine.
    make_session(&A);
    A.g.phase = PH_OVER; A.g.nPlan = MAX_PLAN; A.g.nextSpawn = MAX_PLAN; A.g.nOffered = 3; A.g.event = EVT_COUNT - 1; A.g.bossLane = BW;
    CHECK(save3ds_write(P, &A), "write a save at the limits");
    CHECK(save3ds_read(P, &B) == SAVE_OK, "counts at their limits load");
}

// The 3DS's rename won't replace an existing file. A host rename that behaves the same way takes the remove-and-retry
// path: two writes in a row and a read must still work and leave no .tmp.
static int noOverwriteCalls, noOverwriteRefused;
static int no_overwrite_rename(const char *from, const char *to) {
    noOverwriteCalls++;
    if (exists(to)) { noOverwriteRefused++; errno = EEXIST; return -1; }
    return rename(from, to);
}
static void test_save_no_overwrite_rename(void) {
    make_session(&A);
    remove(P); remove(PTMP);
    save3ds_rename = no_overwrite_rename;
    noOverwriteCalls = noOverwriteRefused = 0;
    CHECK(save3ds_write(P, &A), "first write (no file yet)");
    A.runs[0] = 77;
    CHECK(save3ds_write(P, &A), "second write over the file");
    save3ds_rename = rename;
    CHECK(noOverwriteRefused == 1 && noOverwriteCalls == 3, "the second write was refused once, then retried");
    session_init(&B);
    CHECK(save3ds_read(P, &B) == SAVE_OK && B.runs[0] == 77, "the second write is what reads back");
    CHECK(!exists(PTMP), "no .tmp left behind");
}

// The 3DS holds 240 mice at once (the GBA 96). A save from milestone 1 (96 mice, version 1) still loads:
// tests/fixtures/save3ds_m1.dat was written by that build, mid-night, with the values checked here.
static void test_save_upgrades_m1(void) {
    CHECK(MAX_ENEMIES == 240, "the 3DS build holds 240 mice");
    make_session(&B);
    CHECK(save3ds_read("tests/fixtures/save3ds_m1.dat", &B) == SAVE_OK, "milestone 1 save loads");
    const Game *g = &B.g;
    CHECK(B.tipsOff == 1 && B.soundOff == 1 && B.seen == 0x1234 && B.runs[0] == 50 && B.runs[4] == 46, "m1 settings and runs");
    CHECK(g->day == 42 && g->hearts == 13 && g->maxHearts == 20 && g->phase == PH_NIGHT, "m1 day, hearts, phase");
    CHECK(g->nEnemies == 3, "m1 mice count");
    for (int i = 0; i < 3; i++)
        CHECK(g->enemies[i].y == (i + 2) * 65536 && g->enemies[i].id == 700 + i && g->enemies[i].col == i, "m1 mice");
    CHECK(g->enemies[95].id == 999 && g->enemies[96].id == 0 && g->enemies[MAX_ENEMIES - 1].id == 0, "m1 slots past 96 start empty");
    CHECK(g->nPlan == 5 && g->nextSpawn == 2 && g->plan[4].frame == 40 && g->plan[4].col == 4, "m1 plan");
    CHECK(g->nightFrames == 1234 && g->cooldown[2][3] == 17 && g->perks[P_EXTRA_MOVES] == 2, "m1 night state");
    CHECK(g->rng == 0xC0FFEE && g->nextEnemyId == 703 && g->miceBeaten == 321 && g->kingsBeaten == 5, "m1 counters");
    CHECK(g->bossLane == 3 && g->bountyPct == 10 && g->deepWater == 1, "m1 fields at the end of Game");

    // Saved again, it is a version 2 file that holds all 240 mice.
    B.g.nEnemies = MAX_ENEMIES;
    for (int i = 0; i < MAX_ENEMIES; i++) B.g.enemies[i] = (Enemy){65536, 512, 512, (uint16_t)(3000 + i), E_GRUNT, (uint8_t)(i % BW), 0, 0};
    CHECK(save3ds_write(P, &B), "write 240 mice");
    size_t n = slurp(P);
    uint16_t v; memcpy(&v, bytes + 4, 2);
    CHECK(v == 2, "written as version 2");
    make_session(&D);
    CHECK(save3ds_read(P, &D) == SAVE_OK, "240 mice load back");
    CHECK(D.g.nEnemies == MAX_ENEMIES && D.g.enemies[MAX_ENEMIES - 1].id == 3000 + MAX_ENEMIES - 1 && D.g.deepWater == 1, "all 240 mice kept");

    // The milestone 1 file with a byte changed fails its checksum.
    FILE *f = fopen("tests/fixtures/save3ds_m1.dat", "rb");
    n = f ? fread(bytes, 1, sizeof bytes, f) : 0;
    if (f) fclose(f);
    bytes[100] ^= 1; spit(P, n);
    make_session(&B);
    CHECK(save3ds_read(P, &B) == SAVE_DAMAGED, "damaged m1 save is refused");
}

// save3ds_write is encode + write_bytes: the app encodes on the main thread and a writer thread does the I/O.
static unsigned char encoded[SAVE3DS_FILE_BYTES + 16];
static void test_save_encode_matches_write(void) {
    make_session(&A);
    remove(P); remove(PTMP);
    CHECK(save3ds_write(P, &A), "write");
    size_t n = slurp(P);
    memset(encoded, 0xEE, sizeof encoded);
    CHECK(save3ds_encode(&A, encoded) == SAVE3DS_FILE_BYTES, "encode returns the file size");
    CHECK(n == SAVE3DS_FILE_BYTES, "the file is SAVE3DS_FILE_BYTES long");
    CHECK(memcmp(encoded, bytes, SAVE3DS_FILE_BYTES) == 0, "encoded bytes equal the written file");
    CHECK(encoded[SAVE3DS_FILE_BYTES] == 0xEE, "encode writes no more than SAVE3DS_FILE_BYTES");
}

static void test_save_encode_is_a_snapshot(void) {
    make_session(&A);
    remove(P); remove(PTMP);
    int oldDay = A.g.day;
    save3ds_encode(&A, encoded);
    A.g.day = oldDay + 5;   // the game moves on before the writer runs
    CHECK(save3ds_write_bytes(P, encoded, SAVE3DS_FILE_BYTES), "write_bytes");
    make_session(&B);
    CHECK(save3ds_read(P, &B) == SAVE_OK && B.g.day == oldDay, "the file holds the day at encode time");
}

int test_save3ds_run(void) {
    test_save_encode_matches_write();
    test_save_encode_is_a_snapshot();
    test_save_round_trip();
    test_save_damaged_and_missing();
    test_save_atomic();
    test_save_tmp_fallback();
    test_save_makes_parent_folders();
    test_save_write_failure();
    test_save_counts_checked();
    test_save_no_overwrite_rename();
    test_save_upgrades_m1();
    remove(P); remove(PTMP);
    return failures;
}
