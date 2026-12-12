#ifdef SCRIPT
#include "script.h"
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "../../tests/scenarios.h"

#define DIR_BASE "sdmc:/3ds/Holdfast"
#define MAX_TOKENS 512

static char *text;                 // the script file, split in place into tokens
static char *tokens[MAX_TOKENS];
static int nTokens, pos, waitFrames;
static bool active, quit, releaseNext;
static int art;                    // set:art=N
static int tipsReq = -1;           // set:tips=on/off, until the app takes it (script_tips)
static uint32_t pressed;           // keys for the coming frame
static uint32_t held;              // keys held down across frames (HB ... RB)
// A shot in progress: ARMED waits for the next frame to be drawn, DRAWN has noted that frame's framebuffers,
// READY saves them once the GPU has finished (at the next C3D_FrameBegin).
enum { SHOT_NONE, SHOT_ARMED, SHOT_DRAWN, SHOT_READY };
static int shotState;
static const char *shotName;
static const uint8_t *shotTop, *shotBot;

// Records a failed step in errors.txt so emu_run.sh can tell the run did not fully work.
static void fail(const char *what, const char *name) {
    FILE *f = fopen(DIR_BASE "/errors.txt", "ab");
    if (!f) return;
    fprintf(f, "%s %s\n", what, name);
    fclose(f);
}

void script_init(void) {
    mkdir("sdmc:/3ds", 0777); mkdir(DIR_BASE, 0777); mkdir(DIR_BASE "/shots", 0777);
    FILE *f = fopen(DIR_BASE "/script.txt", "rb");
    if (!f) return;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n < 0) { fail("read", "script.txt"); fclose(f); return; }
    text = malloc((size_t)n + 1);
    if (!text) { fail("alloc", "script.txt"); fclose(f); return; }
    n = (long)fread(text, 1, (size_t)n, f);
    text[n] = 0;
    fclose(f);
    // Lines starting with '#' are comments: blank them out before splitting.
    for (char *line = text; *line; ) {
        char *end = strchr(line, '\n');
        if (*line == '#') memset(line, ' ', end ? (size_t)(end - line) : strlen(line));
        if (!end) break;
        line = end + 1;
    }
    for (char *t = strtok(text, " \t\r\n"); t && nTokens < MAX_TOKENS; t = strtok(NULL, " \t\r\n")) tokens[nTokens++] = t;
    active = true;
}

bool script_active(void) { return active; }
int script_tips(void) { int r = tipsReq; tipsReq = -1; return r; }
bool script_wants_quit(void) { return quit; }

uint32_t script_keys(uint32_t realKeysHeld) { return active ? pressed | held : realKeysHeld; }

// Saves both screens as one 400x480 24-bit BMP: the top screen above, the bottom one centred below on black.
// The framebuffers are BGR8, column-major and rotated: screen pixel (x, y) is at (x * 240 + (239 - y)) * 3.
static void save_shot(const char *name, const uint8_t *top, const uint8_t *bot) {
    char path[160];
    snprintf(path, sizeof path, DIR_BASE "/shots/%s.bmp", name);
    FILE *f = fopen(path, "wb");
    if (!f) { fail("open", name); return; }
    bool ok = true;
    // The GPU wrote these; drop any stale cached copy before the CPU reads them.
    GSPGPU_InvalidateDataCache(top, 400 * 240 * 3);
    GSPGPU_InvalidateDataCache(bot, 320 * 240 * 3);
    uint32_t size = 54 + 400 * 480 * 3;
    uint8_t hdr[54] = {'B', 'M'};
    memcpy(hdr + 2, &size, 4);
    uint32_t off = 54, dib = 40, w = 400, h = 480;
    uint16_t planes = 1, bpp = 24;
    memcpy(hdr + 10, &off, 4); memcpy(hdr + 14, &dib, 4);
    memcpy(hdr + 18, &w, 4); memcpy(hdr + 22, &h, 4);
    memcpy(hdr + 26, &planes, 2); memcpy(hdr + 28, &bpp, 2);
    ok = fwrite(hdr, 1, sizeof hdr, f) == sizeof hdr;
    static uint8_t row[400 * 3];
    for (int r = 479; r >= 0; r--) {   // BMP rows run bottom-up
        memset(row, 0, sizeof row);
        for (int x = 0; x < 400; x++) {
            const uint8_t *p = NULL;
            if (r < 240) p = top + (x * 240 + (239 - r)) * 3;
            else if (x >= 40 && x < 360) p = bot + ((x - 40) * 240 + (239 - (r - 240))) * 3;
            if (p) memcpy(row + x * 3, p, 3);
        }
        if (fwrite(row, 1, sizeof row, f) != sizeof row) ok = false;
    }
    if (fclose(f) != 0) ok = false;
    if (!ok) fail("write", name);
}

// done.txt tells emu_run.sh it may stop the emulator, so it is written by script_finish, after the app's last
// file write; the quit token only ends the loop.
void script_finish(void) {
    if (!active || !quit) return;
    FILE *f = fopen(DIR_BASE "/done.txt", "wb");
    if (!f) { fail("open", "done.txt"); return; }
    fputs("done\n", f);
    fclose(f);
}

static uint32_t key_token(const char *t) {
    static const struct { const char *name; uint32_t key; } map[] = {
        {"A", KEY_A}, {"B", KEY_B}, {"U", KEY_DUP}, {"D", KEY_DDOWN}, {"L", KEY_DLEFT}, {"R", KEY_DRIGHT},
        {"S", KEY_START}, {"E", KEY_SELECT}, {"RT", KEY_R}, {"LT", KEY_L},
    };
    for (size_t i = 0; i < sizeof map / sizeof map[0]; i++)
        if (!strcmp(t, map[i].name)) return map[i].key;
    return 0;
}

void script_frame_begun(void) {
    if (shotState != SHOT_READY) return;
    // C3D_FrameBegin has waited for the last frame's commands and display transfers: the noted buffers hold it,
    // and nothing writes them again before this frame's C3D_FrameEnd.
    save_shot(shotName, shotTop, shotBot);
    shotState = SHOT_NONE;
}

void script_frame_ending(void) {
    if (shotState != SHOT_ARMED) return;
    // C3D_FrameEnd transfers this frame into the framebuffers gfxGetFramebuffer returns now.
    shotTop = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, NULL, NULL);
    shotBot = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL);
    shotState = SHOT_DRAWN;
}

int script_art(void) { return art; }

bool script_after_frame(Game *g) {
    bool changed = false;
    if (!active || quit) return false;
    pressed = 0;
    if (shotState == SHOT_DRAWN) {
        // A buffer swap between the note and C3D_FrameEnd would make the note ambiguous: shoot the next frame then.
        bool same = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, NULL, NULL) == shotTop &&
                    gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL) == shotBot;
        shotState = same ? SHOT_READY : SHOT_ARMED;
        return changed;
    }
    if (shotState != SHOT_NONE) return changed;   // waiting for the shot frame to be drawn or saved
    if (releaseNext) { releaseNext = false; return changed; }   // a key is released for a frame before the next token
    if (waitFrames > 0) { waitFrames--; return changed; }
    while (pos < nTokens) {
        const char *t = tokens[pos++];
        if (t[0] == 'w' && t[1] >= '0' && t[1] <= '9') { waitFrames = atoi(t + 1); return changed; }
        if (!strncmp(t, "shot:", 5)) { shotName = t + 5; shotState = SHOT_ARMED; return changed; }
        if (!strcmp(t, "quit")) { quit = true; return changed; }
        if (!strcmp(t, "set:mixed")) { scen_mixed(g); changed = true; continue; }
        if (!strcmp(t, "set:mice")) { scen_mice(g); continue; }
        if (!strcmp(t, "set:frail")) { scen_frail(g); continue; }
        if (!strcmp(t, "set:endnight")) { scen_endnight(g); continue; }
        if (!strcmp(t, "set:walls")) { scen_walls(g); changed = true; continue; }
        if (!strcmp(t, "set:boss")) { scen_boss(g); continue; }
        if (!strcmp(t, "set:crowd")) { scen_crowd(g); continue; }
        if (!strcmp(t, "set:match")) { scen_match(g); changed = true; continue; }
        if (!strcmp(t, "set:burst")) { scen_burst(g); continue; }
        if (!strncmp(t, "set:day=", 8)) { g->day = (int16_t)atoi(t + 8); continue; }
        if (!strncmp(t, "set:bosslane=", 13)) { g->bossLane = (uint8_t)atoi(t + 13); continue; }   // the Rat King's lane (1..BW), as picked the day before
        if (!strncmp(t, "set:moves=", 10)) { g->moves = (int16_t)atoi(t + 10); continue; }
        if (!strncmp(t, "set:hearts=", 11)) { scen_hearts(g, atoi(t + 11)); continue; }
        if (!strncmp(t, "set:art=", 8)) { art = atoi(t + 8); continue; }
        if (!strcmp(t, "set:tips=on")) { tipsReq = 1; continue; }
        if (!strcmp(t, "set:tips=off")) { tipsReq = 0; continue; }
        if (!strcmp(t, "set:reward")) {   // the reward choice with three fixed offers: a placed Gun Cat, hearts, richer chests
            g->offered[0] = (Offer){P_PLACE, K_LAUNCHER, 2}; g->offered[1] = (Offer){P_HEARTS, 0, 5}; g->offered[2] = (Offer){P_RICH_CACHES, 0, 10};
            g->nOffered = 3; g->phase = PH_PERK; continue;
        }
        if (!strcmp(t, "set:place") || !strcmp(t, "set:place=ice")) {   // placing a reward: a Gun Cat II, or an Iceberg Cat II
            g->pending = (Tile){900, t[9] ? K_ICEBERG : K_LAUNCHER, 2}; g->phase = PH_PLACE; continue;
        }
        if (!strcmp(t, "set:over")) {   // game over with some stats
            g->phase = PH_OVER; g->day = 8; g->miceBeaten = 312; g->kingsBeaten = 1; g->merges = 57; g->bestCombo = 3; g->heartsLost = 21; continue;
        }
        if (!strncmp(t, "set:event=", 10)) { g->event = (uint8_t)atoi(t + 10); continue; }
        uint32_t k = key_token(t);
        if (k) { pressed = k; releaseNext = true; return changed; }
        // H<key> holds a key down until R<key> lets it go (e.g. HB w20 shot:x RB): a key name is never H or R + key.
        if ((t[0] == 'H' || t[0] == 'R') && (k = key_token(t + 1)) != 0) {
            if (t[0] == 'H') held |= k; else held &= ~k;
            return changed;
        }
    }
    quit = true;   // ran out of tokens
    return changed;
}
#endif
