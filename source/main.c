// Holdfast for Game Boy Advance.
// Screen 240x160: castle wall on top, tiles fall down, mice come up from the sea.
//   24-px cells, touching: 7 columns at x 32 + 24*col (the board is x 32-199)
//   wall row y 0-15, board rows at y 16 + 24*row (5 rows), then the shore ledge and the iceberg lane (y 136-159);
//   mice swim up from below the screen's bottom edge.
//   side panels: stats on the left (text columns 0-3), hints / mice left / Rat King health on the right (25-29).
//   text rows 0 and 19: a message bar (bottom by day, top at night or with the cursor in the sea).
#include "gba.h"
#include "game.h"
#include "assets.h"
#include "sfx.h"
#include "music.h"
#include <string.h>
#include <stddef.h>

// Tells emulators (and flash carts) this cartridge has 32KB battery SRAM.
__attribute__((used, aligned(4))) const char SAVE_TYPE_TAG[] = "SRAM_V113";

#define CELL 24
#define SCREEN_W 240
#define SCREEN_H 160
#define PITCH 24                // cells touch
#define BX 32                   // left edge of column 0
#define WALL_Y 0                // the wall row (24x16 slots)
#define WALL_H 16
#define BY 16                   // top of board row 0
#define ICE_Y (BY + PITCH * BH) // y 136: the iceberg lane, just below the ground's ledge
#define FIELD_X0 BX
#define FIELD_X1 (BX + PITCH * BW)   // 200
#define SCROLL_X 0
#define PANEL_L 0               // left panel: text columns 0-3
#define PANEL_R 25              // right panel: text columns 25-29

// ---- Names: cats defend the cattery from mice -------------------------------------

static const char *BASE_NAME = "cattery";
static const char *RAW_NAME[K_COUNT] = {"Yarn", "Catnip", "Feather", "Ice Cube", "Coin"};
static const char *BUILT_NAME[K_COUNT] = {"Tower Cat", "Gun Cat", "Archer Cat", "Ice Cat", "Chest"};
static const char *CHEST_NAME[MAX_TIER + 1] = {"", "Wooden Chest", "Iron Chest", "Silver Chest", "Gold Chest"};
static const char *ENEMY_NAME[E_COUNT] = {"Mouse", "Shrew", "Rat", "Rat King"};
static const char *BLOCK_NAME = "Iceberg Cat";   // lives in the sea under the board
static const char *WATER_NAME = "Sea";
static const char *WATER_THE = "the sea";
static const char *ROLE_SHORT[K_COUNT] = {"Area", "Row", "Column", "Slow", "Moves"};
static const char *PERK_TITLE[P_COUNT] = {"Long Days", "Fortify", "Quick Paws", "Piercing Shots", "Quick Draw",
                                          "Biting Frost", "Deep Pockets", "Reinforcements", "Open a Door", "Cut a Window",
                                          "Extra Choice", "Place a piece", "Hearts", "Deep Water"};
static const char *PERK_TEXT[P_COUNT] = {
    "+2 moves every day.", "+2 max hearts (up to 25) and heal fully.", "Tower Cats shoot 25% faster.",
    "Archer Cats hit every mouse in their lane.", "Archer Cats shoot 35% faster.", "Ice Cats also hurt mice.",
    "Chests give more moves.", "Two raw tiles become level II cats.",
    "Turns a wall into a door you can use.", "Turns a wall into a window to peek through.",
    "See 3 rewards after every boss, not 2.", "Goes on any cell, replacing that tile.",
    "Raises max hearts and heals that many.", "Icebergs slow mice 25% more."};
static const char *EVENT_NAME[EVT_COUNT] = {"", "Fog", "Heatwave", "Storm", "Cold Snap", "Full Moon", "Tailwind",
                                            "Bounty Week", "Swarm Season", "Iron Season", "Rat Mob", "Earthquake", "Festival"};
static const char *EVENT_SHORT[EVT_COUNT] = {"", "Fog", "Heat", "Rain", "Cold", "Moon", "Wind", "Rich", "Rush", "Iron", "Mob", "Jolt", "Fest"};   // fit the 4-wide margin
static const char *EVENT_TEXT[EVT_COUNT] = {"",
    "Tonight's mice are hidden, and Tower Cats shoot 20% slower.",
    "Mice move 25% faster and Ice Cats slow them less.",
    "Gun and Archer Cats shoot slower, but mice are 10% slower.",
    "Mice are 20% slower, but Tower Cats shoot a bit slower.",
    "40% more mice come each night.",
    "All your cats shoot 20% faster.",
    "Chests pay more and you get 1 extra move each day.",
    "Many more mice turn into fast Shrews.",
    "Many more mice turn into armored Rats.",
    "The Rat King won't come alone: a mob of mice comes with it.",
    "The board shuffles at every dawn.",
    "+20 moves today, but 40% more mice come each night."};
static const char *RIVAL_NAME[6] = {"Whiskers", "Mittens", "Biscuit", "Luna", "Pepper", "Socks"};
static const s16 RIVAL_DAY[6] = {34, 27, 21, 16, 11, 7};

// ---- Save data (battery SRAM) -----------------------------------------------

#define SAVE_MAGIC 0x48464C41u      // "HFLA": run stats and the Rat King's lane added at the end of Game
#define SAVE_MAGIC_V9 0x48464C39u   // "HFL9": same, without those fields; converted on load
#define SAVE_MAGIC_V8 0x48464C38u   // "HFL8": same board, smaller wave arrays; converted on load
// Older saves ("HFL3".."HFL7") had other board shapes: their settings and scores are kept, the run can't continue.
static bool old_save_magic(u32 m) { return m >= 0x48464C33u && m <= 0x48464C37u; }
enum { SEEN_WELCOME = 0, SEEN_DOOR = 1, SEEN_HEAL = 2, SEEN_FAMILY = 3, SEEN_ENEMY = 8, SEEN_MOVES = 12, SEEN_BLOCK = 13, COACH_EVENT = 32 };
#define SOUND_OFF_BIT 0x8000u   // stored in `seen` so older saves stay compatible
#define MUSIC_OFF_BIT 0x4000u   // likewise
#define KEEP_BITS (SOUND_OFF_BIT | MUSIC_OFF_BIT)   // settings that survive turning tips back on
typedef struct {
    u32 magic;
    u8 theme, tipsOff, firstMoveDone, hasGame;
    u16 seen;
    s16 runs[5];
    Game game;
    u32 check;
} SaveData;

// The HFL8 layout of Game (up to 72 mice out, 110 per night), kept only to convert old saves.
typedef struct {
    Tile board[BH][BW]; Tile next[BW]; uint8_t wall[BW];
    int16_t day, moves, hearts, maxHearts; uint8_t phase;
    Enemy enemies[72]; uint8_t nEnemies;
    Spawn plan[110]; uint8_t nPlan, nextSpawn;
    uint32_t nightFrames; int16_t cooldown[BH][BW]; uint8_t perks[P_TRACKED];
    Offer offered[3]; uint8_t nOffered; Tile pending; uint8_t event, eventWeek;
    int16_t nightDamage, lastDayMoves; uint32_t rng; uint16_t nextId, nextEnemyId; Tile water[BW];
} GameV8;
typedef struct {
    u32 magic;
    u8 theme, tipsOff, firstMoveDone, hasGame;
    u16 seen;
    s16 runs[5];
    GameV8 game;
    u32 check;
} SaveDataV8;

static EWRAM_BSS SaveData save;
static EWRAM_BSS Game g;

static u32 sum_bytes(const u8 *p, u32 n) {
    u32 sum = 0x1234;
    for (u32 i = 0; i < n; i++) sum = sum * 31 + p[i];
    return sum;
}
static u32 save_sum(const SaveData *s) { return sum_bytes((const u8 *)s, offsetof(SaveData, check)); }
static void save_write(void) {
    save.hasGame = g.phase != PH_OVER;
    if (save.hasGame) save.game = g;
    save.magic = SAVE_MAGIC;
    save.check = save_sum(&save);
    const u8 *p = (const u8 *)&save;
    for (u32 i = 0; i < sizeof save; i++) SRAM[i] = p[i];
}
static void save_read(void) {
    u8 *p = (u8 *)&save;
    for (u32 i = 0; i < sizeof save; i++) p[i] = SRAM[i];
    if (save.magic == SAVE_MAGIC_V9) {
        // HFL9's Game is this one minus the fields from miceBeaten on, and its checksum sat right after it.
        u32 oldLen = (u32)(offsetof(SaveData, game) + offsetof(Game, miceBeaten));
        u32 oldCheck;
        memcpy(&oldCheck, (const u8 *)&save + oldLen, 4);
        if (oldCheck != sum_bytes((const u8 *)&save, oldLen)) { memset(&save, 0, sizeof save); save.magic = SAVE_MAGIC; return; }
        memset((u8 *)&save.game + offsetof(Game, miceBeaten), 0, sizeof(Game) - offsetof(Game, miceBeaten));
        save.magic = SAVE_MAGIC;
        return;
    }
    if (save.magic == SAVE_MAGIC_V8) {
        static EWRAM_BSS SaveDataV8 old;
        u8 *q = (u8 *)&old;
        for (u32 i = 0; i < sizeof old; i++) q[i] = SRAM[i];
        if (old.check != sum_bytes((const u8 *)&old, offsetof(SaveDataV8, check))) { memset(&save, 0, sizeof save); save.magic = SAVE_MAGIC; return; }
        const GameV8 *o = &old.game;
        Game *n = &save.game;
        memset(n, 0, sizeof *n);
        memcpy(n->board, o->board, sizeof o->board); memcpy(n->next, o->next, sizeof o->next); memcpy(n->wall, o->wall, sizeof o->wall);
        n->day = o->day; n->moves = o->moves; n->hearts = o->hearts; n->maxHearts = o->maxHearts; n->phase = o->phase;
        memcpy(n->enemies, o->enemies, sizeof o->enemies); n->nEnemies = o->nEnemies;
        memcpy(n->plan, o->plan, sizeof o->plan); n->nPlan = o->nPlan; n->nextSpawn = o->nextSpawn;
        n->nightFrames = o->nightFrames; memcpy(n->cooldown, o->cooldown, sizeof o->cooldown); memcpy(n->perks, o->perks, sizeof o->perks);
        memcpy(n->offered, o->offered, sizeof o->offered); n->nOffered = o->nOffered; n->pending = o->pending;
        n->event = o->event; n->eventWeek = o->eventWeek; n->nightDamage = o->nightDamage; n->lastDayMoves = o->lastDayMoves;
        n->rng = o->rng; n->nextId = o->nextId; n->nextEnemyId = o->nextEnemyId; memcpy(n->water, o->water, sizeof o->water);
        save.theme = old.theme; save.tipsOff = old.tipsOff; save.firstMoveDone = old.firstMoveDone; save.hasGame = old.hasGame;
        save.seen = old.seen; memcpy(save.runs, old.runs, sizeof old.runs);
        save.magic = SAVE_MAGIC;
        return;
    }
    if (old_save_magic(save.magic)) {
        // The header (theme, tips, sound, scores) has the same layout in every version.
        save.hasGame = 0;
        memset(&save.game, 0, sizeof save.game);
        save.magic = SAVE_MAGIC;
    } else if (save.magic != SAVE_MAGIC || save.check != save_sum(&save)) {
        memset(&save, 0, sizeof save);
        save.magic = SAVE_MAGIC;
    }
}
static int rank_for(int day) {
    int better = 0;
    for (int i = 0; i < 6; i++) if (RIVAL_DAY[i] > day) better++;
    for (int i = 0; i < 5; i++) if (save.runs[i] > day) better++;
    return better + 1;
}
static void record_run(int day) {
    for (int i = 0; i < 5; i++) {
        if (day > save.runs[i]) {
            for (int j = 4; j > i; j--) save.runs[j] = save.runs[j - 1];
            save.runs[i] = (s16)day;
            return;
        }
    }
}

// ---- Input ------------------------------------------------------------------

static u16 keysNow, keysPrev, keysRep;
static u8 repTimer;
static u32 frameCount;

static void input_update(void) {
    keysPrev = keysNow;
    keysNow = (u16)(~REG_KEYINPUT & 0x03FF);
    u16 dirs = keysNow & (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT);
    u16 hit = keysNow & ~keysPrev;
    keysRep = hit;
    if (dirs && (dirs & keysPrev)) {
        if (++repTimer >= 16) { keysRep |= dirs; repTimer = 11; }
    } else repTimer = 0;
}
static bool pressed(u16 k) { return (keysNow & ~keysPrev & k) != 0; }
static bool repeated(u16 k) { return (keysRep & k) != 0; }

// ---- Text (BG0, 4bpp, palette bank 15) --------------------------------------
// Font sets: 0 white on clear, 1 ink on light box, 2 accent on clear, 3 red on clear.

enum { TS_WHITE, TS_BOX, TS_ACCENT, TS_RED };
#define SB_TEXT SCREENBLOCK(31)
#define SB_WALL SCREENBLOCK(30)
#define SB_BOARD SCREENBLOCK(29)
#define SB_BACK SCREENBLOCK(28)

static void font_init(void) {
    static const u8 fg[4] = {1, 6, 3, 4}, sh[4] = {2, 7, 2, 2}, bg[4] = {0, 5, 0, 0};
    volatile u16 *dst = CHARBLOCK(0);
    for (int set = 0; set < 4; set++)
        for (int gl = 0; gl < 96; gl++) {
            for (int y = 0; y < 8; y++) {
                u8 row = gl < 95 ? FONT_MASK[gl * 8 + y] : 0;
                u8 above = (gl < 95 && y > 0) ? FONT_MASK[gl * 8 + y - 1] : 0;
                u32 word = 0;
                for (int x = 0; x < 8; x++) {
                    bool on = row & (0x80 >> x);
                    bool shadow = (x > 0 && (row & (0x80 >> (x - 1)))) || (above & (0x80 >> x));
                    u32 v = on ? fg[set] : (shadow && set != TS_BOX ? sh[set] : bg[set]);
                    word |= v << (4 * x);
                }
                int t = set * 96 + gl;
                dst[t * 16 + y * 2] = (u16)(word & 0xFFFF);
                dst[t * 16 + y * 2 + 1] = (u16)(word >> 16);
            }
        }
}

static void text_colors(const ThemeAssets *th) {
    PAL_BG[240] = 0;
    PAL_BG[241] = 0x7FFF;                                 // white
    PAL_BG[242] = (u16)(5 | (4 << 5) | (8 << 10));         // ink
    PAL_BG[243] = th->accent;
    PAL_BG[244] = (u16)(31 | (8 << 5) | (8 << 10));        // red
    PAL_BG[245] = (u16)(30 | (29 << 5) | (26 << 10));      // box paper
    PAL_BG[246] = (u16)(5 | (4 << 5) | (8 << 10));         // box ink
    PAL_BG[247] = (u16)(20 | (19 << 5) | (18 << 10));      // box shadow
}

static void tput(int c, int r, char ch, int set) {
    if (c < 0 || c >= 30 || r < 0 || r >= 20) return;
    if (ch < 32 || ch > 126) ch = '?';
    SB_TEXT[r * 32 + c] = (u16)((set * 96 + (ch - 32)) | (15 << 12));
}
static int tprint(int c, int r, const char *s, int set) {
    int n = 0;
    while (s[n]) { tput(c + n, r, s[n], set); n++; }
    return n;
}
static void tcenter(int r, const char *s, int set) { tprint((30 - (int)strlen(s)) / 2, r, s, set); }
static void tclear(int c, int r, int w, int h) {
    for (int y = r; y < r + h; y++) for (int x = c; x < c + w; x++) if (x >= 0 && x < 30 && y >= 0 && y < 20) SB_TEXT[y * 32 + x] = 0;
}
static void tbox(int c, int r, int w, int h) {
    for (int y = r; y < r + h; y++) for (int x = c; x < c + w; x++) tput(x, y, ' ', TS_BOX);
}
// Word-wrapped text; `limit` chars shown (-1 = all). Returns rows used.
static int twrap(int c, int r, int w, int maxRows, const char *s, int set, int limit) {
    int row = 0, col = 0, shown = 0;
    const char *p = s;
    while (*p && row < maxRows) {
        if (*p == ' ') { p++; if (col > 0 && col < w) { if (limit < 0 || shown < limit) tput(c + col, r + row, ' ', set); col++; } shown++; continue; }
        if (*p == '\n') { p++; row++; col = 0; continue; }
        int len = 0;
        while (p[len] && p[len] != ' ' && p[len] != '\n') len++;
        if (col + len > w && col > 0) { row++; col = 0; if (row >= maxRows) break; }
        for (int i = 0; i < len; i++) {
            if (limit >= 0 && shown >= limit) return row + 1;
            if (col >= w) { row++; col = 0; if (row >= maxRows) return row; }
            tput(c + col, r + row, p[i], set);
            col++; shown++;
        }
        p += len;
    }
    return row + (col > 0 ? 1 : 0);
}

// Tiny string builder.
static char sbuf[256];
static int slen;
static void sb_reset(void) { slen = 0; sbuf[0] = 0; }
static void sb_add(const char *s) { while (*s && slen < 254) sbuf[slen++] = *s++; sbuf[slen] = 0; }
static void sb_num(int v) {
    char tmp[12]; int n = 0;
    if (v < 0) { sb_add("-"); v = -v; }
    do { tmp[n++] = (char)('0' + v % 10); v /= 10; } while (v && n < 11);
    while (n) { char c[2] = {tmp[--n], 0}; sb_add(c); }
}
static const char *roman(int tier) { return tier == 1 ? "I" : tier == 2 ? "II" : tier == 3 ? "III" : "IV"; }
static void sb_hearts(int halves) { sb_num(halves / 2); if (halves & 1) sb_add(".5"); }

// ---- Graphics ---------------------------------------------------------------

static const ThemeAssets *TH;

static void load_theme(int t) {
    TH = &THEMES[t];
    for (int i = 0; i < 256; i++) { PAL_BG[i] = TH->pal[i]; PAL_OBJ[i] = TH->pal[i]; }
    text_colors(TH);
    volatile u16 *cb = CHARBLOCK(2);
    for (int i = 0; i < 32; i++) cb[i] = 0;                              // tile 0: transparent
    copy16(cb + 32, TH->bg, TH->bgBytes);
    copy16(OBJ_TILES, TH->obj, TH->objBytes);
}

// BG maps: images are placed by screen position (the map is scrolled by SCROLL_X).
static void put_tiles(volatile u16 *sb, int sx, int sy, int first, int w, int h) {
    int c = (sx + SCROLL_X) / 8, r = sy / 8;
    for (int ty = 0; ty < h; ty++)
        for (int tx = 0; tx < w; tx++) sb[(r + ty) * 32 + c + tx] = (u16)(first ? first + ty * w + tx : 0);
}
static void put16(volatile u16 *sb, int sx, int sy, int tile0) { put_tiles(sb, sx, sy, tile0, 2, 2); }
// A 24x24 cell image (or nothing, img < 0) on BG2 at screen position (sx, sy); everything sits on the 8-px grid.
static void put_cell(int sx, int sy, int img) { put_tiles(SB_BOARD, sx, sy, img < 0 ? 0 : BGT_CELL(img), 3, 3); }
static void fill_map(volatile u16 *sb, int tile) { for (int i = 0; i < 32 * 32; i++) sb[i] = (u16)tile; }
static void clear_map(volatile u16 *sb) { fill_map(sb, 0); }

static int img_of(Tile t) { return t.tier == 0 ? t.kind : CI_BUILT(t.kind, t.tier); }   // board pieces (not icebergs)

// OAM shadow, rebuilt every frame.
static u16 oamShadow[128 * 4];
static int oamCount;
enum { SZ8, SZ16, SZ32, SZ16x8, SZ8x16, SZ32x8, SZ32x16 };
enum { FLIP_H = 0x1000, FLIP_V = 0x2000 };
// Screen shake: the play field (board, sea and its sprites) is displaced by (sprDX, sprDY) this frame.
static int sprDX, sprDY;
static void objf(int x, int y, int sz, int tile, int prio, bool semi, int flip) {
    static const u8 SHAPE[7] = {0, 0, 0, 1, 2, 1, 1}, SIZE[7] = {0, 1, 2, 0, 0, 1, 2};
    x += sprDX; y += sprDY;
    if (oamCount >= 128 || x <= -32 || x >= 240 || y <= -32 || y >= 160) return;
    u16 *o = &oamShadow[oamCount++ * 4];
    o[0] = (u16)((y & 0xFF) | 0x2000 | (semi ? 0x0400 : 0) | (SHAPE[sz] << 14));
    o[1] = (u16)((x & 0x1FF) | (SIZE[sz] << 14) | flip);
    o[2] = (u16)(tile | (prio << 10));
}
static void obj(int x, int y, int sz, int tile, int prio, bool semi) { objf(x, y, sz, tile, prio, semi, 0); }
// A board piece (or iceberg) as a 24x24 sprite: four hardware sprites (16x16, 8x16, 16x8, 8x8).
// `topOnly` draws just the top 24x16 (a waiting tile peeking through a window in the 16-px wall).
static void obj_piece_ex(int x, int y, Tile t, int prio, bool semi, bool topOnly) {
    if (!t.id) return;
    int base = OT_24(t.kind == K_ICEBERG ? CI_ICEBERG(t.tier ? t.tier : 1) : img_of(t));
    obj(x, y, SZ16, base, prio, semi);
    obj(x + 16, y, SZ8x16, base + 8, prio, semi);
    if (topOnly) return;
    obj(x, y + 16, SZ16x8, base + 12, prio, semi);
    obj(x + 16, y + 16, SZ8, base + 16, prio, semi);
}
static void obj_piece(int x, int y, Tile t, int prio, bool semi) { obj_piece_ex(x, y, t, prio, semi, false); }
// Cursor: one corner image, flipped for the other three.
static void cursor_box(int x, int y, int w, int h) {
    int c = OT_8(O8_CORNER);
    objf(x, y, SZ8, c, 0, false, 0);
    objf(x + w - 8, y, SZ8, c, 0, false, FLIP_H);
    objf(x, y + h - 8, SZ8, c, 0, false, FLIP_V);
    objf(x + w - 8, y + h - 8, SZ8, c, 0, false, FLIP_H | FLIP_V);
}
static void oam_flush(void) {
    for (int i = oamCount; i < 128; i++) { oamShadow[i * 4] = 0x0200; oamShadow[i * 4 + 1] = 0; oamShadow[i * 4 + 2] = 0; }
    for (int i = 0; i < 128 * 4; i++) OAM[i] = oamShadow[i];
}

// Spotlight: darken everything outside a rectangle (pixels, right/bottom exclusive).
static void spotlight(int x0, int y0, int x1, int y1) {
    REG_WIN0H = (u16)((x0 << 8) | x1);
    REG_WIN0V = (u16)((y0 << 8) | y1);
    REG_WININ = 0x001F;            // inside: all layers, no effect
    REG_WINOUT = 0x003F;           // outside: all layers + effect
    REG_BLDCNT = (u16)(0x00CE | (0x3E << 8));   // darken BG1-3 + OBJ; alpha target2 for glass
    REG_BLDY = 9;
    REG_DISPCNT |= DCNT_WIN0;
}
static void spotlight_off(void) {
    REG_DISPCNT &= (u16)~DCNT_WIN0;
    REG_BLDCNT = (u16)(0x3E << 8);
    REG_BLDALPHA = (u16)(9 | (7 << 8));
}

// ---- Board display & animation ----------------------------------------------

static EWRAM_BSS Tile disp[BH][BW];
static EWRAM_BSS Tile dispNext[BW];
static EWRAM_BSS EventLog elog;
static EWRAM_BSS CombatLog clog;

static EWRAM_BSS Tile dispWater[BW];
static Tile *disp_at(int x, int y) { return y == WALL_ROW ? &dispNext[x] : y == WATER_ROW ? &dispWater[x] : &disp[y][x]; }
// Screen position of a cell given in the rules' terms (lane, depth).
static int px(int col, int row) { (void)row; return BX + PITCH * col; }
static int py(int col, int row) { (void)col; return row == WALL_ROW ? WALL_Y : BY + PITCH * row; }   // WATER_ROW -> ICE_Y
static int cw(int row) { (void)row; return CELL; }
static int ch(int row) { return row == WALL_ROW ? WALL_H : CELL; }
// Screen y of the middle of a mouse at row position y (Q16): the middle of row r is py(r) + 12, i.e. y = r + 0.5.
static int depth_py(int32_t y) { return BY + (int)((y * PITCH) >> 16); }

static void draw_wall(void) {
    for (int x = 0; x < BW; x++) put_tiles(SB_BOARD, px(x, WALL_ROW), WALL_Y, BGT_WALL(g.wall[x]), 3, 2);
}
static void draw_cell(int x, int y) {
    if (y == WATER_ROW) put_cell(px(x, y), ICE_Y, dispWater[x].id ? CI_ICEBERG(dispWater[x].tier ? dispWater[x].tier : 1) : -1);
    else if (y >= 0 && y < BH) put_cell(px(x, y), py(x, y), disp[y][x].id ? img_of(disp[y][x]) : -1);
}
static void draw_board(void) {
    for (int y = 0; y < BH; y++) for (int x = 0; x < BW; x++) draw_cell(x, y);
    for (int x = 0; x < BW; x++) draw_cell(x, WATER_ROW);
}
// BG3: dark side panels; stone behind the wall, a checkered rug under the board, then under each column the rug's
// edge drops down a little earth cliff into the sea (the ground is higher than the water). Sea to the screen edges.
static void draw_play_background(void) {
    fill_map(SB_BACK, BGT_SOLID(SOLID_BACKING));
    for (int x = FIELD_X0; x < FIELD_X1; x += 8)   // 16x16 texture, one 8-px column at a time (21 columns)
        for (int ty = 0; ty < 2; ty++) SB_BACK[(WALL_Y / 8 + ty) * 32 + x / 8] = (u16)(BGT_TEX(TEX_STONE) + ty * 2 + (x / 8 & 1));
    for (int y = ICE_Y; y < 168; y += 16)
        for (int x = 0; x < 256; x += 16) put16(SB_BACK, x, y, BGT_TEX(TEX_SEA));   // full map width: the screen can shake
    for (int r = 0; r < BH; r++)
        for (int c = 0; c < BW; c++) put_tiles(SB_BACK, px(c, r), py(c, r), BGT_RUG((r + c) & 1), 3, 3);
    for (int c = 0; c < BW; c++) put_tiles(SB_BACK, px(c, 0), ICE_Y, BGT_SHORE, 3, 2);
}
static void sync_display(void) {
    memcpy(disp, g.board, sizeof disp);
    memcpy(dispNext, g.next, sizeof dispNext);
    memcpy(dispWater, g.water, sizeof dispWater);
    draw_board();
}

enum { FX_SPARK, FX_FLASH, FX_POOF, FX_BURST };
static void add_fx_later(int type, int x, int y, int dur, int delay);
typedef struct { Tile tile; s16 x0, y0, x1, y1; u8 delay, dur, ease, done; s8 fromX, fromY; } Mover;   // from: board cell it lifts off (-1: none)
#define MAXMV 64
static EWRAM_BSS Mover movers[MAXMV];
static EWRAM_BSS struct { s8 x, y; Tile t; } writes[MAXMV];
static int nMovers, nWrites, phaseLen, phaseT, evPos;
static bool animating;
static char msg[32];
static int msgTimer;
static bool panelDirty = true;

static void say(const char *s) { strncpy(msg, s, sizeof msg - 1); msg[sizeof msg - 1] = 0; msgTimer = 150; panelDirty = true; }

static void add_mover(Tile t, int x0, int y0, int x1, int y1, int delay, int dur, int ease) {
    if (nMovers >= MAXMV || !t.id) return;
    movers[nMovers++] = (Mover){t, (s16)x0, (s16)y0, (s16)x1, (s16)y1, (u8)delay, (u8)dur, (u8)ease, 0, -1, -1};
}
static void add_write(int x, int y, Tile t) {
    if (nWrites >= MAXMV) return;
    writes[nWrites].x = (s8)x; writes[nWrites].y = (s8)y; writes[nWrites].t = t; nWrites++;
}

// Build the next animation phase from the event log. Returns false when the log is done.
static bool next_phase(void) {
    nMovers = nWrites = 0;
    phaseT = 0;
    phaseLen = 0;
    while (evPos < elog.n) {
        Event *e = &elog.e[evPos];
        switch (e->type) {
        case EV_SWAP: {
            Tile ta = *disp_at(e->ax, e->ay), tb = *disp_at(e->bx, e->by);
            disp_at(e->ax, e->ay)->id = 0;
            disp_at(e->bx, e->by)->id = 0;
            add_mover(ta, px(e->ax, e->ay), py(e->ax, e->ay), px(e->bx, e->by), py(e->bx, e->by), 0, 14, 0);
            add_mover(tb, px(e->bx, e->by), py(e->bx, e->by), px(e->ax, e->ay), py(e->ax, e->ay), 0, 14, 0);
            add_write(e->bx, e->by, ta);
            add_write(e->ax, e->ay, tb);
            phaseLen = 15;
            evPos++;
            draw_board();
            return true;
        }
        case EV_REMOVE: {
            sfx_play(e->value == 1 ? SFX_HEAL : e->value == 2 ? SFX_CACHE : SFX_MENU);
            Tile t = *disp_at(e->ax, e->ay);
            disp_at(e->ax, e->ay)->id = 0;
            int tx = px(e->ax, e->ay), ty = py(e->ax, e->ay);
            int ease = 0, dur = 12;
            if (e->value == 1) tx = px(e->ax, WALL_ROW);   // into the wall: heal
            else if (e->value == 0) {
                // Tossed off the map: it flies the way it was pushed (bx/by = step) until it leaves the screen.
                if (e->bx < 0) tx = -CELL - 8;
                else if (e->bx > 0) tx = SCREEN_W + 8;
                else ty = SCREEN_H + 8;
                ease = 2; dur = 16;
            }
            add_mover(t, px(e->ax, e->ay), py(e->ax, e->ay), tx, ty, 0, dur, ease);
            if (e->value == 2) add_fx_later(FX_BURST, px(e->ax, e->ay) + CELL / 2, py(e->ax, e->ay) + CELL / 2, 14, 0);   // chest opened
            if (e->value == 1) add_fx_later(FX_BURST, tx + CELL / 2, WALL_Y + WALL_H / 2, 12, 12);                         // into the wall
            if (e->value == 1) say("+1 heart!");
            phaseLen = 13;
            evPos++;
            draw_board();
            return true;
        }
        case EV_CONSUME:
        case EV_MERGE: {
            int snd = SFX_MATCH;
            while (evPos < elog.n && (elog.e[evPos].type == EV_CONSUME || elog.e[evPos].type == EV_MERGE || elog.e[evPos].type == EV_BONUS)) {
                Event *m = &elog.e[evPos++];
                if (m->type == EV_CONSUME) {
                    Tile t = *disp_at(m->ax, m->ay);
                    disp_at(m->ax, m->ay)->id = 0;
                    add_mover(t, px(m->ax, m->ay), py(m->ax, m->ay), px(m->bx, m->by), py(m->bx, m->by), 0, 14, 0);
                } else if (m->type == EV_MERGE) {
                    add_write(m->ax, m->ay, m->tile);
                    add_fx_later(FX_BURST, px(m->ax, m->ay) + CELL / 2, py(m->ax, m->ay) + CELL / 2, 14, 12);   // as the tiles arrive
                    if (m->tile.tier >= 2) snd = SFX_UPGRADE;
                    else if (m->tile.kind != K_CACHE && snd != SFX_UPGRADE) snd = SFX_BUILD;
                    if (m->tile.kind == K_CACHE) { sb_reset(); sb_add(CHEST_NAME[m->tile.tier]); sb_add("!"); say(sbuf); }
                    else if (m->tile.tier == 1 && m->tile.kind < K_COUNT) { sb_reset(); sb_add(BUILT_NAME[m->tile.kind]); sb_add("!"); say(sbuf); }
                } else {
                    sb_reset(); sb_add("+"); sb_num(m->value); sb_add(m->value == 1 ? " move" : " moves"); say(sbuf);
                }
            }
            phaseLen = 16;
            draw_board();
            sfx_play(snd);
            return true;
        }
        case EV_FALL: {
            int longest = 0;
            while (evPos < elog.n && elog.e[evPos].type == EV_FALL) {
                Event *f = &elog.e[evPos++];
                int fromY = f->ay < 0 ? WALL_ROW : f->ay;
                int delay = f->ay < -1 ? (-f->ay - 1) * 5 : 0;
                if (f->ay >= 0) disp[f->ay][f->ax].id = 0;
                else if (f->ay == -1) dispNext[f->ax].id = 0;
                int dur = 6 + 3 * (f->by - fromY);
                add_mover(f->tile, px(f->ax, fromY), py(f->ax, fromY), px(f->bx, f->by), py(f->bx, f->by), delay, dur, 1);
                add_write(f->bx, f->by, f->tile);
                if (delay + dur > longest) longest = delay + dur;
            }
            phaseLen = longest + 1;
            draw_board();
            return true;
        }
        case EV_BONUS:
            sfx_play(SFX_BONUS);
            sb_reset();
            if (e->tile.kind == 1) { sb_add("Combo! +"); sb_num(e->value); }
            else { sb_add("+"); sb_num(e->value); sb_add(e->value == 1 ? " move" : " moves"); }
            say(sbuf);
            evPos++;
            break;
        case EV_HEAL:
            evPos++;
            break;
        case EV_UPGRADED:
            *disp_at(e->ax, e->ay) = e->tile;
            evPos++;
            draw_board();
            phaseLen = 10;
            return true;
        case EV_WALL:
            sfx_play(SFX_UPGRADE);
            draw_wall();
            evPos++;
            phaseLen = 20;
            say("The wall changed!");
            return true;
        default:
            evPos++;
            break;
        }
    }
    return false;
}

static void start_animation(void) {
    evPos = 0;
    animating = true;
    if (!next_phase()) { animating = false; sync_display(); }
}

static void finish_phase(void) {
    for (int i = 0; i < nWrites; i++) *disp_at(writes[i].x, writes[i].y) = writes[i].t;
    // Wall slots show whatever is waiting now.
    for (int x = 0; x < BW; x++) if (!dispNext[x].id) dispNext[x] = g.next[x];
    draw_board();
    nMovers = nWrites = 0;
}

static void update_animation(void) {
    if (!animating) return;
    phaseT++;
    if (phaseT >= phaseLen) {
        finish_phase();
        if (!next_phase()) { animating = false; sync_display(); panelDirty = true; }
    }
}

// Tiles in flight are sprites (a 24-px tile takes 4). To stay under the 128-sprite limit, a tile still
// waiting inside the wall isn't drawn yet, and a tile that has landed goes straight onto the board.
static void draw_movers(void) {
    for (int i = 0; i < nMovers; i++) {
        Mover *m = &movers[i];
        if (m->done) continue;
        int t = phaseT - m->delay;
        if (t < 0) continue;
        if (t == 0 && m->fromX >= 0 && disp[m->fromY][m->fromX].id == m->tile.id) {   // lifts off its old cell
            disp[m->fromY][m->fromX].id = 0;
            draw_cell(m->fromX, m->fromY);
        }
        if (t >= m->dur) {
            m->done = 1;
            for (int k = 0; k < nWrites; k++)
                if (writes[k].t.id == m->tile.id) { *disp_at(writes[k].x, writes[k].y) = writes[k].t; draw_cell(writes[k].x, writes[k].y); }
            continue;
        }
        if (m->ease == 2) {   // tossed: speeds up as it flies off the screen
            obj_piece(m->x0 + (m->x1 - m->x0) * t * t / (m->dur * m->dur), m->y0 + (m->y1 - m->y0) * t * t / (m->dur * m->dur), m->tile, 1, false);
            continue;
        }
        if (m->ease && m->dur >= 10) {   // falling: speed up, then a little bounce on landing
            static const s8 BOUNCE[4] = {3, 4, 2, 1};
            int fall = m->dur - 4;
            if (t < fall) obj_piece(m->x0 + (m->x1 - m->x0) * t * t / (fall * fall), m->y0 + (m->y1 - m->y0) * t * t / (fall * fall), m->tile, 1, false);
            else obj_piece(m->x1, m->y1 - BOUNCE[t - fall], m->tile, 1, false);
            continue;
        }
        int num = m->ease ? t * t : t, den = m->ease ? m->dur * m->dur : m->dur;
        obj_piece(m->x0 + (m->x1 - m->x0) * num / den, m->y0 + (m->y1 - m->y0) * num / den, m->tile, 1, false);
    }
}

// ---- Coach (first-launch tips told by the guide) ------------------------------

typedef struct { u8 id; s8 x, y; } CoachItem;
static CoachItem coachQ[20];
static int nCoach, coachChars, coachActive = -1;
static CoachItem coachCur;
static char coachTitle[40], coachText[200];
static bool tookDamage;

static bool seen(int bit) { return save.seen & (1u << bit); }
static void coach_once(int bit, int x, int y) {
    if (save.tipsOff || seen(bit) || nCoach >= 20) return;
    save.seen |= (u16)(1u << bit);
    coachQ[nCoach++] = (CoachItem){(u8)bit, (s8)x, (s8)y};
}
// Event announcements always show, even with tips off.
static void coach_force(int id) {
    if (nCoach >= 20) return;
    coachQ[nCoach++] = (CoachItem){(u8)id, 0, 0};
}
static void coach_enemy_tips(void) {
    bool has[E_COUNT] = {false};
    for (int i = 0; i < g.nPlan; i++) has[g.plan[i].type] = true;
    for (int t = 0; t < E_COUNT; t++) if (has[t]) coach_once(SEEN_ENEMY + t, 0, 0);
    // Icebergs get their own tip the first time one is in the water.
    for (int x = 0; x < BW; x++)
        if (g.water[x].id) { coach_once(SEEN_BLOCK, x, WATER_ROW); return; }
}

static void coach_build(void) {
    int id = coachCur.id;
    char *T = coachTitle;
    sb_reset();
    if (id == SEEN_WELCOME) {
        strcpy(T, "Defend the ");
        strcat(T, BASE_NAME); strcat(T, "!");
        sb_add("A picks a tile, a direction swaps it. Match 3 to build a defender. Push a tile off an edge to toss it.");
    } else if (id == SEEN_DOOR) {
        strcpy(T, "Doors and windows");
        sb_add("Top wall: the next tile for each column. Windows show it. Doors let you use it: A, then DOWN. Door hits x2.");
    } else if (id >= COACH_EVENT) {
        int e = id - COACH_EVENT;
        strcpy(T, "This week: "); strcat(T, EVENT_NAME[e]);
        if (e == EVT_BOUNTY) { sb_add("Chests pay "); sb_num(game_bounty_pct(&g)); sb_add("% more and you get 1 extra move each day."); }
        else sb_add(EVENT_TEXT[e]);
        sb_add(" Lasts until the boss on day ");
        sb_num((g.day + WEEK - 1) / WEEK * WEEK); sb_add(" is beaten.");
    } else if (id == SEEN_BLOCK) {
        strcpy(T, BLOCK_NAME); strcat(T, "s in "); strcat(T, WATER_THE);
        sb_add("They slow mice. Move them LEFT/RIGHT; match 3 to level up. Push an ");
        sb_add(BUILT_NAME[K_FROST]); sb_add(" DOWN into the water to make one.");
    } else if (id == SEEN_MOVES) {
        strcpy(T, "Moves each day");
        sb_add("Defend well, get more moves: 10 after a perfect night, 9 if you lose 1 heart, 8 for 2, otherwise 7.");
    } else if (id == SEEN_HEAL) {
        strcpy(T, "Patch it up");
        sb_add("Pick a "); sb_add(RAW_NAME[K_SENTRY]); sb_add(" in the top row and press UP for +1 heart, even past your max (up to 25). It costs a move.");
    } else if (id >= SEEN_FAMILY && id < SEEN_FAMILY + K_COUNT) {
        int k = id - SEEN_FAMILY;
        strcpy(T, BUILT_NAME[k]); strcat(T, " - "); strcat(T, ROLE_SHORT[k]);
        static const char *TXT[K_COUNT] = {
            "Hits any mouse on it or in the 8 cells around it. Higher levels shoot faster.",
            "Fires left and right along its whole row.",
            "Shoots down its whole column and out over the water. Line it up with the mice.",
            "Mice walking over it slow down. Pair it with shooters.",
            "Press A twice to open it for moves. Merge 3 chests to upgrade: a Silver Chest gives 50!"};
        sb_add(TXT[k]);
    } else {
        int e = id - SEEN_ENEMY;
        strcpy(T, "New enemy: "); strcat(T, ENEMY_NAME[e]);
        static const char *TXT[E_COUNT] = {
            "At night they swim up the columns marked at the bottom. Each one that reaches the wall costs 1 heart.",
            "Twice as fast as a Mouse and just as tough. Each one that gets through costs half a heart.",
            "Armored: takes 4 Tower Cat hits, or 2 from any other cat. Costs 1.5 hearts if it gets through.",
            "Every 7th night, alone and slow. Killed or at the wall, it bursts into many mice. Beat it for a reward."};
        sb_add(TXT[e]);
    }
    strcpy(coachText, sbuf);
}

static bool coach_at_top(void);
static void coach_show_next(void) {
    if (nCoach == 0) { coachActive = -1; spotlight_off(); panelDirty = true; return; }
    coachCur = coachQ[0];
    for (int i = 1; i < nCoach; i++) coachQ[i - 1] = coachQ[i];
    nCoach--;
    coachActive = 1;
    coachChars = 0;
    coach_build();
    int id = coachCur.id;
    if (id == SEEN_DOOR) {
        spotlight(px(coachCur.x, 0), WALL_Y, px(coachCur.x, 0) + CELL, WALL_Y + WALL_H);
    } else if (id >= SEEN_FAMILY && id < SEEN_FAMILY + K_COUNT && coachCur.y >= 0) {
        int8_t xs[49], ys[49];
        int n = game_range(&g, coachCur.x, coachCur.y, xs, ys);
        int x0 = 999, y0 = 999, x1 = 0, y1 = 0;
        for (int i = 0; i < n; i++) {
            int sx = px(xs[i], ys[i]), sy = py(xs[i], ys[i]);
            if (sx < x0) x0 = sx;
            if (sy < y0) y0 = sy;
            if (sx + cw(ys[i]) > x1) x1 = sx + cw(ys[i]);
            if (sy + ch(ys[i]) > y1) y1 = sy + ch(ys[i]);
        }
        if (n) spotlight(x0, y0, x1, y1); else spotlight_off();
    } else if (id == SEEN_BLOCK) {
        spotlight(px(coachCur.x, coachCur.y), py(coachCur.x, coachCur.y), px(coachCur.x, coachCur.y) + CELL, py(coachCur.x, coachCur.y) + CELL);
    } else if (id >= SEEN_ENEMY && id < SEEN_MOVES) {
        spotlight(FIELD_X0, ICE_Y, FIELD_X1, 160);
    } else {
        spotlight_off();
    }
    tclear(0, 0, 30, 20);
    panelDirty = true;
}
static bool coach_at_top(void) {
    int id = coachCur.id;
    if (id >= SEEN_ENEMY && id < SEEN_MOVES) return true;
    if (id >= SEEN_FAMILY && id < SEEN_FAMILY + K_COUNT) return coachCur.y >= 2;
    if (id == SEEN_BLOCK) return true;
    return false;
}
static void coach_draw(void) {
    int r0 = coach_at_top() ? 0 : 12;
    tbox(0, r0, 30, 8);
    twrap(6, r0 + 1, 23, 1, coachTitle, TS_BOX, -1);
    twrap(6, r0 + 2, 23, 5, coachText, TS_BOX, coachChars);
    if (coachChars >= (int)strlen(coachText)) tprint(6, r0 + 7, "A: next  SELECT: no tips", TS_BOX);
    bool talking = coachChars < (int)strlen(coachText) && (frameCount / 5) % 2;
    int bob = (frameCount / 20) % 2;
    obj(4, r0 * 8 + 10 + bob, SZ32, OT_32(talking ? O32_GUIDE_TALK : O32_GUIDE), 0, false);
}
static void coach_update(void) {
    int len = (int)strlen(coachText);
    if (coachChars < len) {
        coachChars++;
        if (coachChars % 4 == 0 && coachText[coachChars - 1] != ' ') sfx_play(SFX_TALK);
    }
    if (pressed(KEY_SELECT)) {
        save.tipsOff = 1;
        nCoach = 0;
        save_write();
        coach_show_next();
        return;
    }
    if (pressed(KEY_A | KEY_B)) {
        if (coachChars < len) coachChars = len;
        else { sfx_play(SFX_MENU); coach_show_next(); }
    }
}

// ---- Play screen --------------------------------------------------------------

enum { ST_TITLE, ST_PLAY };
static int state = ST_TITLE;
static int cx = 3, cy = 3;
static bool grabbed, paused, confirmEnd;
static int lastEvent;   // to announce a weekly event when it starts
// Undo: one step back, restoring the full game state (so it can't be used to reroll new tiles).
static EWRAM_BSS Game undoGame;
static bool canUndo, undoSimple;
static int undoCx, undoCy;
static Event undoSwap;
#ifdef STRESS
static u32 cycles(void);
static u32 stressStepCyc;   // cycles spent in the night rules this frame
#endif
static void cat_anim_reset(void);
static int idleFrames, autoNight, speed = 1, perkSel, shake, quake, cursorRest;   // shake: wall hit; quake: Rat King burst
static int hintDir = -1;
// While B is held: merge partners of the tile under the cursor, and where a cat shoots.
static bool rangeView, inspecting;
static int rangeX, rangeY;

// Projectiles in flight: each flies from the cat to the mouse it hit, following the mouse as it walks.
#define MAX_SHOTS 24
typedef struct { s16 x0, y0, x1, y1, px, py; u16 enemyId; u8 kind, t, dur, active; } Shot;
static Shot shots[MAX_SHOTS];
// Little effects: sparks where shots land, muzzle flashes, puffs of smoke for beaten mice.
// Bursts: four sparkles flying out of a cell where tiles merged or a chest opened.
#define MAX_FX 24
typedef struct { s16 x, y, t; u8 type, dur; } Fx;   // t < 0: waiting to start
static Fx fx[MAX_FX];
static void add_fx_later(int type, int x, int y, int dur, int delay) {
    for (int i = 0; i < MAX_FX; i++)
        if (!fx[i].dur) { fx[i] = (Fx){(s16)x, (s16)y, (s16)-delay, (u8)type, (u8)dur}; return; }
}
static void add_fx(int type, int x, int y, int dur) { add_fx_later(type, x, y, dur, 0); }

static void notice_builds(void) {
    for (int i = 0; i < elog.n; i++) {
        Event *e = &elog.e[i];
        if (e->type != EV_MERGE || e->tile.tier != 1) continue;
        int fx = -1, fy = -1;
        for (int y = 0; y < BH; y++) for (int x = 0; x < BW; x++) if (g.board[y][x].id == e->tile.id) { fx = x; fy = y; }
        coach_once(SEEN_FAMILY + e->tile.kind, fx, fy);
    }
}

static void start_game(bool fresh) {
    if (fresh) {
        game_new(&g, (u32)frameCount * 2654435761u ^ (u32)keysNow ^ 0xA5A5u);
    } else {
        g = save.game;
        // Saves from before the lane was stored: take the King's lane from tonight's plan.
        if (!g.bossLane) for (int i = 0; i < g.nPlan; i++) if (g.plan[i].type == E_BOSS) g.bossLane = (u8)(g.plan[i].col + 1);
    }
    state = ST_PLAY;
    cat_anim_reset();
    grabbed = paused = confirmEnd = false;
    canUndo = false;
    cx = 3; cy = 3; speed = 1; idleFrames = 0; autoNight = 0; hintDir = -1;
    tookDamage = false;
    nCoach = 0; coachActive = -1;
    lastEvent = fresh ? EVT_NONE : g.event;   // a continued game doesn't re-announce its event
    clear_map(SB_TEXT); clear_map(SB_BOARD); clear_map(SB_WALL);
    draw_play_background();
    draw_wall();
    sync_display();
    spotlight_off();
    memset(shots, 0, sizeof shots);
    memset(fx, 0, sizeof fx);
    if (fresh) {
        // Opening animation: tiles drop out of the wall, bottom row first.
        nMovers = nWrites = 0;
        for (int y = 0; y < BH; y++)
            for (int x = 0; x < BW; x++) {
                int delay = (BH - 1 - y) * 6 + x * 2;
                add_mover(g.board[y][x], px(x, y), py(x, WALL_ROW), px(x, y), py(x, y), delay, 8 + 3 * y, 1);
                add_write(x, y, g.board[y][x]);
                disp[y][x].id = 0;
            }
        draw_board();
        phaseT = 0; phaseLen = (BH - 1) * 6 + (BW - 1) * 2 + 8 + 3 * (BH - 1) + 2;
        evPos = 0; elog.n = 0;
        animating = true;
    }
    coach_once(SEEN_WELCOME, 0, 0);
    for (int x = 0; x < BW; x++) if (g.wall[x] == W_DOOR) { coach_once(SEEN_DOOR, x, WALL_ROW); break; }
    coach_enemy_tips();
    save_write();
    panelDirty = true;
}

// One line (max 30 characters) about whatever is under the cursor.
static void describe_cursor(void) {
    sb_reset();
    if (cy == WALL_ROW) {
        Tile n = g.next[cx];
        const char *name = n.tier ? BUILT_NAME[n.kind] : RAW_NAME[n.kind];
        if (g.wall[cx] == W_WALL) sb_add("Wall: next tile is hidden");
        else if (g.wall[cx] == W_WINDOW) { sb_add("Window: "); sb_add(name); sb_add(" is next"); }
        else { sb_add("Door: "); sb_add(name); sb_add(" - A, DOWN"); }
        return;
    }
    if (cy == WATER_ROW) {
        Tile w = g.water[cx];
        if (!w.id) { sb_add(WATER_NAME); sb_add(": drop an "); sb_add(BUILT_NAME[K_FROST]); sb_add(" in"); }
        else { sb_add(BLOCK_NAME); sb_add(" "); sb_add(roman(w.tier)); sb_add(": -"); sb_num(game_iceberg_slow(&g, w.tier)); sb_add("% speed"); }
        return;
    }
    Tile tl = g.board[cy][cx];
    if (!tl.id) return;
    if (tl.tier == 0) {
        if (tl.kind == K_SENTRY && cy == 0 && g.wall[cx] != W_DOOR) {
            sb_add(RAW_NAME[tl.kind]); sb_add(": push UP for +1 heart");
        } else {
            sb_add(RAW_NAME[tl.kind]); sb_add(" > "); sb_add(BUILT_NAME[tl.kind]);
            sb_add(" ("); sb_add(ROLE_SHORT[tl.kind]); sb_add(")");
        }
    } else {
        if (tl.kind == K_CACHE) sb_add(CHEST_NAME[tl.tier]);
        else { sb_add(BUILT_NAME[tl.kind]); sb_add(" "); sb_add(roman(tl.tier)); }
        sb_add(": ");
        switch (tl.kind) {
        case K_SENTRY: sb_add("hits around"); break;
        case K_LAUNCHER: sb_add("fires along row"); break;
        case K_LANCER: sb_add("shoots column"); break;
        case K_FROST: sb_add("-"); sb_num(game_frost_slow(&g, tl.tier)); sb_add("% speed"); break;
        default: sb_add("A,A +"); sb_num(game_cache_moves(&g, tl.tier)); break;
        }
    }
}

// Message bar: text row 19 (over the bottom of the iceberg lane) by day; row 0 (over the wall's top) at night or
// while the cursor is in the sea, so it never covers what you're looking at. A light box just as wide as the text.
static int infoRow = -1;
static void info_bar(const char *s) {
    int row = (g.phase == PH_NIGHT || cy == WATER_ROW) ? 0 : 19;
    if (infoRow >= 0) tclear(0, infoRow, 30, 1);
    infoRow = row;
    int n = (int)strlen(s);
    if (n == 0) return;
    if (n > 28) n = 28;
    int c0 = (30 - n) / 2;
    for (int c = c0 - 1; c <= c0 + n; c++) tput(c, row, ' ', TS_BOX);
    for (int i = 0; i < n; i++) tput(c0 + i, row, s[i], TS_BOX);
}

// Side panels. Left: day, hearts, moves, this week's event. Right: button hints by day; mice left or the
// Rat King's name and health left at night.
static void draw_side_panels(void) {
    tclear(PANEL_L, 2, 4, 16); tclear(PANEL_R, 2, 5, 16);
    tprint(PANEL_L + 1, 2, g.phase == PH_NIGHT ? "Ngt" : "Day", TS_ACCENT);
    sb_reset(); sb_num(g.day); tprint(PANEL_L + 1, 3, sbuf, TS_WHITE);
    sb_reset(); sb_hearts(g.hearts); tprint(PANEL_L, 6, sbuf, g.hearts <= 4 ? TS_RED : TS_WHITE);
    sb_reset(); sb_num(g.moves); tprint(PANEL_L, 10, sbuf, TS_WHITE);
    if (g.event) tprint(PANEL_L, 13, EVENT_SHORT[g.event], TS_ACCENT);
    if (g.phase == PH_NIGHT) {
        const Enemy *boss = NULL;
        for (int i = 0; i < g.nEnemies; i++) if (g.enemies[i].type == E_BOSS) boss = &g.enemies[i];
        if (boss) {
            tprint(PANEL_R + 1, 2, "Rat", TS_RED); tprint(PANEL_R + 1, 3, "King", TS_RED);
            tprint(PANEL_R + 1, 6, "HP", TS_WHITE);
            sb_reset(); sb_num((int)((boss->hp + 255) >> 8)); tprint(PANEL_R + 1, 7, sbuf, TS_ACCENT);
        }
        else {
            int left = g.nEnemies + (g.nPlan - g.nextSpawn);
            tprint(PANEL_R, 2, "Mice", TS_WHITE);
            sb_reset(); sb_num(left); tprint(PANEL_R + 1, 3, sbuf, TS_ACCENT);
            sb_reset(); sb_add("A:x"); sb_num(speed); tprint(PANEL_R, 6, sbuf, TS_WHITE);
        }
    } else if (g.phase == PH_DAY) {
        static const char *HINT[10] = {"A", "Pick", "B", "Info", "R R", "Nite", "L", "Undo", "ST", "Menu"};
        for (int i = 0; i < 5; i++) {
            tprint(PANEL_R + 1, 2 + i * 3, HINT[i * 2], TS_ACCENT);
            tprint(PANEL_R + 1, 3 + i * 3, HINT[i * 2 + 1], TS_WHITE);
        }
    }
}

static void draw_panel(void) {
    draw_side_panels();
    // The message bar: a message, a hint, or what the cursor is on.
    if (msgTimer > 0) info_bar(msg);
    else if (g.phase == PH_NIGHT) info_bar("");
    else if (g.phase == PH_PLACE) {
        sb_reset(); sb_add("Put ");
        if (g.pending.kind == K_CACHE) sb_add(CHEST_NAME[g.pending.tier]);
        else { sb_add(g.pending.kind == K_ICEBERG ? BLOCK_NAME : BUILT_NAME[g.pending.kind]); sb_add(" "); sb_add(roman(g.pending.tier)); }
        sb_add(" here: A");
        info_bar(sbuf);
    } else if (hintDir >= 0) {
        info_bar(hintDir == D_RIGHT ? "Hint: press A, then RIGHT" : "Hint: press A, then DOWN");
    } else if (grabbed) {
        Tile tl = *game_tile_at(&g, cx, cy);
        if (cy == WATER_ROW) info_bar("LEFT/RIGHT moves it. B: cancel");
        else if (cy >= 0 && tl.kind == K_CACHE && tl.tier > 0) {
            sb_reset(); sb_add("A: cash in +"); sb_num(game_cache_moves(&g, tl.tier)); sb_add(" or move it");
            info_bar(sbuf);
        } else info_bar("Press a direction. B: cancel");
    } else if (game_preview_hidden(&g) && cy == BH - 1) {
        info_bar("Fog hides tonight's attackers");
    } else if (cursorRest < 150) {   // what the cursor is on, for a few seconds after it moves
        describe_cursor();
        info_bar(sbuf);
    } else info_bar("");
}

static void draw_shots_and_fx(void);
static void corners(int x, int y, int w, int h, int tile, bool semi) {
    objf(x, y, SZ8, tile, 0, semi, 0);
    objf(x + w - 8, y, SZ8, tile, 0, semi, FLIP_H);
    objf(x, y + h - 8, SZ8, tile, 0, semi, FLIP_V);
    objf(x + w - 8, y + h - 8, SZ8, tile, 0, semi, FLIP_H | FLIP_V);
}
// While B is held: gold corners on every other tile of the same kind and level as the one under the cursor: what it can merge with.
// Board tiles look on the board, icebergs in the water.
static void draw_merge_marks(void) {
    if (!inspecting || grabbed || g.phase != PH_DAY || animating || coachActive >= 0 || paused || cy == WALL_ROW) return;
    const Tile *t = game_tile_at(&g, cx, cy);
    if (!t->id || t->tier >= MAX_TIER) return;
    bool water = cy == WATER_ROW;
    int pulse = (frameCount / 12) % 2;   // the corners breathe in and out
    int shown = 0;
    for (int y = water ? WATER_ROW : 0; y <= (water ? WATER_ROW : BH - 1); y++)
        for (int x = 0; x < BW; x++) {
            const Tile *o = game_tile_at(&g, x, y);
            if ((x == cx && y == cy) || !o->id || o->kind != t->kind || o->tier != t->tier) continue;
            if (++shown > 16) return;
            corners(px(x, y) - pulse, py(x, y) - pulse, CELL + 2 * pulse, CELL + 2 * pulse, OT_8(O8_MATCH), false);
        }
}
// B on a cat: its shots drawn on every cell it covers, pointing the way they fly. Nothing else is dimmed.
static void draw_range_view(void) {
    if (!rangeView || grabbed || g.phase != PH_DAY || animating || coachActive >= 0 || paused) return;
    const Tile *t = game_tile_at(&g, rangeX, rangeY);
    if (!t->id || t->tier == 0 || t->kind == K_CACHE) return;
    const bool semi = false;
    int bob = (frameCount / 12) % 2;   // shots nudge the way they fly
    int x = rangeX, y = rangeY;
    switch (t->kind) {
    case K_SENTRY:   // its own cell and the 8 around it (the iceberg lane too, from the bottom row)
        for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++) {
                int cx2 = x + dx, cy2 = y + dy;
                if (cx2 < 0 || cx2 >= BW || cy2 < 0 || cy2 > WATER_ROW) continue;
                obj(px(cx2, cy2) + CELL / 2 - 4, py(cx2, cy2) + CELL / 2 - 4, SZ8, OT_8(O8_SHOT(K_SENTRY)), 0, semi);
            }
        break;
    case K_LAUNCHER:   // left and right along its row
        for (int c = 0; c < BW; c++)
            if (c != x) objf(px(c, y) + 4 + (c < x ? -bob : bob), py(c, y) + 4, SZ16, OT_16(O16_BULLET), 0, semi, c < x ? FLIP_H : 0);
        break;
    case K_LANCER:   // up and down its column, out over the water
        for (int r = 0; r <= WATER_ROW; r++)
            if (r != y) objf(px(x, r) + 4, py(x, r) + 4 + (r < y ? -bob : bob), SZ16, OT_16(O16_ARROW), 0, semi, r < y ? FLIP_V : 0);
        break;
    default:   // Ice Cats and Iceberg Cats slow mice on their own cell
        for (int k = 0; k < 3; k++) obj(px(x, y) + 2 + k * 7, py(x, y) + 2 + (k & 1) * 12, SZ8, OT_8(O8_SNOW), 0, semi);
        break;
    }
}
// ---- Cat animations ------------------------------------------------------------
// Idle (by day): now and then a cat blinks (a small closed-eyes sprite over its cell).
// Shooting (at night): the cat kicks back a couple of pixels, away from its target.
// A cat that moves is drawn as a sprite and its board cell is emptied; the cell changes are made right after
// the frame (with the sprites), so nothing flickers.
static u8 kickT[BH][BW];
static s8 kickDX[BH][BW], kickDY[BH][BW];
static u8 liftedNow[BH][BW], liftedPrev[BH][BW];
static int dusk;   // 0 = full day .. DUSK_LEN = night (see update_tint)
#define DUSK_LEN 96

static void cat_anim_reset(void) {
    memset(kickT, 0, sizeof kickT);
    memset(liftedNow, 0, sizeof liftedNow);
    memset(liftedPrev, 0, sizeof liftedPrev);
}
static bool is_cat(Tile t) { return t.id && t.tier > 0 && t.kind != K_CACHE; }
// A cat fired (CE_SHOT): which way it kicks.
static void cat_kick(const CEvent *c) {
    int x = c->x, y = c->y;
    if (x < 0 || x >= BW || y < 0 || y >= BH) return;
    int dx = 0, dy = -2;   // Tower Cats hop
    if (c->kind == K_LAUNCHER) { dy = 0; dx = c->value > x ? -2 : 2; }
    else if (c->kind == K_LANCER) dy = depth_py(c->ey) > py(x, y) + CELL / 2 ? -2 : 2;
    if (kickT[y][x]) return;   // still kicking or resting: a fast shooter kicks at most every 14 frames
    kickT[y][x] = 14; kickDX[y][x] = (s8)dx; kickDY[y][x] = (s8)dy;
}
static bool lift_cat(int x, int y, int ox, int oy) {
    if (oamCount + 4 > 128) return false;   // no room for its four sprites: it stays on the board
    obj_piece(px(x, y) + ox, py(x, y) + oy, disp[y][x], 2, false);
    liftedNow[y][x] = 1;
    return true;
}
static void draw_cat_anims(void) {
    memset(liftedNow, 0, sizeof liftedNow);
    if (paused || coachActive >= 0 || g.phase == PH_PERK || g.phase == PH_OVER) return;
    static const u8 KICK[7] = {0, 0, 1, 1, 2, 2, 2};   // by kick frames left (x half the kick); then 8 frames of rest
    // Shooting kicks (at most 6 cats at a time: a lifted cat is drawn at full brightness, like a muzzle flash).
    int kicking = 0;
    for (int y = 0; y < BH; y++)
        for (int x = 0; x < BW; x++) {
            if (!kickT[y][x]) continue;
            int k = kickT[y][x]-- - 8;
            if (k <= 0 || kicking >= 6 || !is_cat(disp[y][x]) || g.phase != PH_NIGHT) continue;
            if (lift_cat(x, y, kickDX[y][x] * KICK[k] / 2, kickDY[y][x] * KICK[k] / 2)) kicking++;
        }
    if (g.phase != PH_DAY && g.phase != PH_PLACE) return;
    // Blinks: each cat on its own rhythm (by its id), only in full daylight (sprites don't get the night tint).
    if (dusk) return;
    for (int y = 0; y <= BH; y++)
        for (int x = 0; x < BW; x++) {
            Tile t = y < BH ? disp[y][x] : dispWater[x];
            if (!t.id || t.tier == 0 || (y < BH && (!is_cat(t) || liftedNow[y][x]))) continue;
            u32 period = 170 + (t.id * 37u) % 150;
            if ((frameCount + t.id * 53u) % period >= 7) continue;
            const BlinkOverlay *b = &BLINKS[y < BH ? img_of(t) : CI_ICEBERG(t.tier)];
            if (b->ot < 0) continue;
            obj(px(x, y) + b->x, (y < BH ? py(x, y) : ICE_Y) + b->y, b->size, b->ot, 2, false);
        }
}
// Right after the frame: empty the cells of lifted cats, put back the ones that landed.
static void commit_lifts(void) {
    if (state != ST_PLAY) return;
    for (int y = 0; y < BH; y++)
        for (int x = 0; x < BW; x++) {
            if (liftedNow[y][x]) put_cell(px(x, y), py(x, y), -1);
            else if (liftedPrev[y][x]) draw_cell(x, y);
        }
    memcpy(liftedPrev, liftedNow, sizeof liftedPrev);
}

// Earthquake: last night's board is still on screen; every tile flies to where the quake put it.
static void start_shuffle_anim(void) {
    nMovers = nWrites = 0;
    int n = 0;
    for (int y = 0; y < BH; y++)
        for (int x = 0; x < BW; x++) {
            Tile t = g.board[y][x];
            if (!t.id) continue;
            int ox = -1, oy = -1;
            for (int yy = 0; yy < BH && ox < 0; yy++)
                for (int xx = 0; xx < BW; xx++) if (disp[yy][xx].id == t.id) { ox = xx; oy = yy; break; }
            if (ox == x && oy == y) continue;
            if (ox < 0) { disp[y][x] = t; draw_cell(x, y); continue; }
            add_mover(t, px(ox, oy), py(ox, oy), px(x, y), py(x, y), 12 + (n * 7) % 30, 14, 0);
            movers[nMovers - 1].fromX = (s8)ox; movers[nMovers - 1].fromY = (s8)oy;
            add_write(x, y, t);
            n++;
        }
    memcpy(dispNext, g.next, sizeof dispNext);
    memcpy(dispWater, g.water, sizeof dispWater);
    phaseT = 0; phaseLen = 12 + 30 + 14 + 2;
    evPos = 0; elog.n = 0;
    animating = true;
    quake = 40;
    sfx_play(SFX_BOSS_DIE);
    say("Earthquake!");
}

static void draw_play_sprites(void) {
    // Side panel icons (hidden while a tip box or a full-screen box is up).
    int keepDX = sprDX, keepDY = sprDY;
    sprDX = sprDY = 0;   // the side panels don't shake
    if (coachActive < 0 && g.phase != PH_PERK && g.phase != PH_OVER && !paused) {
        obj(PANEL_L * 8, 16, SZ8, OT_8(g.phase == PH_NIGHT ? O8_MOON : O8_SUN), 0, false);
        obj(PANEL_L * 8 + (shake & 2 ? 1 : -1) * (shake > 0), 40 - (shake > 0 && (shake & 4) ? 2 : 0), SZ8, OT_8(O8_HEART), 0, false);   // jumps when the wall is hit
        obj(PANEL_L * 8, 72, SZ8, OT_8(O8_MOVES), 0, false);
    }
    sprDX = keepDX; sprDY = keepDY;

    // Cursor.
    if (g.phase == PH_DAY && coachActive < 0 && !paused) {
        bool blink = grabbed ? (frameCount / 6) % 2 : (frameCount / 30) % 4 != 3;
        int wob = grabbed ? ((frameCount / 4) % 2) : 0;
        int pu = grabbed ? 0 : (frameCount / 16) % 2;
        if (blink || !grabbed) cursor_box(px(cx, cy) + wob - pu, py(cx, cy) - pu, cw(cy) + 2 * pu, ch(cy) + 2 * pu);
    }
    draw_range_view();
    draw_merge_marks();
    // Waiting tiles behind windows/doors (their top 16 px, under the wall layer).
    for (int x = 0; x < BW; x++)
        if (g.wall[x] != W_WALL) obj_piece_ex(px(x, 0), WALL_Y, dispNext[x], 3, g.wall[x] == W_WINDOW, true);
    draw_movers();

    if (g.phase == PH_DAY && !game_preview_hidden(&g)) {
        // Tonight's mice, see-through, peeking up from the bottom of each lane, with a count.
        int counts[BW][E_COUNT];
        memset(counts, 0, sizeof counts);
        for (int i = 0; i < g.nPlan; i++) counts[g.plan[i].col][g.plan[i].type]++;
        int bob = (frameCount / 15) % 2;
        for (int x = 0; x < BW; x++) {
            int total = 0, show = -1;
            for (int e = 0; e < E_COUNT; e++) { total += counts[x][e]; if (counts[x][e]) show = e; }
            int tc = (px(x, 0) + 16) / 8;   // count at the lane's right edge, just above the message bar
            if (!total) { if (coachActive < 0) tclear(tc, 18, 1, 1); continue; }
            if (show == E_BOSS) {   // the King's own peek is replaced by the warning arrow (below); show any mob instead
                show = -1;
                for (int e = 0; e < E_BOSS; e++) if (counts[x][e]) show = e;
                total--;
            }
            if (show >= 0) obj(px(x, 0) - 4, 142 + bob, SZ32, OT_32(O32_MOUSE(show)), 1, true);
            if (total > 1 && coachActive < 0) { char c = (char)('0' + (total > 9 ? 9 : total)); tput(tc, 18, c, TS_WHITE); }
            else if (coachActive < 0) tclear(tc, 18, 1, 1);
        }
    }
    // The Rat King's lane, on its day only: a fast-blinking arrow at the bottom of the lane.
    if (g.phase == PH_DAY && game_is_boss_day(g.day) && game_boss_lane(&g) && (frameCount / 4) % 2 && !paused)
        obj(px(game_boss_lane(&g) - 1, 0) + CELL / 2 - 8, 138, SZ16, OT_16(O16_WARN), 0, false);
    if (g.phase == PH_NIGHT) {
        for (int i = 0; i < g.nEnemies; i++) {
            const Enemy *e = &g.enemies[i];
            if (e->flash && (frameCount & 2)) continue;
            int ex = px(e->col, 0) + CELL / 2, ey = depth_py(e->y);   // the mouse's middle
            if (ey - 16 >= 160) continue;
            if (e->type == E_BOSS) {
                int st = (int)((frameCount / 14 + e->id) & 1);
                objf(ex - 16, ey - 16 - st, SZ32, OT_32(O32_BOSS), 1, false, st ? FLIP_H : 0);
            } else {   // a waddle: flip left/right and bob a pixel each step (Shrews step quicker)
                int st = (int)((frameCount / (e->type == E_RUNNER ? 5 : 9) + e->id) & 1);
                objf(ex - 16, ey - 16 - st, SZ32, OT_32(O32_MOUSE(e->type)), 1, false, st ? FLIP_H : 0);
            }
        }
        for (int i = 0; i < g.nEnemies; i++) {
            const Enemy *e = &g.enemies[i];
            if (!e->slowed || (e->flash && (frameCount & 2))) continue;
            int ex = px(e->col, 0) + CELL / 2, ey = depth_py(e->y);
            if (ey - 16 < 160) obj(ex + 6, ey - 14 - (int)((frameCount / 8) % 2), SZ8, OT_8(O8_SNOW), 1, false);
        }
    }
    draw_shots_and_fx();
    draw_cat_anims();
}

static int iabs(int v) { return v < 0 ? -v : v; }
static void add_shot(const CEvent *c) {
    for (int i = 0; i < MAX_SHOTS; i++) {
        Shot *sh = &shots[i];
        if (sh->active) continue;
        int x0 = px(c->x, c->y) + CELL / 2, y0 = py(c->x, c->y) + CELL / 2;   // centres
        int x1 = px(c->value, 0) + CELL / 2, y1 = depth_py(c->ey);                // the target (its lane comes with the shot)
        int d = iabs(x1 - x0) + iabs(y1 - y0);
        // Arrows are quick and straight, bullets quicker, yarn balls are lobbed in an arc.
        int dur = c->kind == K_LANCER ? 5 + d / 10 : c->kind == K_LAUNCHER ? 4 + d / 12 : 12 + d / 14;
        *sh = (Shot){(s16)x0, (s16)y0, (s16)x1, (s16)y1, (s16)x0, (s16)y0, c->enemyId, c->kind, 0, (u8)(dur > 40 ? 40 : dur), 1};
        if (c->kind == K_LAUNCHER) add_fx(FX_FLASH, x0 + (x1 > x0 ? 13 : x1 < x0 ? -13 : 0), y0, 4);
        return;
    }
}

// Where each mouse is in g.enemies, by id (low 9 bits; a clash falls back to a search). Rebuilt each frame.
static s8 enemyAt[512];
static void index_enemies(void) {
    memset(enemyAt, -1, sizeof enemyAt);
    for (int i = 0; i < g.nEnemies; i++) enemyAt[g.enemies[i].id & 511] = (s8)i;
}
static const Enemy *find_enemy(u16 id) {
    int j = enemyAt[id & 511];
    if (j >= 0 && j < g.nEnemies && g.enemies[j].id == id) return &g.enemies[j];
    for (int i = 0; i < g.nEnemies; i++) if (g.enemies[i].id == id) return &g.enemies[i];
    return 0;
}

// Moves and draws the projectiles and effects (once per screen frame, whatever the night speed).
static void draw_shots_and_fx(void) {
    index_enemies();
    for (int i = 0; i < MAX_SHOTS; i++) {
        Shot *sh = &shots[i];
        if (!sh->active) continue;
        const Enemy *te = find_enemy(sh->enemyId);   // keep aiming at the mouse while it walks
        if (te) { sh->x1 = (s16)(px(te->col, 0) + CELL / 2); sh->y1 = (s16)depth_py(te->y); }
        sh->t++;
        if (sh->t >= sh->dur) { add_fx(FX_SPARK, sh->x1, sh->y1, 7); sh->active = 0; continue; }
        int f256 = sh->t * 256 / sh->dur;
        int x = sh->x0 + (sh->x1 - sh->x0) * f256 / 256, y = sh->y0 + (sh->y1 - sh->y0) * f256 / 256;
        if (sh->kind == K_SENTRY) {   // lobbed: an arc, spinning as it goes
            int h = 10 + (iabs(sh->x1 - sh->x0) + iabs(sh->y1 - sh->y0)) / 6;
            y -= h * 4 * f256 * (256 - f256) / (256 * 256);
            objf(x - 4, y - 4, SZ8, OT_8(O8_SHOT(K_SENTRY)), 1, false, (sh->t / 3) % 2 ? FLIP_H : FLIP_V);
        } else {
            // Arrows fly up or down their column (pointing the way they go); bullets fly along the row.
            // A faint copy trails behind.
            bool arrow = sh->kind == K_LANCER;
            int img = OT_16(arrow ? O16_ARROW : O16_BULLET);
            int flip = arrow ? (sh->y1 < sh->y0 ? FLIP_V : 0) : (sh->x1 < sh->x0 ? FLIP_H : 0);
            objf(x - 8, y - 8, SZ16, img, 1, false, flip);
            objf(sh->px - 8, sh->py - 8, SZ16, img, 1, true, flip);
        }
        sh->px = (s16)x; sh->py = (s16)y;
    }
    for (int i = 0; i < MAX_FX; i++) {
        Fx *e = &fx[i];
        if (!e->dur) continue;
        if (e->t < 0) { e->t++; continue; }
        if (e->type == FX_BURST) {
            int d = 3 + e->t * 2, img = OT_8(e->t < 6 ? O8_SPARK_BIG : O8_SPARK);
            for (int k = 0; k < 4; k++) obj(e->x - 4 + ((k & 1) ? d : -d), e->y - 4 + ((k & 2) ? d : -d), SZ8, img, 0, e->t >= 9);
        } else if (e->type == FX_SPARK) obj(e->x - 4, e->y - 4, SZ8, OT_8(e->t < 3 ? O8_SPARK : O8_SPARK_BIG), 0, e->t >= 5);
        else if (e->type == FX_FLASH) obj(e->x - 4, e->y - 4, SZ8, OT_8(O8_FLASH), 0, e->t >= 2);
        else obj(e->x - 8, e->y - 8 - e->t / 3, SZ16, OT_16(O16_POOF(e->t < 6 ? 0 : 1)), 0, e->t >= 10);
        if (++e->t >= e->dur) e->dur = 0;
    }
}

static void start_night(void) {
    canUndo = false;
    bool boss = false;
    for (int i = 0; i < g.nPlan; i++) if (g.plan[i].type == E_BOSS) boss = true;
    sfx_play(boss ? SFX_BOSS : SFX_NIGHT);
    game_end_day(&g);
    speed = 1;
    grabbed = confirmEnd = false;
    spotlight_off();
    tclear(0, 18, 30, 1);   // tonight's counts
    msgTimer = 0;
    panelDirty = true;
}

static void day_input(void) {
    if (animating || paused) return;
    if (repeated(KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT | KEY_A | KEY_B | KEY_R)) { idleFrames = 0; hintDir = -1; }
    if (grabbed) {
        int dir = -1;
        if (pressed(KEY_UP)) dir = D_UP;
        else if (pressed(KEY_DOWN)) dir = D_DOWN;
        else if (pressed(KEY_LEFT)) dir = D_LEFT;
        else if (pressed(KEY_RIGHT)) dir = D_RIGHT;
        if (pressed(KEY_B)) { grabbed = false; panelDirty = true; sfx_play(SFX_MENU); return; }
        if (pressed(KEY_A)) {
            grabbed = false;
            if (cy >= 0 && cy < BH && g.board[cy][cx].kind == K_CACHE && g.board[cy][cx].tier > 0 && game_open_cache(&g, cx, cy, &elog) == OK) {
                canUndo = false;
                start_animation();
                save_write();
            }
            panelDirty = true;
            return;
        }
        if (dir < 0) return;
        grabbed = false;
        undoGame = g;
        undoCx = cx; undoCy = cy;
        int r = game_move(&g, cx, cy, dir, &elog);
        switch (r) {
        case OK:
            sfx_play(SFX_SWAP);
            save.firstMoveDone = 1;
            canUndo = true;
            // A plain swap (nothing matched) can be animated backwards.
            undoSimple = true;
            for (int i = 0; i < elog.n; i++)
                if (elog.e[i].type != EV_SWAP && elog.e[i].type != EV_STEP_END) undoSimple = false;
            if (elog.n && elog.e[0].type == EV_SWAP) undoSwap = elog.e[0]; else undoSimple = false;
            notice_builds();
            start_animation();
            if (dir == D_LEFT && cx > 0) cx--;
            if (dir == D_RIGHT && cx < BW - 1) cx++;
            if (dir == D_UP && cy > WALL_ROW && !(cy == 0 && g.wall[cx] != W_DOOR)) cy--;
            if (dir == D_DOWN && cy < BH - 1) cy++;
            save_write();
            break;
        case ERR_NO_MOVES: say("No moves left!"); sfx_play(SFX_NOPE); break;
        case ERR_SAME: say("Same tile."); break;
        case ERR_CANT_LEAVE: say("Only heal tiles go up."); break;
        case ERR_NO_LAND: sb_reset(); sb_add(BLOCK_NAME); sb_add("s stay in "); sb_add(WATER_THE); sb_add("."); say(sbuf); break;
        case ERR_WATER_TAKEN: say("That water is taken."); break;
        case ERR_HEARTS_FULL: say("25 hearts is the most."); break;
        case ERR_NOT_DOOR: say("Only doors open."); break;
        default: break;
        }
        if (r != OK && r != ERR_NO_MOVES) sfx_play(SFX_NOPE);
        panelDirty = true;
        return;
    }
    if (pressed(KEY_L)) {
        if (!canUndo) { say("Nothing to undo."); sfx_play(SFX_NOPE); }
        else {
            g = undoGame;
            canUndo = false;
            cx = undoCx; cy = undoCy;
            confirmEnd = false;
            if (undoSimple) {
                // Animate the swap backwards, then snap to the restored state.
                elog.n = 1;
                elog.e[0] = undoSwap;
                elog.e[0].ax = undoSwap.bx; elog.e[0].ay = undoSwap.by;
                elog.e[0].bx = undoSwap.ax; elog.e[0].by = undoSwap.ay;
                start_animation();
            } else {
                sync_display();
            }
            say("Move undone.");
            sfx_play(SFX_UNDO);
            save_write();
        }
        panelDirty = true;
        return;
    }
    int ox = cx, oy = cy;
    if (repeated(KEY_UP) && cy > WALL_ROW) { cy--; panelDirty = true; }
    if (repeated(KEY_DOWN) && cy < WATER_ROW) { cy++; panelDirty = true; }
    if (repeated(KEY_LEFT) && cx > 0) { cx--; panelDirty = true; }
    if (repeated(KEY_RIGHT) && cx < BW - 1) { cx++; panelDirty = true; }
    if (ox != cx || oy != cy) { sfx_play(SFX_CURSOR); cursorRest = 0; }
    else if (++cursorRest == 150) panelDirty = true;
    // Hold B to inspect the tile under the cursor: its merge partners, and a cat's range. Let go to hide.
    // (The cursor can move while B is held: the view follows it.)
    inspecting = (keysNow & KEY_B) != 0;
    rangeView = inspecting && cy != WALL_ROW;
    rangeX = cx; rangeY = cy;
    if (pressed(KEY_B)) { sfx_play(SFX_MENU); cursorRest = 0; panelDirty = true; }
    if (pressed(KEY_A)) {
        if (cy == WALL_ROW && g.wall[cx] != W_DOOR) { say(g.wall[cx] == W_WINDOW ? "Windows can't open." : "That's a wall."); sfx_play(SFX_NOPE); }
        else if (cy == WATER_ROW && !g.water[cx].id) { sb_reset(); sb_add("Nothing in "); sb_add(WATER_THE); sb_add(" here."); say(sbuf); sfx_play(SFX_NOPE); }
        else { grabbed = true; confirmEnd = false; rangeView = inspecting = false; sfx_play(SFX_PICK); }
        panelDirty = true;
    }
    if (pressed(KEY_R)) {
        if (confirmEnd || g.moves == 0) { start_night(); return; }
        else { confirmEnd = true; say("R again to start the night"); sfx_play(SFX_MENU); }
    }
    // First-launch hint: only until the first move is made.
    if (!save.firstMoveDone && !save.tipsOff && ++idleFrames == 150) {
        int hx, hy, hd;
        if (game_hint(&g, &hx, &hy, &hd)) { cx = hx; cy = hy; hintDir = hd; panelDirty = true; }
    }
    // Out of moves (nothing to cash in): night falls by itself.
    if (game_day_is_over(&g)) {
        if (++autoNight > 50) { autoNight = 0; start_night(); return; }
    } else autoNight = 0;
}

static u32 lastShotSound;
static void night_update(void) {
    if (REG_DISPCNT & DCNT_WIN0) spotlight_off();
    if (pressed(KEY_A)) {
        speed = speed >= 4 ? 1 : speed * 2;
        sb_reset(); sb_add("Speed "); sb_num(speed); sb_add("x"); say(sbuf);
        sfx_play(SFX_MENU);
    }
    for (int s = 0; s < speed && g.phase == PH_NIGHT; s++) {
        int hearts = g.hearts;
#ifdef STRESS
        u32 t0 = cycles();
        game_step_night(&g, &clog);
        stressStepCyc += cycles() - t0;
#else
        game_step_night(&g, &clog);
#endif
        if (g.hearts < hearts) tookDamage = true;
        for (int i = 0; i < clog.n; i++) {
            CEvent *c = &clog.e[i];
            if (c->type == CE_SHOT) {
                add_shot(c);
                cat_kick(c);
                if (c->etype == E_BOSS) panelDirty = true;   // its health number counts down
                if (frameCount - lastShotSound >= 4) {
                    sfx_play(c->kind == K_SENTRY ? SFX_SHOOT : c->kind == K_LANCER ? SFX_ARROW : SFX_GUN);
                    lastShotSound = frameCount;
                }
            }
            else if (c->type == CE_BASEHIT) { shake = 10; panelDirty = true; sfx_play(SFX_HIT); }
            else if (c->type == CE_DIED) {
                panelDirty = true;
                sfx_play(c->etype == E_BOSS ? SFX_BOSS_DIE : SFX_DIE);
                int fx0 = px(c->x, 0) + CELL / 2, fy0 = depth_py(c->ey);
                add_fx(FX_POOF, fx0, fy0, 14);
                if (c->etype == E_BOSS) { add_fx(FX_POOF, fx0 - 10, fy0 - 6, 18); add_fx(FX_POOF, fx0 + 10, fy0 - 6, 18); shake = 14; }
            }
            else if (c->type == CE_BURST) {   // the Rat King burst into mice: killed (poofs come from CE_DIED) or at the wall (value 1)
                quake = 48;   // the whole map shakes
                int fx0 = px(c->x, 0) + CELL / 2, fy0 = depth_py(c->ey);
                add_fx(FX_BURST, fx0, fy0, 16);
                if (c->value == 1) { sfx_play(SFX_BOSS_DIE); add_fx(FX_POOF, fx0 - 10, fy0 - 2, 18); add_fx(FX_POOF, fx0 + 10, fy0 - 2, 18); }
            }
            else if (c->type == CE_NIGHT_OVER) {
                sfx_play(g.phase == PH_PERK ? SFX_REWARD : SFX_DAWN);
                if (g.phase == PH_DAY) {
                    sb_reset();
                    sb_add(g.lastDayMoves >= 10 + 2 * g.perks[P_EXTRA_MOVES] ? "Perfect! +" : "Dawn: +");
                    sb_num(g.lastDayMoves); sb_add(" moves");
                    say(sbuf);
                    coach_once(SEEN_MOVES, 0, 0);
                    // Warn about the Rat King the day before (no lane yet), and show its lane on the day.
                    if (game_is_boss_day(g.day)) {
                        sb_reset(); sb_add("Tonight: Rat King, lane "); sb_num(game_boss_lane(&g)); sb_add("!");
                        say(sbuf); msgTimer = 360;
                    } else if (game_is_boss_day(g.day + 1)) { say("Rat King tomorrow night!"); msgTimer = 360; }
                }
                if (g.phase == PH_DAY && g.event == EVT_QUAKE) start_shuffle_anim();   // the board shook at dawn
                else sync_display();
                draw_wall();
                coach_enemy_tips();
                if (tookDamage) coach_once(SEEN_HEAL, 0, 0);
                tookDamage = false;
                cx = 3; cy = 3;
                save_write();
                panelDirty = true;
            }
        }
    }
    if ((frameCount & 15) == 0) panelDirty = true;
}

// ---- How to play (from the title menu or the pause menu) -------------------------

#define HELP_PAGES 9
static const char *HELP_TITLE[HELP_PAGES] = {
    "The goal",
    "Moving tiles",
    "Building cats",
    "Your cats",
    "Moves and hearts",
    "The wall",
    "Mice",
    "The Rat King",
    "Buttons"};
static const char *HELP_TEXT[HELP_PAGES] = {
    "Keep the cattery standing as many days as you can. By day you move tiles to build cats. At night mice swim up the 7 lanes from the sea, and each one that reaches the wall costs hearts. At 0 hearts the run is over.",
    "A picks a tile, then a direction pushes it one step, swapping it with its neighbour. Each push costs a move. Line up 3 of a kind and they merge into one, a level up. Push a tile off the left, right or bottom edge to toss it. L undoes.",
    "3 Yarn make a Tower Cat, 3 Catnip a Gun Cat, 3 Feathers an Archer Cat, 3 Ice Cubes an Ice Cat and 3 Coins a Chest. 3 cats of the same level make one of the next level, up to IV. Higher levels shoot faster.",
    "Tower Cat: hits mice on its cell and the 8 around it. Gun Cat: fires along its row. Archer Cat: shoots down its lane and out over the sea. Ice Cat: slows mice on its cell. Push one DOWN into the sea to make an Iceberg.",
    "You get 7 to 10 moves a day, more after a night without damage. Unused moves carry over. Big matches and chain reactions give bonus moves, and Chests open for moves. Push Yarn from the top row UP into the wall: +1 heart.",
    "The wall at the top holds the next tile for each lane. Windows (a reward) let you see it. Doors let you use it: A, then DOWN. Mice that reach a door do double damage.",
    "Mouse: 2 Tower Cat hits or 1 from other cats. Costs 1 heart. Shrew: twice as fast, just as tough. Costs half a heart. Rat: armored, 4 Tower Cat hits or 2 from others. Costs 1.5 hearts. More come every night, 1% faster each day.",
    "Comes every 7th night. That day, a red arrow shows its lane. Slow, with lots of health. Killed or at the wall, it bursts into many mice. Beat it to pick a reward. Some weeks also bring an event.",
    "A: pick up / put down. D-pad: move. Hold B: see a cat's range and what it can merge with. L: undo. R twice: start the night. START: menu. At night, A changes the speed."};
static int helpPage = -1;
static void help_draw(void) {
    tclear(0, 0, 30, 20);
    tbox(1, 1, 28, 18);
    tprint(3, 2, HELP_TITLE[helpPage], TS_BOX);
    twrap(3, 4, 24, 12, HELP_TEXT[helpPage], TS_BOX, -1);
    sb_reset(); sb_add(helpPage > 0 ? "< " : "  "); sb_num(helpPage + 1); sb_add("/"); sb_num(HELP_PAGES);
    sb_add(helpPage < HELP_PAGES - 1 ? " >" : "  "); sb_add("    B: back");
    tprint(3, 17, sbuf, TS_BOX);
}
static void help_open(void) { helpPage = 0; help_draw(); sfx_play(SFX_MENU); }
// Returns false once the pages are closed (the caller redraws its own screen).
static bool help_update(void) {
    if (pressed(KEY_B) || (pressed(KEY_A | KEY_START) && helpPage == HELP_PAGES - 1)) { helpPage = -1; sfx_play(SFX_MENU); tclear(0, 0, 30, 20); return false; }
    if ((pressed(KEY_RIGHT | KEY_A | KEY_START)) && helpPage < HELP_PAGES - 1) { helpPage++; help_draw(); sfx_play(SFX_CURSOR); }
    else if (pressed(KEY_LEFT) && helpPage > 0) { helpPage--; help_draw(); sfx_play(SFX_CURSOR); }
    return true;
}
static void music_settings(void) { music_enable(!(save.seen & (SOUND_OFF_BIT | MUSIC_OFF_BIT))); }

static void perk_screen(void) {
    tclear(0, 0, 30, 20);
    tbox(1, 1, 28, 18);
    sb_reset(); sb_add(ENEMY_NAME[E_BOSS]); sb_add(" defeated!");
    tprint(3, 2, sbuf, TS_BOX);
    tprint(3, 3, "Choose a reward:", TS_BOX);
    for (int i = 0; i < g.nOffered; i++) {
        Offer o = g.offered[i];
        int r = 5 + i * 4;
        tprint(3, r, i == perkSel ? ">" : " ", TS_BOX);
        if (o.perk == P_PLACE && o.kind == K_ICEBERG) {
            sb_reset(); sb_add(BLOCK_NAME); sb_add(" "); sb_add(roman(o.tier));
            tprint(5, r, sbuf, TS_BOX);
            sb_reset(); sb_add("Goes in "); sb_add(WATER_THE); sb_add(". Slows enemies.");
            twrap(5, r + 1, 20, 2, sbuf, TS_BOX, -1);
        } else if (o.perk == P_PLACE) {
            sb_reset();
            if (o.kind == K_CACHE) sb_add(CHEST_NAME[o.tier]);
            else { sb_add("Level "); sb_add(roman(o.tier)); sb_add(" "); sb_add(BUILT_NAME[o.kind]); }
            tprint(5, r, sbuf, TS_BOX);
            twrap(5, r + 1, 20, 2, PERK_TEXT[P_PLACE], TS_BOX, -1);
        } else if (o.perk == P_RICH_CACHES) {
            tprint(5, r, PERK_TITLE[o.perk], TS_BOX);
            sb_reset(); sb_add("Chests give "); sb_num(o.tier); sb_add("% more moves.");
            twrap(5, r + 1, 23, 2, sbuf, TS_BOX, -1);
        } else if (o.perk == P_HEARTS) {
            sb_reset(); sb_add("+"); sb_num(o.tier); sb_add(o.tier == 1 ? " Heart" : " Hearts");
            tprint(5, r, sbuf, TS_BOX);
            twrap(5, r + 1, 23, 2, PERK_TEXT[P_HEARTS], TS_BOX, -1);
        } else {
            tprint(5, r, PERK_TITLE[o.perk], TS_BOX);
            twrap(5, r + 1, 23, 2, PERK_TEXT[o.perk], TS_BOX, -1);
        }
    }
    tprint(3, 17, "UP/DOWN, then A", TS_BOX);
}

// One line of the run summary: a label on the left, its value right-aligned.
static void summary_line(int r, const char *label, const char *value) {
    tprint(4, r, label, TS_BOX);
    tprint(26 - (int)strlen(value), r, value, TS_BOX);
}
static void gameover_screen(void) {
    tclear(0, 0, 30, 20);
    tbox(1, 1, 28, 18);
    sb_reset(); sb_add("The "); sb_add(BASE_NAME); sb_add(" has fallen");
    tcenter(2, sbuf, TS_BOX);
    sb_reset(); sb_add("Day "); sb_num(g.day); sb_add("   Rank #"); sb_num(rank_for(g.day));
    tcenter(4, sbuf, TS_BOX);
    char v[24];
    sb_reset(); sb_num((int)(g.miceBeaten > 999999 ? 999999 : g.miceBeaten)); strcpy(v, sbuf); summary_line(6, "Mice beaten", v);
    sb_reset(); sb_num(g.kingsBeaten); strcpy(v, sbuf); summary_line(7, "Rat Kings beaten", v);
    sb_reset(); sb_num((int)(g.merges > 999999 ? 999999 : g.merges)); strcpy(v, sbuf); summary_line(8, "Merges", v);
    sb_reset(); sb_num(g.bestCombo); sb_add(g.bestCombo == 1 ? " match" : " matches"); strcpy(v, sbuf); summary_line(9, "Best combo", v);
    sb_reset(); sb_hearts(g.heartsLost); strcpy(v, sbuf); summary_line(10, "Hearts lost", v);
    // The best cat still standing: the highest level, Tower/Gun/Archer/Ice Cats only.
    int bk = -1, bt = 0;
    for (int y = 0; y < BH; y++)
        for (int x = 0; x < BW; x++) {
            Tile t = g.board[y][x];
            if (t.id && t.kind <= K_FROST && t.tier > bt) { bt = t.tier; bk = t.kind; }
        }
    tprint(4, 12, "Best cat", TS_BOX);
    if (bk >= 0) { sb_reset(); sb_add(BUILT_NAME[bk]); sb_add(" "); sb_add(roman(bt)); tprint(26 - slen, 13, sbuf, TS_BOX); }
    else tprint(22, 13, "none", TS_BOX);
    tcenter(16, "A: back to title", TS_BOX);
}

static void pause_screen(void) {
    tbox(4, 4, 22, 11);
    tprint(6, 5, "PAUSED", TS_BOX);
    tprint(6, 7, "A: resume", TS_BOX);
    tprint(6, 8, "B: save & quit", TS_BOX);
    tprint(6, 9, "R: how to play", TS_BOX);
    tprint(6, 10, save.tipsOff ? "SELECT: tips (off)" : "SELECT: tips (on)", TS_BOX);
    tprint(6, 11, (save.seen & MUSIC_OFF_BIT) ? "L: music (off)" : "L: music (on)", TS_BOX);
    tprint(6, 13, "START: resume", TS_BOX);
}

static void enter_title(void);
static bool overDrawn, perkDrawn;

// The sea's waves swap between two drawings now and then.
static void animate_sea(void) {
    if (frameCount % 40) return;
    int a = BGT_TEX(TEX_SEA), b = BGT_TEX(TEX_SEA2);
    for (int r = ICE_Y / 8; r < 21; r++)
        for (int c = 0; c < 32; c++) {
            u16 v = SB_BACK[r * 32 + c];
            if (v >= a && v < a + 4) SB_BACK[r * 32 + c] = (u16)(v - a + b);
            else if (v >= b && v < b + 4) SB_BACK[r * 32 + c] = (u16)(v - b + a);
        }
}
// Dusk and dawn: when night falls the board, wall and sea glow warm orange, then sink into a dark blue night
// (about 1.6 s); dawn runs it back twice as fast. Done on the background palette, so mice, shots and text
// (sprites and the text colours 240-255) stay bright. The new colours go in right after the frame.
static int duskShown = -1;
static u16 palBuf[240];
static bool palDirty;
static void update_tint(void) {
    int target = state == ST_PLAY && g.phase == PH_NIGHT ? DUSK_LEN : 0;
    if (dusk < target) dusk++;
    else if (dusk > target) dusk = dusk - 2 < target ? target : dusk - 2;
    if (dusk == duskShown) return;
    duskShown = dusk;
    static const s16 KEY[3][3] = {{256, 256, 256}, {256, 188, 148}, {150, 165, 215}};   // day, dusk, night (x/256)
    int t = dusk * 512 / DUSK_LEN, a = t < 256 ? 0 : 1, f = t < 256 ? t : t - 256, m[3];
    for (int k = 0; k < 3; k++) m[k] = KEY[a][k] + (KEY[a + 1][k] - KEY[a][k]) * f / 256;
    for (int i = 1; i < 240; i++) {
        u16 c = TH->pal[i];
        palBuf[i] = (u16)(((c & 31) * m[0] >> 8) | ((((c >> 5) & 31) * m[1] >> 8) << 5) | ((((c >> 10) & 31) * m[2] >> 8) << 10));
    }
    palDirty = true;
}
static void commit_palette(void) {
    if (!palDirty) return;
    for (int i = 1; i < 240; i++) PAL_BG[i] = palBuf[i];
    palDirty = false;
}

static void play_frame(void) {
    animate_sea();
    oamCount = 0;
    if (msgTimer > 0 && --msgTimer == 0) panelDirty = true;

    if (g.phase == PH_OVER) {
        if (!overDrawn) {
            record_run(g.day);
            save_write();
            sfx_play(SFX_GAMEOVER);
            spotlight_off();
            gameover_screen();
            overDrawn = true;
        }
        if (pressed(KEY_A | KEY_START)) { overDrawn = false; enter_title(); }
        draw_play_sprites();
        return;
    }
    if (g.phase == PH_PERK && !animating && coachActive < 0) {
        if (!perkDrawn) { perkSel = 0; perk_screen(); perkDrawn = true; spotlight_off(); }
        if (repeated(KEY_UP) && perkSel > 0) { perkSel--; perk_screen(); sfx_play(SFX_CURSOR); }
        if (repeated(KEY_DOWN) && perkSel < g.nOffered - 1) { perkSel++; perk_screen(); sfx_play(SFX_CURSOR); }
        if (pressed(KEY_A)) {
            sfx_play(SFX_SELECT);
            perkDrawn = false;
            game_choose_perk(&g, perkSel, &elog);
            canUndo = false;
            tclear(0, 0, 30, 20);
            draw_wall();
            if (g.phase == PH_PLACE) { cx = 3; cy = g.pending.kind == K_ICEBERG ? WATER_ROW : 3; }
            else { start_animation(); coach_enemy_tips(); }
            save_write();
            panelDirty = true;
        }
        draw_play_sprites();
        // Show the offered pieces next to their names.
        for (int i = 0; i < g.nOffered && g.phase == PH_PERK; i++)
            if (g.offered[i].perk == P_PLACE)
                obj_piece(200, (5 + i * 4) * 8 + 2, (Tile){1, g.offered[i].kind, g.offered[i].tier}, 0, false);
        return;
    }
    if (g.phase == PH_PLACE && !animating) {
        // Choose where the reward piece goes.
        int ox = cx, oy = cy;
        bool ice = g.pending.kind == K_ICEBERG;   // icebergs can only go in the water
        if (ice) cy = WATER_ROW;
        if (repeated(KEY_UP) && cy > 0 && !ice) cy--;
        if (repeated(KEY_DOWN) && cy < BH - 1 && !ice) cy++;
        if (repeated(KEY_LEFT) && cx > 0) cx--;
        if (repeated(KEY_RIGHT) && cx < BW - 1) cx++;
        if (ox != cx || oy != cy) sfx_play(SFX_CURSOR);
        if (pressed(KEY_A)) {
            game_place(&g, cx, cy, &elog);
            sfx_play(SFX_BUILD);
            say("Placed!");
            start_animation();
            coach_enemy_tips();
            save_write();
        }
        if (ox != cx || oy != cy || panelDirty || (frameCount & 15) == 0) { draw_panel(); panelDirty = false; }
        draw_play_sprites();
        cursor_box(px(cx, cy), py(cx, cy), cw(cy), ch(cy));
        if ((frameCount / 8) % 3) obj_piece(px(cx, cy), py(cx, cy), g.pending, 0, false);
        return;
    }
    if (paused) {
        if (helpPage >= 0) { if (!help_update()) pause_screen(); return; }
        if (pressed(KEY_R)) { help_open(); return; }
        if (pressed(KEY_L)) { save.seen ^= MUSIC_OFF_BIT; music_settings(); save_write(); sfx_play(SFX_SELECT); pause_screen(); }
        if (pressed(KEY_A | KEY_START)) { paused = false; tclear(0, 0, 30, 20); panelDirty = true; }
        else if (pressed(KEY_B)) { paused = false; save_write(); enter_title(); return; }
        else if (pressed(KEY_SELECT)) { save.tipsOff = !save.tipsOff; save_write(); say(save.tipsOff ? "Tips off" : "Tips on"); paused = false; tclear(0, 0, 30, 20); }
        draw_play_sprites();
        return;
    }
    if (g.event != lastEvent) {
        if (g.event) coach_force(COACH_EVENT + g.event);
        else { sb_reset(); sb_add(EVENT_NAME[lastEvent]); sb_add(" is over"); say(sbuf); }
        lastEvent = g.event;
        panelDirty = true;
    }
    if (coachActive < 0 && nCoach > 0 && !animating && g.phase != PH_NIGHT) coach_show_next();
    if (coachActive >= 0) {
        coach_update();
        if (coachActive >= 0) { if (panelDirty) { draw_panel(); panelDirty = false; } coach_draw(); }
        else { tclear(0, 0, 30, 20); panelDirty = true; }
        draw_play_sprites();
        return;
    }
    if (pressed(KEY_START)) { sfx_play(SFX_MENU); paused = true; grabbed = false; spotlight_off(); pause_screen(); draw_play_sprites(); return; }

    update_animation();
    if (g.phase == PH_DAY) day_input();
    else if (g.phase == PH_NIGHT) night_update();

    // At night every beaten mouse asks for a redraw; the numbers only need to keep up every 8 frames.
    if (panelDirty && (g.phase != PH_NIGHT || (frameCount & 7) == 0)) { draw_panel(); panelDirty = false; }
    draw_play_sprites();
}

// ---- Title screen -------------------------------------------------------------

static int titleSel;
enum { TI_CONTINUE, TI_NEW, TI_HELP, TI_TIPS, TI_SOUND, TI_MUSIC, TITLE_ITEMS };

static void draw_title(void) {
    clear_map(SB_TEXT); clear_map(SB_BOARD); clear_map(SB_WALL);
    fill_map(SB_BACK, BGT_SOLID(SOLID_SKY));
    tcenter(1, "H O L D F A S T", TS_ACCENT);
    tcenter(2, "Match-3 Tower Defense", TS_WHITE);
    tcenter(4, "Scores to Beat", TS_ACCENT);
    // Merge rivals and the player's best runs.
    int shown = 0, ri = 0, pi = 0;
    while (shown < 6) {
        bool player = pi < 5 && save.runs[pi] > 0 && (ri >= 6 || save.runs[pi] >= RIVAL_DAY[ri]);
        if (!player && ri >= 6) break;
        sb_reset(); sb_num(shown + 1); sb_add(". ");
        sb_add(player ? "You" : RIVAL_NAME[ri]);
        while (slen < 16) sb_add(" ");
        sb_add("Day "); sb_num(player ? save.runs[pi] : RIVAL_DAY[ri]);
        tprint(6, 5 + shown, sbuf, player ? TS_ACCENT : TS_WHITE);
        if (player) pi++; else ri++;
        shown++;
    }
    tcenter(11, "Cats vs Mice", TS_WHITE);
    const char *items[TITLE_ITEMS] = {"Continue", "New Game", "How to Play", save.tipsOff ? "Tips: Off" : "Tips: On",
                                      (save.seen & SOUND_OFF_BIT) ? "Sound: Off" : "Sound: On",
                                      (save.seen & MUSIC_OFF_BIT) ? "Music: Off" : "Music: On"};
    for (int i = 0; i < TITLE_ITEMS; i++) {
        if (i == 0 && !save.hasGame) continue;
        sb_reset(); sb_add(i == titleSel ? "> " : "  "); sb_add(items[i]);
        tprint(9, 13 + i, sbuf, i == titleSel ? TS_ACCENT : TS_WHITE);
    }
    tcenter(19, "UP/DOWN, then A", TS_WHITE);
}

static void enter_title(void) {
    state = ST_TITLE;
    cat_anim_reset();
    spotlight_off();
    titleSel = save.hasGame ? 0 : 1;
    draw_title();
}

static void title_frame(void) {
    oamCount = 0;
    if (helpPage >= 0) { if (!help_update()) draw_title(); return; }
    int minSel = save.hasGame ? 0 : 1;
    if (repeated(KEY_UP) && titleSel > minSel) { titleSel--; draw_title(); sfx_play(SFX_CURSOR); }
    if (repeated(KEY_DOWN) && titleSel < TITLE_ITEMS - 1) { titleSel++; draw_title(); sfx_play(SFX_CURSOR); }
    if (pressed(KEY_A | KEY_START)) {
        if (titleSel == TI_HELP) { help_open(); return; }
        if (titleSel == TI_TIPS) {
            save.tipsOff = !save.tipsOff;
            if (!save.tipsOff) { save.seen &= KEEP_BITS; save.firstMoveDone = 0; }
            save_write(); draw_title(); sfx_play(SFX_SELECT);
        } else if (titleSel == TI_SOUND) {
            save.seen ^= SOUND_OFF_BIT;
            sfx_enable(!(save.seen & SOUND_OFF_BIT));
            music_settings();
            save_write(); draw_title(); sfx_play(SFX_SELECT);
        } else if (titleSel == TI_MUSIC) {
            save.seen ^= MUSIC_OFF_BIT;
            music_settings();
            save_write(); draw_title(); sfx_play(SFX_SELECT);
        }
        else { sfx_play(SFX_SELECT); save_write(); overDrawn = perkDrawn = false; start_game(titleSel == 1); return; }
    }
    // Theme mascots.
    int bob = (frameCount / 20) % 2;
    obj_piece(24, 110 + bob, (Tile){1, K_SENTRY, 3}, 0, false);
    obj(188, 104 - bob, SZ32, OT_32(O32_BOSS), 0, false);
}

// ---- Stress test (make stress) ----------------------------------------------
// A separate ROM, never the shipped one: day 70, a full board of level IV cats, the night kept at the mouse
// limit (half tough, half dying at once, a Rat King bursting every 5 s), music on. 20 s at each night speed
// (1x, 2x, 4x). Timers 2+3 count CPU cycles; the results go to SRAM at 0x7F00 for the desktop to read.
#ifdef STRESS
#define REG_TM2CNT_L REG16(0x108)
#define REG_TM2CNT_H REG16(0x10A)
#define REG_TM3CNT_L REG16(0x10C)
#define REG_TM3CNT_H REG16(0x10E)
#define FRAME_CYC 280896u
typedef struct { u32 frames, lag, maxWork, sumWork256, sumAlive, maxAlive, bursts, sumStep256; } StressPhase;
static StressPhase stressRes[3];
static u32 stressFrame, stressLast;
static u32 cycles(void) {
    u32 hi, lo;
    do { hi = REG_TM3CNT_L; lo = REG_TM2CNT_L; } while (hi != REG_TM3CNT_L);
    return hi << 16 | lo;
}
static void stress_begin(void) {
    REG_TM2CNT_H = 0; REG_TM3CNT_H = 0; REG_TM2CNT_L = 0; REG_TM3CNT_L = 0;
    REG_TM3CNT_H = 0x0084; REG_TM2CNT_H = 0x0080;
    save.tipsOff = 1;
    start_game(true);
    animating = false; nMovers = nWrites = 0;
    g.day = 70;
    g.hearts = g.maxHearts = HEARTS_CAP;
    for (int y = 0; y < BH; y++)
        for (int x = 0; x < BW; x++)
            g.board[y][x] = (Tile){++g.nextId, (u8)((x + y) % 4), (u8)(3 + (x + y) % 2)};
    draw_board(); sync_display();
    start_night();
    stressLast = cycles();
}
static void stress_feed(void) {
    int phase = stressFrame / 1200;
    speed = phase == 0 ? 1 : phase == 1 ? 2 : 4;
    g.hearts = g.maxHearts;
    StressPhase *r = &stressRes[phase > 2 ? 2 : phase];
    if (g.phase != PH_NIGHT) return;
    if (stressFrame % 300 == 150 && g.nEnemies < MAX_ENEMIES) {   // a Rat King that dies at once and bursts
        g.enemies[g.nEnemies++] = (Enemy){3 * 65536, 1, 1, g.nextEnemyId++, E_BOSS, (u8)(stressFrame / 300 % BW), 0, 0};
        r->bursts++;
    }
    while (g.nEnemies < MAX_ENEMIES) {
        int k = g.nEnemies + stressFrame;
        int tough = k & 1;
        s32 hp = tough ? 400 * 256 : 2 * 256;
        g.enemies[g.nEnemies++] = (Enemy){(s32)((1 + (k * 37) % 80 / 10) * 65536), hp, hp, g.nextEnemyId++,
                                          (u8)(k % 3), (u8)(k % BW), 0, 0};
    }
}
static void stress_measure(u32 workStart) {
    u32 now = cycles(), work = now - workStart, period = now - stressLast;
    int phase = stressFrame / 1200;
    if (phase < 3) {
        StressPhase *r = &stressRes[phase];
        r->frames++;
        if (stressFrame && period > FRAME_CYC + FRAME_CYC / 2) r->lag++;   // a screen frame was skipped
        if (work > r->maxWork) r->maxWork = work;
        r->sumWork256 += work >> 8;
        r->sumStep256 += stressStepCyc >> 8;
        r->sumAlive += g.nEnemies;
        if (g.nEnemies > r->maxAlive) r->maxAlive = g.nEnemies;
    }
    stressLast = now;
    stressStepCyc = 0;
    stressFrame++;
    if (stressFrame % 60 == 0) {   // results to SRAM: "STRS", then the three phases
        const u8 *p = (const u8 *)stressRes;
        SRAM[0x7F00] = 'S'; SRAM[0x7F01] = 'T'; SRAM[0x7F02] = 'R'; SRAM[0x7F03] = 'S';
        for (u32 i = 0; i < sizeof stressRes; i++) SRAM[0x7F04 + i] = p[i];
    }
}
#endif

// ---- Main -------------------------------------------------------------------

int main(void) {
    REG_WAITCNT = 0x4317;   // faster ROM access
    REG_DISPCNT = DCNT_MODE0 | DCNT_OBJ_1D | DCNT_BG0 | DCNT_BG1 | DCNT_BG2 | DCNT_BG3 | DCNT_OBJ;
    REG_BGCNT(0) = BG_PRIO(0) | BG_CBB(0) | BG_SBB(31);
    REG_BGCNT(1) = BG_PRIO(0) | BG_CBB(2) | BG_8BPP | BG_SBB(30);
    REG_BGCNT(2) = BG_PRIO(2) | BG_CBB(2) | BG_8BPP | BG_SBB(29);
    REG_BGCNT(3) = BG_PRIO(3) | BG_CBB(2) | BG_8BPP | BG_SBB(28);
    font_init();
    save_read();
    sfx_init();
    sfx_enable(!(save.seen & SOUND_OFF_BIT));
    music_init();
    music_settings();
    load_theme(0);   // one theme: cats
    spotlight_off();
    enter_title();
#ifdef STRESS
    stress_begin();
#endif

    while (1) {
#ifdef STRESS
        u32 workStart = cycles();
        stress_feed();
#endif
        frameCount++;
        input_update();
        sfx_update();
        // Screen shake: a small sideways jolt when the wall is hit; a big, fading rumble in every direction
        // when the Rat King bursts. Board, sea and their sprites move together; text and panels stay put.
        int dx = 0, dy = 0;
        if (state == ST_PLAY) {
            if (shake > 0) dx = (shake & 2) ? 2 : -2;
            if (quake > 0) {
                static const s8 JOLT[8][2] = {{1, 0}, {-1, 1}, {0, -1}, {1, 1}, {-1, 0}, {1, -1}, {0, 1}, {-1, -1}};
                int a = 1 + quake / 12, k = (quake / 2) & 7;
                dx += JOLT[k][0] * a; dy += JOLT[k][1] * a;
            }
        }
        sprDX = dx; sprDY = dy;
        if (state == ST_TITLE) title_frame();
        else play_frame();
        // Music: calm by day (and on the title), uneasy at night, driving on the Rat King's night, quiet when it's over.
        music_play(state == ST_TITLE ? MUS_DAY : g.phase == PH_OVER ? MUS_NONE
                   : g.phase == PH_NIGHT ? (game_is_boss_day(g.day) ? MUS_KING : MUS_NIGHT) : MUS_DAY);
        update_tint();
#ifdef STRESS
        stress_measure(workStart);
#endif
        vsync();
        if (shake > 0) shake--;
        if (quake > 0) quake--;
        for (int b = 1; b < 4; b++) { REG_BGHOFS(b) = (u16)(SCROLL_X - dx); REG_BGVOFS(b) = (u16)(-dy); }
        oam_flush();
        commit_lifts();
        commit_palette();
    }
}
