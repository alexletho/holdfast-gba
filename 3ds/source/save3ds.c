#include "save3ds.h"
#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

// Layout: magic u32, version u16, sizeof(Game) u16, tipsOff, firstMoveDone, soundOff, musicOff, hasGame,
// seen u16, runs[5] s16, Game, checksum u32 (over everything before it). Little-endian, as on both targets.
#define HEADER_BYTES (4 + 2 + 2)
#define SETTINGS_BYTES 5
#define TAIL_BYTES (2 + 5 * 2)
#define BODY_BYTES (HEADER_BYTES + SETTINGS_BYTES + TAIL_BYTES + sizeof(Game))
#define FILE_BYTES (BODY_BYTES + 4)
typedef char file_bytes_match[FILE_BYTES == SAVE3DS_FILE_BYTES ? 1 : -1];

// Version 1 (milestone 1) had room for 96 mice. Game is otherwise the same, and the extra mice shift what
// follows the enemies array by a multiple of 4 bytes (Game's alignment), so the rest keeps its layout.
#define V1_ENEMIES 96
#define V1_GROWTH ((MAX_ENEMIES - V1_ENEMIES) * sizeof(Enemy))
#define V1_GAME_BYTES (sizeof(Game) - V1_GROWTH)
#define V1_FILE_BYTES (FILE_BYTES - V1_GROWTH)
#define ENEMIES_END(n) (offsetof(Game, enemies) + (n) * sizeof(Enemy))
typedef char v1_layout_shift_keeps_alignment[MAX_ENEMIES >= V1_ENEMIES && V1_GROWTH % 4 == 0 ? 1 : -1];
#define PATH_MAX_LEN 256

static unsigned char buf[FILE_BYTES];

#ifdef SAVE3DS_TEST_HOOKS
int (*save3ds_rename)(const char *from, const char *to) = rename;
#define RENAME save3ds_rename
#else
#define RENAME rename
#endif

// The GBA's sum_bytes (source/main.c).
static uint32_t sum_bytes(const unsigned char *p, size_t n) {
    uint32_t sum = 0x1234;
    for (size_t i = 0; i < n; i++) sum = sum * 31 + p[i];
    return sum;
}

static unsigned char *put(unsigned char *p, const void *src, size_t n) { memcpy(p, src, n); return p + n; }
static const unsigned char *take(const unsigned char *p, void *dst, size_t n) { memcpy(dst, p, n); return p + n; }

// mkdir every folder of path, skipping a "dev:" prefix and the root. EEXIST is fine.
static bool make_parents(const char *path) {
    char dir[PATH_MAX_LEN];
    size_t n = strlen(path);
    if (n >= sizeof dir) return false;
    memcpy(dir, path, n + 1);
    size_t start = 0;
    const char *colon = strchr(dir, ':');
    const char *slash0 = strchr(dir, '/');
    if (colon && (!slash0 || colon < slash0)) start = (size_t)(colon - dir) + 1;
    while (dir[start] == '/') start++;
    for (size_t i = start; i < n; i++) {
        if (dir[i] != '/') continue;
        dir[i] = 0;
        if (mkdir(dir, 0777) != 0 && errno != EEXIST) return false;
        dir[i] = '/';
    }
    return true;
}

size_t save3ds_encode(const Session *s, unsigned char *out) {
    uint32_t magic = SAVE3DS_MAGIC, sum;
    uint16_t version = SAVE3DS_VERSION, gameSize = (uint16_t)sizeof(Game);
    unsigned char settings[SETTINGS_BYTES] = {s->tipsOff, s->firstMoveDone, s->soundOff, s->musicOff, s->hasGame ? 1 : 0};
    unsigned char *p = out;
    p = put(p, &magic, 4); p = put(p, &version, 2); p = put(p, &gameSize, 2);
    p = put(p, settings, sizeof settings);
    p = put(p, &s->seen, 2); p = put(p, s->runs, sizeof s->runs);
    p = put(p, &s->g, sizeof(Game));
    sum = sum_bytes(out, BODY_BYTES);
    put(p, &sum, 4);
    return FILE_BYTES;
}

bool save3ds_write(const char *path, const Session *s) {
    static unsigned char out[FILE_BYTES];   // not on the stack; the app's writer thread uses its own buffers
    size_t n = save3ds_encode(s, out);
    return save3ds_write_bytes(path, out, n);
}

bool save3ds_write_bytes(const char *path, const unsigned char *bytes, size_t n) {
    char tmp[PATH_MAX_LEN];
    if (snprintf(tmp, sizeof tmp, "%s.tmp", path) >= (int)sizeof tmp) return false;
    if (!make_parents(path)) return false;
    FILE *f = fopen(tmp, "wb");
    if (!f) return false;
    bool ok = fwrite(bytes, 1, n, f) == n;
    if (fclose(f) != 0) ok = false;
    if (!ok) { remove(tmp); return false; }
    if (RENAME(tmp, path) == 0) return true;
    // The 3DS's rename fails when the target exists: remove it and try once more.
    bool removed = remove(path) == 0;
    if (RENAME(tmp, path) == 0) return true;
    if (!removed) remove(tmp);   // else the .tmp is the only copy; read falls back to it
    return false;
}

// The loaded run's counts and indexes stay inside Game's arrays (and the name tables): anything else is damage
// that a checksum happened to miss, or a file from a different build.
static bool game_in_range(const Game *g) {
    if (g->phase > PH_OVER || g->nEnemies > MAX_ENEMIES || g->nPlan > MAX_PLAN || g->nextSpawn > g->nPlan ||
        g->nOffered > 3 || g->event >= EVT_COUNT || g->bossLane > BW) return false;
    for (int i = 0; i < g->nEnemies; i++) if (g->enemies[i].type >= E_COUNT || g->enemies[i].col >= BW) return false;
    for (int i = 0; i < g->nPlan; i++) if (g->plan[i].type >= E_COUNT || g->plan[i].col >= BW) return false;
    return true;
}

// SAVE_OK (parsed into out), SAVE_MISSING or SAVE_DAMAGED. out is untouched unless SAVE_OK.
static int parse_file(const char *file, Session *out) {
    FILE *f = fopen(file, "rb");
    if (!f) return SAVE_MISSING;
    size_t got = fread(buf, 1, FILE_BYTES, f);
    int extra = fgetc(f);
    fclose(f);
    bool v1 = got == V1_FILE_BYTES && V1_FILE_BYTES != FILE_BYTES;
    if ((got != FILE_BYTES && !v1) || extra != EOF) return SAVE_DAMAGED;

    uint32_t magic, sum;
    uint16_t version, gameSize;
    const unsigned char *p = take(buf, &magic, 4);
    p = take(p, &version, 2); p = take(p, &gameSize, 2);
    if (magic != SAVE3DS_MAGIC) return SAVE_DAMAGED;
    if (v1 ? version != 1 || gameSize != V1_GAME_BYTES : version != SAVE3DS_VERSION || gameSize != sizeof(Game)) return SAVE_DAMAGED;
    take(buf + got - 4, &sum, 4);
    if (sum != sum_bytes(buf, got - 4)) return SAVE_DAMAGED;

    unsigned char settings[SETTINGS_BYTES];
    p = take(p, settings, sizeof settings);
    if (settings[4] > 1) return SAVE_DAMAGED;
    static Session tmp;   // sizeof(Session), about 84 KB now (Fx's particle pool, the effects page's stage Game): kept off the 3DS's 32 KB main stack
    session_init(&tmp);
    tmp.tipsOff = settings[0]; tmp.firstMoveDone = settings[1]; tmp.soundOff = settings[2]; tmp.musicOff = settings[3];
    tmp.hasGame = settings[4] != 0;
    p = take(p, &tmp.seen, 2); p = take(p, tmp.runs, sizeof tmp.runs);
    if (v1) {   // the mice it had, then room for more, then the rest of Game as it was
        memset(&tmp.g, 0, sizeof(Game));
        memcpy(&tmp.g, p, ENEMIES_END(V1_ENEMIES));
        memcpy((unsigned char *)&tmp.g + ENEMIES_END(MAX_ENEMIES), p + ENEMIES_END(V1_ENEMIES), V1_GAME_BYTES - ENEMIES_END(V1_ENEMIES));
    } else take(p, &tmp.g, sizeof(Game));
    if (!game_in_range(&tmp.g)) return SAVE_DAMAGED;
    *out = tmp;
    return SAVE_OK;
}

int save3ds_read(const char *path, Session *s) {
    int r = parse_file(path, s);
    if (r == SAVE_MISSING) {
        char tmp[PATH_MAX_LEN];
        if (snprintf(tmp, sizeof tmp, "%s.tmp", path) < (int)sizeof tmp) r = parse_file(tmp, s);
    }
    if (r != SAVE_OK) session_init(s);
    return r;
}
