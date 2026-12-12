// Bottom-screen layout and text (no drawing, no platform calls).
#include "dash_text.h"
#include "texts.h"
#include <stdio.h>
#include <string.h>

enum { MARGIN = 8, BTN_H = 34, GAP = 6, SCR_W = 320, SCR_H = 240 };

// ---- Buttons -----------------------------------------------------------------------

static void put(TouchButton *out, int *n, int max, int x, int y, int w, int h, uint8_t action) {
    if (*n >= max) return;
    out[(*n)++] = (TouchButton){(int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h, action};
}

// `items` buttons in TITLE_COLS columns under y0, in item order; the action is TA_TITLE0 + index. The session's
// title navigation walks the same grid.
static void menu_grid(TouchButton *out, int *n, int max, int items, int y0) {
    int w = (SCR_W - 2 * MARGIN - (TITLE_COLS - 1) * GAP) / TITLE_COLS;
    for (int i = 0; i < items; i++)
        put(out, n, max, MARGIN + (i % TITLE_COLS) * (w + GAP), y0 + (i / TITLE_COLS) * (BTN_H + GAP), w, BTN_H,
            (uint8_t)(TA_TITLE0 + i));
}

int dash_tip_shows(const Session *s) { return s->screen == SCR_PLAY && s->coach.active && s->g.phase != PH_OVER; }

int dash_buttons(const Session *s, TouchButton *out, int max) {
    int n = 0;
    const int y = SCR_H - MARGIN - BTN_H;
    if (s->screen == SCR_TITLE) menu_grid(out, &n, max, TITLE_ITEMS, DASH_SCORES_BOTTOM + 2);
    else if (s->screen == SCR_PAUSE) menu_grid(out, &n, max, PAUSE_ITEMS, 70);
    else if (s->screen == SCR_HELP || s->screen == SCR_SAMPLE) {   // How to Play and the gallery: the page, and the way back
        const int w = (SCR_W - 2 * MARGIN - 2 * GAP) / 3;
        put(out, &n, max, MARGIN, y, w, BTN_H, TA_PAGE_PREV);
        put(out, &n, max, MARGIN + w + GAP, y, w, BTN_H, TA_BACK);
        put(out, &n, max, MARGIN + 2 * (w + GAP), y, w, BTN_H, TA_PAGE_NEXT);
    }
    else if (s->screen != SCR_PLAY) return 0;
    else if (dash_tip_shows(s)) {   // a tip shows: only its two buttons (the rest are swallowed)
        put(out, &n, max, MARGIN, y, 150, BTN_H, TA_COACH_NEXT);
        put(out, &n, max, MARGIN + 150 + GAP, y, SCR_W - 2 * MARGIN - 150 - GAP, BTN_H, TA_COACH_OFF);
    }
    else switch (s->g.phase) {
    case PH_DAY:
        put(out, &n, max, 8, y, 80, BTN_H, TA_UNDO);
        put(out, &n, max, 94, y, 132, BTN_H, TA_NIGHT);
        put(out, &n, max, 232, y, 80, BTN_H, TA_MENU);
        break;
    case PH_NIGHT: {
        static const uint8_t act[4] = {TA_SPEED1, TA_SPEED2, TA_SPEED4, TA_MENU};
        for (int i = 0; i < 4; i++) put(out, &n, max, 8 + i * 78, y, 70, BTN_H, act[i]);
        break;
    }
    case PH_PERK: {
        int k = s->g.nOffered > 3 ? 3 : s->g.nOffered;
        for (int i = 0; i < k; i++)
            put(out, &n, max, MARGIN, y - (k - 1 - i) * (BTN_H + GAP), SCR_W - 2 * MARGIN, BTN_H, (uint8_t)(TA_PERK0 + i));
        break;
    }
    case PH_PLACE: {   // START does nothing while placing (as on the GBA), so no Menu button: the D-pad and A instead
        static const uint8_t dir[4] = {TA_LEFT, TA_UP, TA_DOWN, TA_RIGHT};
        for (int i = 0; i < 4; i++) put(out, &n, max, 8 + i * 78, y - BTN_H - GAP, 70, BTN_H, dir[i]);
        put(out, &n, max, MARGIN, y, SCR_W - 2 * MARGIN, BTN_H, TA_PLACE);
        break;
    }
    default:   // game over: the menu button, which goes to the title
        put(out, &n, max, 232, y, 80, BTN_H, TA_MENU);
        break;
    }
    return n;
}

uint8_t dash_hit(const Session *s, int tx, int ty) {
    TouchButton b[DASH_MAX_BUTTONS];
    int n = dash_buttons(s, b, DASH_MAX_BUTTONS);
    for (int i = 0; i < n; i++)
        if (tx >= b[i].x && tx < b[i].x + b[i].w && ty >= b[i].y && ty < b[i].y + b[i].h) return b[i].action;
    return TA_NONE;
}

const char *dash_button_label(const Session *s, uint8_t action, char *out, int cap) {
    if (action >= TA_TITLE0) {
        int i = action - TA_TITLE0;
        if (s->screen == SCR_PAUSE) {
            switch (i) {
            case PI_RESUME: return "Resume";
            case PI_HELP: return "Help";
            case PI_MUSIC: snprintf(out, (size_t)cap, "Music: %s", s->musicOff ? "off" : "on"); return out;
            case PI_TIPS: snprintf(out, (size_t)cap, "Tips: %s", s->tipsOff ? "off" : "on"); return out;
            default: return "Title";
            }
        }
        switch (i) {
        case TI_CONTINUE: return "Continue";
        case TI_NEW: return "New game";
        case TI_HELP: return "How to play";
        case TI_TIPS: snprintf(out, (size_t)cap, "Tips: %s", s->tipsOff ? "off" : "on"); return out;
        case TI_SOUND: snprintf(out, (size_t)cap, "Sound: %s", s->soundOff ? "off" : "on"); return out;
        default: snprintf(out, (size_t)cap, "Music: %s", s->musicOff ? "off" : "on"); return out;
        }
    }
    if (action >= TA_PERK0 && action <= TA_PERK2) {
        const Offer *o = &s->g.offered[action - TA_PERK0];
        if (o->perk == P_PLACE) {
            const char *nm = o->kind == K_ICEBERG ? BLOCK_NAME : o->kind < K_COUNT ? BUILT_NAME[o->kind] : "?";
            if (o->kind == K_CACHE) snprintf(out, (size_t)cap, "%s", o->tier <= MAX_TIER ? CHEST_NAME[o->tier] : "Chest");
            else snprintf(out, (size_t)cap, "Place %s %s", nm, roman(o->tier));
        } else if (o->perk == P_HEARTS) snprintf(out, (size_t)cap, "%s +%d", PERK_TITLE[P_HEARTS], o->tier);
        else snprintf(out, (size_t)cap, "%s", o->perk < P_COUNT ? PERK_TITLE[o->perk] : "?");
        return out;
    }
    switch (action) {
    case TA_BACK: return "Back";
    case TA_PAGE_PREV: return "Prev";
    case TA_PAGE_NEXT: return "Next";
    case TA_LEFT: return "Left";
    case TA_UP: return "Up";
    case TA_DOWN: return "Down";
    case TA_RIGHT: return "Right";
    case TA_PLACE: return "Place here";
    case TA_UNDO: return "Undo";
    case TA_NIGHT: return "Start night";
    case TA_MENU: return s->screen == SCR_PLAY && s->g.phase == PH_OVER ? "Title" : "Menu";
    case TA_SPEED1: return "1x";
    case TA_SPEED2: return "2x";
    case TA_SPEED4: return "4x";
    case TA_COACH_NEXT: return "Next";
    case TA_COACH_OFF: return "Tips off";
    }
    return "";
}

int dash_button_on(const Session *s, uint8_t action) {
    if (action == TA_SPEED1) return s->speed == 1;
    if (action == TA_SPEED2) return s->speed == 2;
    if (action == TA_SPEED4) return s->speed == 4;
    if (action >= TA_PERK0 && action <= TA_PERK2) return s->perkSel == action - TA_PERK0;
    if (action >= TA_TITLE0 && s->screen == SCR_TITLE) return s->titleSel == action - TA_TITLE0;
    if (action == TA_PLACE) return 1;   // the main button, like Start night
    return action == TA_NIGHT;
}

int dash_button_enabled(const Session *s, uint8_t action) {
    if (action == TA_UNDO) return s->canUndo;
    if (s->screen == SCR_TITLE && action == TA_TITLE0 + TI_CONTINUE) return s->hasGame;
    if (action == TA_PAGE_PREV) return s->screen == SCR_HELP ? s->helpPage > 0 : s->samplePage > 0;
    if (action == TA_PAGE_NEXT) return s->screen == SCR_HELP ? s->helpPage < HELP_PAGES - 1 : s->samplePage < SAMPLE_PAGES - 1;
    if ((action == TA_UP || action == TA_DOWN) && s->screen == SCR_PLAY) return s->g.pending.kind != K_ICEBERG;   // an iceberg only goes in the water
    return 1;
}

// A banner line holds about this many characters of the system font at the banner's size (a safe low estimate:
// the text wraps on words), and each further line adds BANNER_LINE_H pixels.
enum { BANNER_CHARS = 38, BANNER_LINE_H = 17 };

int dash_banner_h(const Session *s) {
    int len = (int)strlen(s->msg);
    int lines = (len + BANNER_CHARS - 1) / BANNER_CHARS;
    return lines <= 1 ? DASH_BANNER_H : DASH_BANNER_H + (lines - 1) * BANNER_LINE_H;
}

int dash_banner_y(const Session *s) {
    if (s->msgTimer <= 0 || !s->msg[0] || s->screen != SCR_PLAY || s->g.phase == PH_OVER) return -1;
    int h = dash_banner_h(s);
    int y = 170 + DASH_BANNER_H - h;   // the bottom stays just above the day and night buttons; a tall one grows up
    if (s->g.phase == PH_PERK || s->g.phase == PH_PLACE) {   // the reward buttons stack up from the bottom: sit just above them
        TouchButton b[DASH_MAX_BUTTONS];
        int n = dash_buttons(s, b, DASH_MAX_BUTTONS);
        for (int i = 0; i < n; i++) if (b[i].y - h - 4 < y) y = b[i].y - h - 4;
    }
    return y < 0 ? 0 : y;
}

int dash_boss_hp(const Session *s) {
    const Game *g = &s->g;
    if (g->phase != PH_NIGHT) return -1;
    const Enemy *boss = NULL;   // the last one, as the GBA's side panel picks it
    for (int i = 0; i < g->nEnemies && i < MAX_ENEMIES; i++) if (g->enemies[i].type == E_BOSS) boss = &g->enemies[i];
    return boss ? (int)((boss->hp + 255) >> 8) : -1;
}

const char *dash_hint_text(const Session *s) {
    if (s->msgTimer > 0 || s->hintDir < 0 || s->g.phase == PH_NIGHT || s->g.phase == PH_PLACE) return NULL;
    return s->hintDir == D_RIGHT ? "Hint: press A, then RIGHT" : "Hint: press A, then DOWN";
}

const char *dash_menu_text(int id, int variant) {
    switch (id) {
    case DM_SCORES: return "Scores to Beat";
    case DM_TITLE_HINT0: return "UP/DOWN, then A - or tap";
    case DM_TITLE_HINT1: return "SELECT: gallery";
    case DM_PAUSED: return "Paused";
    case DM_PAUSE_HINT0: return "A: resume  B: save & quit  R: how to play";
    case DM_PAUSE_HINT1: return "SELECT: tips  L: music  START: resume";
    case DM_PLACE_TITLE: return "Place your reward";
    case DM_PLACE_HINT: return variant ? "LEFT/RIGHT: move   A: place here" : "D-pad: move   A: place here";
    case DM_OVER_HINT: return "A: back to title";
    case DM_OVER_BEST: return "Your best runs";
    case DM_YOU: return "You";
    case DM_SUM_MICE: return "Mice beaten";
    case DM_SUM_KINGS: return "Rat Kings beaten";
    case DM_SUM_MERGES: return "Merges";
    case DM_SUM_COMBO: return "Best combo";
    case DM_SUM_HEARTS: return "Hearts lost";
    case DM_SUM_CAT: return "Best cat";
    case DM_NONE_YET: return "none yet";
    case DM_NONE: return "none";
    case DM_REWARD_HEAD: return "%s beaten! Choose a reward";
    case DM_REWARD_HINT: return "Tap a reward to select it, tap again to take it";
    case DM_OVER_HEAD: return "The %s has fallen";
    }
    return "";
}

void dash_help_footer(const Session *s, char *out, int cap) {
    int page = s->helpPage < HELP_PAGES ? s->helpPage : HELP_PAGES - 1;
    snprintf(out, (size_t)cap, "%s %d/%d %s     B: back", page > 0 ? "<" : " ", page + 1, HELP_PAGES, page < HELP_PAGES - 1 ? ">" : " ");
}

// ---- Text --------------------------------------------------------------------------

typedef struct { char *p; int cap, n; } Buf;
static void add(Buf *b, const char *t) {
    while (*t && b->n < b->cap - 1) b->p[b->n++] = *t++;
    if (b->cap > 0) b->p[b->n] = 0;
}
static void addnum(Buf *b, int v) { char t[16]; snprintf(t, sizeof t, "%d", v); add(b, t); }

// The GBA's describe_cursor, with its "Name: detail" line split at the colon.
void dash_cursor_text(const Session *s, char *title, int titleCap, char *body, int bodyCap) {
    Buf T = {title, titleCap, 0}, B = {body, bodyCap, 0};
    if (titleCap > 0) title[0] = 0;
    if (bodyCap > 0) body[0] = 0;
    const Game *g = &s->g;
    int cx = s->cx, cy = s->cy;
    if (cx < 0 || cx >= BW) return;
    if (g->phase == PH_PLACE) {
        const Tile *p = &g->pending;
        add(&T, "Place");
        add(&B, "Put ");
        if (p->kind == K_CACHE) add(&B, CHEST_NAME[p->tier <= MAX_TIER ? p->tier : 0]);
        else {
            add(&B, p->kind == K_ICEBERG ? BLOCK_NAME : p->kind < K_COUNT ? BUILT_NAME[p->kind] : "?");
            add(&B, " "); add(&B, roman(p->tier));
        }
        add(&B, " here: A");
        return;
    }
    if (cy == WALL_ROW) {
        Tile n = g->next[cx];
        const char *name = n.kind >= K_COUNT ? "?" : n.tier ? BUILT_NAME[n.kind] : RAW_NAME[n.kind];
        if (g->wall[cx] == W_WALL) { add(&T, "Wall"); add(&B, "next tile is hidden"); }
        else if (g->wall[cx] == W_WINDOW) { add(&T, "Window"); add(&B, name); add(&B, " is next"); }
        else { add(&T, "Door"); add(&B, name); add(&B, " - A, DOWN"); }
        return;
    }
    if (cy == WATER_ROW) {
        Tile w = g->water[cx];
        if (!w.id) { add(&T, WATER_NAME); add(&B, "drop an "); add(&B, BUILT_NAME[K_FROST]); add(&B, " in"); }
        else {
            add(&T, BLOCK_NAME); add(&T, " "); add(&T, roman(w.tier));
            add(&B, "-"); addnum(&B, game_iceberg_slow(g, w.tier)); add(&B, "% speed");
        }
        return;
    }
    if (cy < 0 || cy >= BH) return;
    Tile tl = g->board[cy][cx];
    if (!tl.id || tl.kind >= K_COUNT) return;
    if (tl.tier == 0) {
        add(&T, RAW_NAME[tl.kind]);
        if (tl.kind == K_SENTRY && cy == 0 && g->wall[cx] != W_DOOR) add(&B, "push UP for +1 heart");
        else { add(&B, "> "); add(&B, BUILT_NAME[tl.kind]); add(&B, " ("); add(&B, ROLE_SHORT[tl.kind]); add(&B, ")"); }
        return;
    }
    if (tl.kind == K_CACHE) add(&T, CHEST_NAME[tl.tier <= MAX_TIER ? tl.tier : 0]);
    else { add(&T, BUILT_NAME[tl.kind]); add(&T, " "); add(&T, roman(tl.tier)); }
    switch (tl.kind) {
    case K_SENTRY: add(&B, "hits around"); break;
    case K_LAUNCHER: add(&B, "fires along row"); break;
    case K_LANCER: add(&B, "shoots column"); break;
    case K_FROST: add(&B, "-"); addnum(&B, game_frost_slow(g, tl.tier)); add(&B, "% speed"); break;
    default: add(&B, "A,A +"); addnum(&B, game_cache_moves(g, tl.tier)); break;
    }
}

void dash_night_stats(const Session *s, int *left, int *total, int perType[E_COUNT]) {
    const Game *g = &s->g;
    for (int i = 0; i < E_COUNT; i++) perType[i] = 0;
    for (int i = 0; i < g->nEnemies; i++) if (g->enemies[i].type < E_COUNT) perType[g->enemies[i].type]++;
    for (int i = g->nextSpawn; i < g->nPlan && i < MAX_PLAN; i++) if (g->plan[i].type < E_COUNT) perType[g->plan[i].type]++;
    *left = g->nEnemies + (g->nPlan > g->nextSpawn ? g->nPlan - g->nextSpawn : 0);
    *total = g->nPlan > *left ? g->nPlan : *left;   // a night set up without a plan still shows its mice
}
