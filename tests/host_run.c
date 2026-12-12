// Desktop preview: runs the GBA game code on a computer and renders the GBA screen to images,
// following the GBA's mode-0 display rules (tiled BGs, 8bpp sprites, priorities, window darkening,
// semi-transparent sprites). Not an emulator: it only understands what Holdfast uses.
//
// Usage: host_run <outdir> <script tokens...>
//   wN = wait N frames, A B U D L R = keys, S = START, E = SELECT, RT/LT = shoulder buttons,
//   shot:NAME = save <outdir>/NAME.ppm, +B / -B = hold / release B
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint8_t host_io[0x400], host_pal[0x400], host_vram[0x18000], host_oam[0x400], host_sram[0x10000];

#define main gba_main
#include "../source/main.c"
#undef main

static char **script;
static int scriptLen, scriptPos, waitFrames, releaseNext;
static u16 heldKeys;   // +B holds B down until -B
static const char *outDir;
static long hostFrame;

static u16 rd16(const uint8_t *m, u32 off) { return (u16)(m[off] | (m[off + 1] << 8)); }
static u16 io(u32 off) { return rd16(host_io, off); }

static void rgb(u16 c, uint8_t *o) { o[0] = (uint8_t)((c & 31) * 255 / 31); o[1] = (uint8_t)(((c >> 5) & 31) * 255 / 31); o[2] = (uint8_t)(((c >> 10) & 31) * 255 / 31); }

// Returns palette index (0 = transparent) for BG n at screen pixel.
static int bg_pixel(int n, int x, int y, bool *is8) {
    u16 cnt = io(0x008 + 2 * n);
    int cbb = (cnt >> 2) & 3, sbb = (cnt >> 8) & 31, bpp8 = cnt & 0x80;
    int hofs = io(0x010 + 4 * n) & 511, vofs = io(0x012 + 4 * n) & 511;
    int px = (x + hofs) & 255, py = (y + vofs) & 255;
    u16 se = rd16(host_vram, sbb * 0x800 + ((py / 8) * 32 + px / 8) * 2);
    int tile = se & 0x3FF, tx = px & 7, ty = py & 7;
    if (se & 0x400) tx = 7 - tx;
    if (se & 0x800) ty = 7 - ty;
    *is8 = bpp8 != 0;
    if (bpp8) return host_vram[cbb * 0x4000 + tile * 64 + ty * 8 + tx];
    int b = host_vram[cbb * 0x4000 + tile * 32 + ty * 4 + tx / 2];
    int v = (tx & 1) ? (b >> 4) : (b & 15);
    return v ? ((se >> 12) * 16 + v) : 0;
}

static void render(const char *name) {
    static uint8_t img[160][240][3];
    u16 dcnt = io(0x000), bld = io(0x050), bldy = io(0x054) & 31;
    int wx0 = io(0x040) >> 8, wx1 = io(0x040) & 255, wy0 = io(0x044) >> 8, wy1 = io(0x044) & 255;
    for (int y = 0; y < 160; y++)
        for (int x = 0; x < 240; x++) {
            int bestPrio = 9, bestLayer = 5;   // layer: 0-3 BG, 4 OBJ, 5 backdrop
            u16 color = rd16(host_pal, 0), below = color;
            bool semi = false;
            // BGs: lower prio number wins, then lower BG index.
            for (int n = 3; n >= 0; n--) {
                if (!(dcnt & (0x100 << n))) continue;
                bool b8;
                int idx = bg_pixel(n, x, y, &b8);
                if (!idx) continue;
                int prio = io(0x008 + 2 * n) & 3;
                if (prio < bestPrio || (prio == bestPrio && n < bestLayer)) {
                    below = color;
                    bestPrio = prio; bestLayer = n;
                    color = rd16(host_pal, (u32)idx * 2);
                }
            }
            // Sprites (OAM index 0 on top): drawn if prio <= best BG prio.
            if (dcnt & 0x1000)
                for (int i = 127; i >= 0; i--) {
                    u16 a0 = rd16(host_oam, i * 8), a1 = rd16(host_oam, i * 8 + 2), a2 = rd16(host_oam, i * 8 + 4);
                    if (a0 & 0x0200) continue;
                    static const int SW[3][4] = {{8, 16, 32, 64}, {16, 32, 32, 64}, {8, 8, 16, 32}};
                    static const int SH[3][4] = {{8, 16, 32, 64}, {8, 8, 16, 32}, {16, 32, 32, 64}};
                    int shape = (a0 >> 14) & 3, size = a1 >> 14;
                    if (shape > 2) continue;
                    int w = SW[shape][size], h = SH[shape][size];
                    int sx = a1 & 0x1FF, sy = a0 & 0xFF;
                    if (sx >= 240) sx -= 512;
                    if (sy >= 160) sy -= 256;
                    if (x < sx || x >= sx + w || y < sy || y >= sy + h) continue;
                    int lx = x - sx, ly = y - sy;
                    if (a1 & 0x1000) lx = w - 1 - lx;
                    if (a1 & 0x2000) ly = h - 1 - ly;
                    int tile = (a2 & 0x3FF) + ((ly / 8) * (w / 8) + lx / 8) * 2;
                    int idx = host_vram[0x10000 + tile * 32 + (ly & 7) * 8 + (lx & 7)];
                    if (!idx) continue;
                    int prio = (a2 >> 10) & 3;
                    if (prio <= bestPrio) {
                        // Keep the topmost (lowest OAM index) sprite: we iterate from 127 down.
                        if (bestLayer != 4) below = color;
                        bestPrio = prio; bestLayer = 4;
                        color = rd16(host_pal, 0x200 + (u32)idx * 2);
                        semi = (a0 & 0x0C00) == 0x0400;
                    }
                }
            uint8_t *o = img[y][x];
            rgb(color, o);
            if (semi) { uint8_t b[3]; rgb(below, b); for (int k = 0; k < 3; k++) o[k] = (uint8_t)((o[k] * 9 + b[k] * 7) / 16); }
            bool outside = !(dcnt & 0x2000) || !(x >= wx0 && x < wx1 && y >= wy0 && y < wy1);   // no window: the effect covers all
            int mode = (bld >> 6) & 3;
            if (outside && mode == 3 && (bld & (1 << bestLayer)))
                for (int k = 0; k < 3; k++) o[k] = (uint8_t)(o[k] - o[k] * bldy / 16);
        }
    char path[512];
    snprintf(path, sizeof path, "%s/%s.ppm", outDir, name);
    FILE *f = fopen(path, "wb");
    fprintf(f, "P6\n240 160\n255\n");
    fwrite(img, 1, sizeof img, f);
    fclose(f);
    printf("frame %ld: %s\n", hostFrame, path);
}

void host_vsync(void) {
    hostFrame++;
    u16 keys = (u16)(0x03FF & ~heldKeys);   // active-low
    if (releaseNext) { releaseNext = 0; }
    else if (waitFrames > 0) waitFrames--;
    else {
        while (scriptPos < scriptLen) {
            const char *t = script[scriptPos++];
            if (t[0] == 'w' && t[1] >= '0' && t[1] <= '9') { waitFrames = atoi(t + 1); break; }
            if (!strcmp(t, "+B")) { heldKeys |= KEY_B; continue; }
            if (!strcmp(t, "-B")) { heldKeys &= (u16)~KEY_B; continue; }
            if (!strncmp(t, "shot:", 5)) { render(t + 5); continue; }
            // Test-only state tweaks.
            if (!strncmp(t, "set:hearts=", 11)) { g.hearts = (int16_t)atoi(t + 11); panelDirty = true; continue; }
            if (!strncmp(t, "set:ice=", 8)) {   // set:ice=X,LEVEL (level 0 = clear)
                int ix = t[8] - '0', lv = t[10] - '0';
                g.water[ix] = lv ? (Tile){(uint16_t)(31000 + ix), K_ICEBERG, (uint8_t)lv} : (Tile){0, 0, 0};
                sync_display(); continue;
            }
            if (!strncmp(t, "set:frost=", 10)) {   // set:frost=X,LEVEL on the bottom row
                int fx = t[10] - '0', lv = t[12] - '0';
                g.board[BH - 1][fx].kind = K_FROST; g.board[BH - 1][fx].tier = (uint8_t)lv; sync_display(); continue;
            }
            if (!strcmp(t, "set:iceoffer")) { g.offered[1] = (Offer){P_PLACE, K_ICEBERG, 3}; perkDrawn = false; continue; }
            if (!strncmp(t, "set:moves=", 10)) { g.moves = (int16_t)atoi(t + 10); panelDirty = true; continue; }
            if (!strncmp(t, "set:day=", 8)) { g.day = (int16_t)atoi(t + 8); panelDirty = true; continue; }
            if (!strncmp(t, "set:event=", 10)) { g.event = (uint8_t)atoi(t + 10); g.eventWeek = 1; panelDirty = true; continue; }
            if (!strcmp(t, "set:l4")) {
                for (int k = 0; k < 4; k++) { g.board[BH - 1][k + 1].kind = (uint8_t)k; g.board[BH - 1][k + 1].tier = 4; }
                sync_display(); continue;
            }
            if (!strcmp(t, "set:offers")) {
                g.offered[0] = (Offer){P_PLACE, K_LANCER, 3};
                g.offered[1] = (Offer){P_NEW_DOOR, 0, 0};
                g.offered[2] = (Offer){P_HEARTS, 0, 7};
                g.nOffered = 3; perkDrawn = false; continue;
            }
            if (!strcmp(t, "set:boss")) {   // the Rat King half-way up column 3 (needs night), day 14 health
                g.nEnemies = 0; g.nPlan = 0; g.nextSpawn = 0;
                g.enemies[g.nEnemies++] = (Enemy){(int32_t)(3.5 * 65536), 42 * 256, 42 * 256, 950, E_BOSS, 3, 0, 0};
                panelDirty = true; continue;
            }
            if (!strncmp(t, "set:lane=", 9)) { g.bossLane = (uint8_t)atoi(t + 9); panelDirty = true; continue; }
            if (!strcmp(t, "set:quake")) { quake = 48; continue; }
            if (!strcmp(t, "set:endnight")) { g.nPlan = 0; g.nextSpawn = 0; g.nEnemies = 0; continue; }
            if (!strcmp(t, "set:over")) {   // a finished run with some stats
                g.miceBeaten = 1234; g.kingsBeaten = 3; g.merges = 187; g.bestCombo = 5; g.heartsLost = 23;
                g.day = 24; g.hearts = 0; g.phase = PH_OVER; continue;
            }
            if (!strcmp(t, "set:mice")) {   // tough mice in every column, spread over the board and the sea
                g.nEnemies = 0; g.nPlan = 0; g.nextSpawn = 0;
                for (int x = 0; x < BW; x++) {
                    Enemy *e = &g.enemies[g.nEnemies++];
                    *e = (Enemy){(int32_t)((4.5 + (x % 3) * 1.2) * 65536), 60 * 256, 60 * 256, (uint16_t)(900 + x), (uint8_t)(x % 3), (uint8_t)x, 0, 0};
                }
                continue;
            }
            if (!strcmp(t, "set:mixed")) {   // one row of each kind of cat, levels I-IV
                for (int x = 0; x < BW; x++) {
                    g.board[1][x].kind = K_SENTRY; g.board[1][x].tier = (uint8_t)(1 + x % 4);
                    g.board[2][x].kind = K_LANCER; g.board[2][x].tier = (uint8_t)(1 + (x + 1) % 4);
                    g.board[3][x].kind = K_LAUNCHER; g.board[3][x].tier = (uint8_t)(1 + (x + 2) % 4);
                }
                g.board[4][1].kind = K_FROST; g.board[4][1].tier = 2; g.board[4][5].kind = K_CACHE; g.board[4][5].tier = 3;
                sync_display(); continue;
            }
            if (!strcmp(t, "set:fortress")) {
                for (int x = 0; x < BW; x++) {
                    g.board[2][x].kind = K_LANCER; g.board[2][x].tier = (x % 2) ? 2 : 3;
                    g.board[4][x].kind = K_LAUNCHER; g.board[4][x].tier = (x % 2) ? 2 : 3;
                }
                sync_display();
                continue;
            }
            u16 k = 0;
            if (!strcmp(t, "A")) k = KEY_A; else if (!strcmp(t, "B")) k = KEY_B;
            else if (!strcmp(t, "U")) k = KEY_UP; else if (!strcmp(t, "D")) k = KEY_DOWN;
            else if (!strcmp(t, "L")) k = KEY_LEFT; else if (!strcmp(t, "R")) k = KEY_RIGHT;
            else if (!strcmp(t, "S")) k = KEY_START; else if (!strcmp(t, "E")) k = KEY_SELECT;
            else if (!strcmp(t, "RT")) k = KEY_R; else if (!strcmp(t, "LT")) k = KEY_L;
            keys = (u16)(0x03FF & ~(k | heldKeys));
            releaseNext = 1;
            break;
        }
        if (scriptPos >= scriptLen && waitFrames == 0 && !releaseNext) exit(0);
    }
    host_io[0x130] = (uint8_t)(keys & 0xFF);
    host_io[0x131] = (uint8_t)(keys >> 8);
}

int main(int argc, char **argv) {
    outDir = argv[1];
    script = argv + 2;
    scriptLen = argc - 2;
    host_io[0x130] = 0xFF; host_io[0x131] = 0x03;
    gba_main();
    return 0;
}
