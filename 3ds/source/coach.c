// The coach, ported from source/main.c's Coach section. See coach.h.
#include "coach.h"
#include "session.h"
#include "sfx.h"
#include "texts.h"
#include <string.h>

// main.c's sb_* string building (sbuf, sb_add, sb_num), here with a local buffer.
static char sbuf[256]; static int slen;
static void sb_reset(void) { slen = 0; sbuf[0] = 0; }
static void sb_add(const char *s) { while (*s && slen < 254) sbuf[slen++] = *s++; sbuf[slen] = 0; }
static void sb_num(int v) {
    char tmp[12]; int n = 0;
    if (v == 0) tmp[n++] = '0';
    if (v < 0) { sb_add("-"); v = -v; }
    while (v > 0) { tmp[n++] = (char)('0' + v % 10); v /= 10; }
    while (n) { char c[2] = {tmp[--n], 0}; sb_add(c); }
}
// strcat into a fixed buffer, cut off at its end.
static void cat(char *dst, size_t cap, const char *s) {
    size_t n = strlen(dst);
    while (*s && n + 1 < cap) dst[n++] = *s++;
    dst[n] = 0;
}

void coach_reset(Session *s) { s->coach.n = 0; s->coach.active = false; s->coach.chars = 0; s->coach.title[0] = s->coach.text[0] = 0; }

void coach_once(Session *s, int bit, int x, int y) {
    Coach *c = &s->coach;
    if (s->tipsOff || bit < 0 || bit >= 16 || (s->seen & (1u << bit)) || c->n >= 20) return;
    s->seen |= (uint16_t)(1u << bit);
    c->q[c->n++] = (CoachItem){(uint8_t)bit, (int8_t)x, (int8_t)y};
}
void coach_force(Session *s, int id) {
    Coach *c = &s->coach;
    if (c->n >= 20) return;
    c->q[c->n++] = (CoachItem){(uint8_t)id, 0, 0};
}
void coach_enemy_tips(Session *s) {
    const Game *g = &s->g;
    bool has[E_COUNT] = {false};
    for (int i = 0; i < g->nPlan; i++) if (g->plan[i].type < E_COUNT) has[g->plan[i].type] = true;
    for (int t = 0; t < E_COUNT; t++) if (has[t]) coach_once(s, SEEN_ENEMY + t, 0, 0);
    // Icebergs get their own tip the first time one is in the water.
    for (int x = 0; x < BW; x++)
        if (g->water[x].id) { coach_once(s, SEEN_BLOCK, x, WATER_ROW); return; }
}
void coach_notice_builds(Session *s) {
    const EventLog *l = &s->dayLog;
    for (int i = 0; i < l->n; i++) {
        const Event *e = &l->e[i];
        if (e->type != EV_MERGE || e->tile.tier != 1) continue;
        int fx = -1, fy = -1;
        for (int y = 0; y < BH; y++) for (int x = 0; x < BW; x++) if (s->g.board[y][x].id == e->tile.id) { fx = x; fy = y; }
        coach_once(s, SEEN_FAMILY + e->tile.kind, fx, fy);
    }
}

static void coach_build(Session *s) {
    Coach *c = &s->coach;
    const Game *g = &s->g;
    int id = c->cur.id;
    char *T = c->title;
    size_t TC = sizeof c->title;
    T[0] = 0;
    sb_reset();
    if (id == SEEN_WELCOME) {
        cat(T, TC, "Defend the "); cat(T, TC, BASE_NAME); cat(T, TC, "!");
        sb_add("A picks a tile, a direction swaps it. Match 3 to build a defender. Push a tile off an edge to toss it.");
    } else if (id == SEEN_DOOR) {
        cat(T, TC, "Doors and windows");
        sb_add("Top wall: the next tile for each column. Windows show it. Doors let you use it: A, then DOWN. Door hits x2.");
    } else if (id >= COACH_EVENT) {
        int e = id - COACH_EVENT;
        if (e >= EVT_COUNT) e = EVT_NONE;
        cat(T, TC, "This week: "); cat(T, TC, EVENT_NAME[e]);
        if (e == EVT_BOUNTY) { sb_add("Chests pay "); sb_num(game_bounty_pct(g)); sb_add("% more and you get 1 extra move each day."); }
        else sb_add(EVENT_TEXT[e]);
        sb_add(" Lasts until the boss on day ");
        sb_num((g->day + WEEK - 1) / WEEK * WEEK); sb_add(" is beaten.");
    } else if (id == SEEN_BLOCK) {
        cat(T, TC, BLOCK_NAME); cat(T, TC, "s in "); cat(T, TC, WATER_THE);
        sb_add("They slow mice. Move them LEFT/RIGHT; match 3 to level up. Push an ");
        sb_add(BUILT_NAME[K_FROST]); sb_add(" DOWN into the water to make one.");
    } else if (id == SEEN_MOVES) {
        cat(T, TC, "Moves each day");
        sb_add("Defend well, get more moves: 10 after a perfect night, 9 if you lose 1 heart, 8 for 2, otherwise 7.");
    } else if (id == SEEN_HEAL) {
        cat(T, TC, "Patch it up");
        sb_add("Pick a "); sb_add(RAW_NAME[K_SENTRY]); sb_add(" in the top row and press UP for +1 heart, even past your max (up to 25). It costs a move.");
    } else if (id >= SEEN_FAMILY && id < SEEN_FAMILY + K_COUNT) {
        int k = id - SEEN_FAMILY;
        cat(T, TC, BUILT_NAME[k]); cat(T, TC, " - "); cat(T, TC, ROLE_SHORT[k]);
        static const char *TXT[K_COUNT] = {
            "Hits any mouse on it or in the 8 cells around it. Higher levels shoot faster.",
            "Fires left and right along its whole row.",
            "Shoots down its whole column and out over the water. Line it up with the mice.",
            "Mice walking over it slow down. Pair it with shooters.",
            "Press A twice to open it for moves. Merge 3 chests to upgrade: a Silver Chest gives 50!"};
        sb_add(TXT[k]);
    } else {
        int e = id - SEEN_ENEMY;
        if (e < 0 || e >= E_COUNT) e = 0;
        cat(T, TC, "New enemy: "); cat(T, TC, ENEMY_NAME[e]);
        static const char *TXT[E_COUNT] = {
            "At night they swim up the columns marked at the bottom. Each one that reaches the wall costs 1 heart.",
            "Twice as fast as a Mouse and just as tough. Each one that gets through costs half a heart.",
            "Armored: takes 4 Tower Cat hits, or 2 from any other cat. Costs 1.5 hearts if it gets through.",
            "Every 7th night, alone and slow. Killed or at the wall, it bursts into many mice. Beat it for a reward."};
        sb_add(TXT[e]);
    }
    c->text[0] = 0;
    cat(c->text, sizeof c->text, sbuf);
}

static void show_next(Session *s) {
    Coach *c = &s->coach;
    if (c->n == 0) { c->active = false; return; }
    c->cur = c->q[0];
    for (int i = 1; i < c->n; i++) c->q[i - 1] = c->q[i];
    c->n--;
    c->active = true;
    c->chars = 0;
    coach_build(s);
}

bool coach_frame(Session *s, const Input *in) {
    Coach *c = &s->coach;
    if (!c->active && c->n > 0 && !s->anim.animating && s->g.phase != PH_NIGHT) show_next(s);
    if (!c->active) return false;
    int len = (int)strlen(c->text);
    if (c->chars < len) {
        c->chars++;
        if (c->chars % 4 == 0 && c->text[c->chars - 1] != ' ' && s->nSfx < (int)sizeof s->sfx) s->sfx[s->nSfx++] = SFX_TALK;
    }
    // The two touch buttons are A and SELECT: a touch-only player can read every tip and turn tips off.
    uint16_t pressed = in->pressed;
    if (in->touch == TA_COACH_NEXT) pressed |= BTN_A;
    else if (in->touch == TA_COACH_OFF) pressed |= BTN_SELECT;
    if (pressed & BTN_SELECT) {
        s->tipsOff = 1;
        int k = 0;   // the tips go, the week's announcement stays
        for (int i = 0; i < c->n; i++) if (c->q[i].id >= COACH_EVENT) c->q[k++] = c->q[i];
        c->n = k;
        s->wantSave = true;
        show_next(s);
        return true;
    }
    if (pressed & (BTN_A | BTN_B)) {
        if (c->chars < len) c->chars = len;
        else {
            if (s->nSfx < (int)sizeof s->sfx) s->sfx[s->nSfx++] = SFX_MENU;
            show_next(s);
        }
    }
    return true;
}

CoachSpot coach_spot(const Session *s) {
    CoachSpot sp;
    memset(&sp, 0, sizeof sp);
    const Coach *c = &s->coach;
    if (!c->active) return sp;
    int id = c->cur.id, x = c->cur.x, y = c->cur.y;
    if (id == SEEN_DOOR) {
        sp.kind = 1; sp.x0 = x; sp.x1 = x + 1; sp.y0 = WALL_ROW; sp.y1 = WALL_ROW + 1;
    } else if (id >= SEEN_FAMILY && id < SEEN_FAMILY + K_COUNT && y >= 0) {
        int8_t xs[49], ys[49];
        int n = game_range(&s->g, x, y, xs, ys);
        for (int i = 0; i < n && sp.nCells < 35; i++) { sp.cx[sp.nCells] = xs[i]; sp.cy[sp.nCells] = ys[i]; sp.nCells++; }
        if (sp.nCells) sp.kind = 2;
    } else if (id == SEEN_BLOCK) {
        sp.kind = 1; sp.x0 = x; sp.x1 = x + 1; sp.y0 = y; sp.y1 = y + 1;
    } else if (id >= SEEN_ENEMY && id < SEEN_MOVES) {   // the water row the mice come from
        sp.kind = 1; sp.x0 = 0; sp.x1 = BW; sp.y0 = WATER_ROW; sp.y1 = WATER_ROW + 1;
    }
    return sp;
}
