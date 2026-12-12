// Plain menu screens, the GBA's wording on the 3DS screens. Reads the Session, never changes it.
#include "menus.h"
#include <3ds.h>
#include <stdio.h>
#include <string.h>
#include "audio.h"
#include "dash.h"
#include "dash_text.h"
#include "fieldview.h"
#include "texts.h"

#define Z 0.5f
#define SMALL 0.50f
#define BODY 0.56f
#define HEAD 0.68f

static C2D_Font font;
static C2D_TextBuf buf;

static const u32 INK = 0xFF553D2D, DIM = 0xFF8A7A66, CARD = 0xFFF2FBFF, ACCENT = 0xFF1C6AC0, WHITE = 0xFFFFFFFF;

void menus_init(C2D_Font f) {
    font = f;
    buf = C2D_TextBufNew(4096);
}

void menus_exit(void) {
    if (buf) C2D_TextBufDelete(buf);
    buf = NULL; font = NULL;
}

// ---- Primitives ----------------------------------------------------------------------

static void rrect(float x, float y, float w, float h, float r, u32 c) { dash_rrect(x, y, w, h, r, c); }

// Text with its top at y; align is 0, C2D_AlignCenter or C2D_AlignRight; wrap > 0 wraps at that width.
static void text(const char *str, float x, float y, float scale, u32 color, u32 align, float wrap) {
    C2D_Text t;
    C2D_TextFontParse(&t, font, buf, str);
    C2D_TextOptimize(&t);
    if (wrap > 0) C2D_DrawText(&t, C2D_WithColor | C2D_WordWrap | align, x, y, Z, scale, scale, color, wrap);
    else C2D_DrawText(&t, C2D_WithColor | align, x, y, Z, scale, scale, color);
}

// The width a text takes at this scale.
static float text_w(const char *str, float scale) {
    C2D_Text t;
    C2D_TextFontParse(&t, font, buf, str);
    float w, h;
    C2D_TextGetDimensions(&t, scale, scale, &w, &h);
    return w;
}

// A label on a dark pill, centred on cx: readable over the field.
static void pill(const char *str, float cx, float y, float scale) {
    float w = text_w(str, scale) + 20;
    rrect(cx - w / 2 - 1.5f, y - 1.5f, w + 3, 20, 10, 0xFF2D3D55);
    rrect(cx - w / 2, y, w, 17, 8.5f, 0xFF4A3A2A);
    text(str, cx, y + 1.5f, scale, WHITE, C2D_AlignCenter, 0);
}

static void light_background(void) {
    u32 top = C2D_Color32(0xFB, 0xF3, 0xE2, 255), bot = C2D_Color32(0xEF, 0xE2, 0xC8, 255);
    C2D_DrawRectangle(0, 0, Z, 320, 240, top, top, bot, bot);
}

// ---- Top screen: the title -------------------------------------------------------------

// "Scores to Beat": the rivals and the player's best runs, merged by day (the GBA's draw_title), in a panel at the top
// of the bottom screen: three to a column, best first, down the left column and on to the right one.
static void scores(const Session *s) {
    rrect(8, 4, 304, DASH_SCORES_BOTTOM - 6, 10, CARD);
    text(dash_menu_text(DM_SCORES, 0), 160, 6, BODY, ACCENT, C2D_AlignCenter, 0);
    int shown = 0, ri = 0, pi = 0;
    char t[32];
    while (shown < 6) {
        bool player = pi < 5 && s->runs[pi] > 0 && (ri >= 6 || s->runs[pi] >= RIVAL_DAY[ri]);
        if (!player && ri >= 6) break;
        float lx = shown < 3 ? 18.0f : 166.0f, rx = shown < 3 ? 150.0f : 298.0f, ly = 23.0f + (float)(shown % 3) * 15.0f;
        u32 c = player ? ACCENT : INK;
        snprintf(t, sizeof t, "%d. %s", shown + 1, player ? dash_menu_text(DM_YOU, 0) : RIVAL_NAME[ri]);
        text(t, lx, ly, SMALL, c, 0, 0);
        snprintf(t, sizeof t, "Day %d", player ? s->runs[pi] : RIVAL_DAY[ri]);
        text(t, rx, ly, SMALL, c, C2D_AlignRight, 0);
        if (player) pi++; else ri++;
        shown++;
    }
}

// The title's top screen: the living field (the saved run's board, or a demo) under the logo.
static void title_top(const Session *s) {
    fieldview_draw_title(s);
    dash_logo(50, 2);
    pill("Match-3 Tower Defense", 200, 96, SMALL + 0.04f);
    pill("Cats vs Mice", 200, 216, SMALL + 0.04f);
}

static void reward_top(const Session *s);   // the reward choice, further down with its bottom screen

bool menus_draw_top(const Session *s) {
    if (!buf) return false;
    C2D_TextBufClear(buf);   // once a frame, here: menus_draw_bottom adds to the same buffer
    if (s->screen == SCR_TITLE || (s->screen == SCR_HELP && s->helpReturn == SCR_TITLE)) { title_top(s); return true; }
    if (s->screen == SCR_SAMPLE) { fieldview_draw_sample(s); return true; }
    if (s->screen == SCR_PLAY && s->g.phase == PH_PERK && !s->anim.animating && !s->coach.active) { reward_top(s); return true; }
    return false;
}

// ---- Bottom screen -------------------------------------------------------------------

static void title_bottom(const Session *s) {
    scores(s);
#ifdef SCRIPT   // the script build shows the frame cost on the title, as on the gallery and at night
    { char ft[64]; menus_frame_times(ft, sizeof ft); text(ft, 160, 228, SMALL * 0.8f, DIM, C2D_AlignCenter, 0); }
#endif
    text(dash_menu_text(DM_TITLE_HINT0, 0), 160, 196, SMALL, DIM, C2D_AlignCenter, 0);
    text(dash_menu_text(DM_TITLE_HINT1, 0), 160, 214, SMALL, DIM, C2D_AlignCenter, 0);
}

// The sound line under the readout: where the audio thread runs and how often it fell behind, or that there is none.
static void sound_line(char *out, size_t n) {
    AudioStats a = audio_stats();
    if (!audio_available()) snprintf(out, n, "no sound (no DSP firmware)");
    else snprintf(out, n, "sound: core %d   underruns %u", a.core, (unsigned)a.underruns);
}

void menus_frame_times(char *out, size_t n) {
    snprintf(out, n, "Frame: CPU %.1f ms   GPU %.1f ms", (double)C3D_GetProcessingTime(), (double)C3D_GetDrawingTime());
}

// The effects page: what is showing, what A plays next, the event whose weather runs, and this frame's cost.
static void sample_fx_bottom(const Session *s) {
    static const char *const FXE[FXE_COUNT] = {"Merge", "Chest opens, coins fly up", "Bonus moves", "Toss into the sea", "Yarn into the wall: heart",
        "Push (a swap)", "Undo: the rewind blur", "A new board drops in", "Earthquake dawn shuffle", "Mice poof", "Mice bite the wall",
        "Rat King bursts", "Tower Cat shot", "Gun Cat shot", "Archer Cat shot", "Ice Cat shot"};
    char t[96];
    snprintf(t, sizeof t, "< %d/%d >  Effects", s->samplePage + 1, SAMPLE_PAGES);
    text(t, 160, 40, SMALL, DIM, C2D_AlignCenter, 0);
    snprintf(t, sizeof t, "Showing: %s", s->fxShown ? FXE[s->fxShown - 1] : "(nothing yet)");
    text(t, 160, 54, BODY, INK, C2D_AlignCenter, 0);
    snprintf(t, sizeof t, "A plays next: %s", FXE[s->fxNext % FXE_COUNT]);
    text(t, 160, 74, SMALL, INK, C2D_AlignCenter, 0);
    snprintf(t, sizeof t, "Event: %s (%d/%d)", s->fxEvent && s->fxEvent < EVT_COUNT ? EVENT_NAME[s->fxEvent] : "None", s->fxEvent + 1, EVT_COUNT);
    text(t, 160, 92, BODY, INK, C2D_AlignCenter, 0);
    menus_frame_times(t, sizeof t);
    text(t, 160, 114, SMALL, INK, C2D_AlignCenter, 0);
    sound_line(t, sizeof t);
    text(t, 160, 128, SMALL, DIM, C2D_AlignCenter, 0);
    text("A: play the next effect   UP/DOWN: event", 160, 146, SMALL, DIM, C2D_AlignCenter, 0);
    text("L: idle   R: 240 mice   LEFT: page", 160, 162, SMALL, DIM, C2D_AlignCenter, 0);
    text("B: back to the title", 160, 178, SMALL, DIM, C2D_AlignCenter, 0);
}

// The gallery: the page, the idle setting, and this frame's cost (citro3d's own timers, ms).
static void sample_bottom(const Session *s) {
    static const char *const PAGE[SAMPLE_PAGES] = {"Tower Cats I-IV", "Gun Cats I-IV", "Archer Cats I-IV", "Ice Cats I-IV",
                                                   "Chests I-IV and the raw tiles", "Icebergs I-IV", "Mouse, Shrew, Rat, Rat King", "Effects"};
    char t[96];
    text("Gallery", 160, 6, 0.9f, INK, C2D_AlignCenter, 0);
    rrect(6, 36, 308, 156, 10, CARD);
    if (s->samplePage == SAMPLE_PAGE_FX && !s->sampleCrowd) { sample_fx_bottom(s); return; }
    if (s->sampleCrowd) text("The crowd", 160, 42, BODY, INK, C2D_AlignCenter, 0);
    else {
        snprintf(t, sizeof t, "%s %d/%d %s", s->samplePage > 0 ? "<" : " ", s->samplePage + 1, SAMPLE_PAGES, s->samplePage < SAMPLE_PAGES - 1 ? ">" : " ");
        text(t, 160, 42, SMALL, DIM, C2D_AlignCenter, 0);
        text(PAGE[s->samplePage], 160, 58, BODY, INK, C2D_AlignCenter, 0);
    }
    text(s->idleFull ? "Idle: full (breathing, tail, ears)" : "Idle: blinking only", 160, 78, BODY, INK, C2D_AlignCenter, 0);
    int n = s->sampleCrowd ? MAX_ENEMIES + SAMPLE_KINGS : s->samplePage == SAMPLE_PAGE_MICE ? 8 : 0;
    snprintf(t, sizeof t, "Mice walking: %d", n);
    text(t, 160, 96, BODY, INK, C2D_AlignCenter, 0);
    menus_frame_times(t, sizeof t);
    strncat(t, "   (16.7 = 60 fps)", sizeof t - strlen(t) - 1);
    text(t, 160, 116, SMALL * 0.84f, INK, C2D_AlignCenter, 0);   // (smaller: it must stay inside the card)
    sound_line(t, sizeof t);
    text(t, 160, 130, SMALL, DIM, C2D_AlignCenter, 0);
    text("LEFT/RIGHT: page    A: pop (chests: open)", 160, 148, SMALL, DIM, C2D_AlignCenter, 0);
    text("L: idle    R: 240 mice and 2 Rat Kings", 160, 164, SMALL, DIM, C2D_AlignCenter, 0);
    text("B: back to the title", 160, 178, SMALL, DIM, C2D_AlignCenter, 0);
}

// The run at a glance, the dashboard's way: day or night with its icon, the hearts, the moves (by day).
static void pause_status(const Game *g) {
    rrect(8, 38, 304, 26, 10, CARD);
    bool night = g->phase == PH_NIGHT;
    char t[32];
    dash_icon(night ? DASH_ICON_MOON : DASH_ICON_SUN, 16, 42, 18);
    snprintf(t, sizeof t, "%s %d", night ? "Night" : "Day", g->day);
    text(t, 38, 43, BODY, INK, 0, 0);
    dash_icon(DASH_ICON_HEART, 118, 44, 14);
    snprintf(t, sizeof t, "%d%s / %d", g->hearts / 2, g->hearts & 1 ? ".5" : "", g->maxHearts / 2);
    text(t, 136, 43, BODY, INK, 0, 0);
    if (!night) {
        snprintf(t, sizeof t, "%d moves", g->moves);
        text(t, 304, 43, BODY, INK, C2D_AlignRight, 0);
        dash_icon(DASH_ICON_MOVES, 304 - text_w(t, BODY) - 22, 42, 18);
    }
}

static void pause_bottom(const Session *s) {
    text(dash_menu_text(DM_PAUSED, 0), 160, 8, 0.9f, INK, C2D_AlignCenter, 0);
    pause_status(&s->g);
    text(dash_menu_text(DM_PAUSE_HINT0, 0), 160, 192, SMALL, DIM, C2D_AlignCenter, 0);
    text(dash_menu_text(DM_PAUSE_HINT1, 0), 160, 210, SMALL, DIM, C2D_AlignCenter, 0);
}

static void help_bottom(const Session *s) {
    int page = s->helpPage < HELP_PAGES ? s->helpPage : HELP_PAGES - 1;
    rrect(6, 6, 308, 186, 10, CARD);
    text(HELP_TITLE[page], 16, 12, HEAD, INK, 0, 0);
    text(HELP_TEXT[page], 16, 40, BODY, INK, 0, 288);
    char t[48];
    dash_help_footer(s, t, sizeof t);
    text(t, 160, 172, SMALL, DIM, C2D_AlignCenter, 0);
}

// An offer's name and line, the GBA's perk_screen wording. tb and bb are the caller's buffers (48 and 64 bytes).
static void offer_text(const Offer *o, char *tb, char *bb, const char **title, const char **body) {
    *title = ""; *body = "";
    if (o->perk == P_PLACE && o->kind == K_ICEBERG) {
        snprintf(tb, 48, "%s %s", BLOCK_NAME, roman(o->tier)); *title = tb;
        snprintf(bb, 64, "Goes in %s. Slows enemies.", WATER_THE); *body = bb;
    } else if (o->perk == P_PLACE) {
        if (o->kind == K_CACHE) snprintf(tb, 48, "%s", CHEST_NAME[o->tier <= MAX_TIER ? o->tier : 0]);
        else snprintf(tb, 48, "Level %s %s", roman(o->tier), o->kind < K_COUNT ? BUILT_NAME[o->kind] : "?");
        *title = tb; *body = PERK_TEXT[P_PLACE];
    } else if (o->perk == P_RICH_CACHES) {
        *title = PERK_TITLE[o->perk];
        snprintf(bb, 64, "Chests give %d%% more moves.", o->tier); *body = bb;
    } else if (o->perk == P_HEARTS) {
        snprintf(tb, 48, "+%d %s", o->tier, o->tier == 1 ? "Heart" : "Hearts"); *title = tb;
        *body = PERK_TEXT[P_HEARTS];
    } else if (o->perk < P_COUNT) {
        *title = PERK_TITLE[o->perk]; *body = PERK_TEXT[o->perk];
    }
}

// The reward choice on the top screen, as the GBA shows it: a box over the (dimmed) field with the boss beaten,
// "Choose a reward:", every offer with its name and line (the cursor's one marked) and the keys. The offered piece
// sits to the right of its name, as the GBA's sprite does.
static void reward_top(const Session *s) {
    const Game *g = &s->g;
    fieldview_draw(s);
    C2D_DrawRectSolid(0, 0, Z, 400, 240, C2D_Color32(0x1B, 0x15, 0x30, 110));
    rrect(8, 6, 384, 228, 14, 0xFF2D3D55);
    rrect(11, 9, 378, 222, 12, CARD);
    char t[48];
    snprintf(t, sizeof t, "%s defeated!", ENEMY_NAME[E_BOSS]);
    text(t, 26, 12, HEAD, INK, 0, 0);
    text("Choose a reward:", 26, 34, BODY, DIM, 0, 0);
    for (int i = 0; i < g->nOffered && i < 3; i++) {
        const Offer *o = &g->offered[i];
        float y = 55 + (float)i * 51;
        bool sel = i == s->perkSel;
        if (sel) rrect(18, y, 364, 49, 10, 0xFFB8E6FF);
        text(sel ? ">" : " ", 26, y + 4, HEAD, ACCENT, 0, 0);
        char tb[48], bb[64];
        const char *title, *body;
        offer_text(o, tb, bb, &title, &body);
        text(title, 44, y + 3, BODY + 0.04f, INK, 0, 0);
        text(body, 44, y + 24, SMALL, DIM, 0, 268);
        if (o->perk == P_PLACE) fieldview_draw_tile_icon((Tile){1, o->kind, o->tier}, 326, y + 2, 46);
        else if (o->perk == P_HEARTS || o->perk == P_RICH_CACHES) {   // on a dark tile: the moves icon is pale
            rrect(326, y + 2, 46, 46, 10, 0xFF4A3A2A);
            dash_icon(o->perk == P_HEARTS ? DASH_ICON_HEART : DASH_ICON_MOVES, 333, y + 9, 32);
        }
    }
    text("UP/DOWN, then A", 26, 212, SMALL, DIM, 0, 0);
}

// The bottom screen under it: the heading and how touch picks (the buttons below name every offer).
static void reward_bottom(const Session *s) {
    char t[64];
    snprintf(t, sizeof t, dash_menu_text(DM_REWARD_HEAD, 0), ENEMY_NAME[E_BOSS]);
    text(t, 160, 10, HEAD, INK, C2D_AlignCenter, 0);
    text(dash_menu_text(DM_REWARD_HINT, 0), 160, 36, SMALL, DIM, C2D_AlignCenter, 0);
}

static void place_bottom(const Session *s) {
    const Game *g = &s->g;
    const Tile *p = &g->pending;
    text(dash_menu_text(DM_PLACE_TITLE, 0), 160, 10, HEAD + 0.06f, INK, C2D_AlignCenter, 0);
    rrect(8, 44, 304, 76, 10, CARD);
    fieldview_draw_tile_icon(*p, 16, 50, 64);
    char t[48];
    if (p->kind == K_CACHE) snprintf(t, sizeof t, "%s", CHEST_NAME[p->tier <= MAX_TIER ? p->tier : 0]);
    else snprintf(t, sizeof t, "%s %s", p->kind == K_ICEBERG ? BLOCK_NAME : p->kind < K_COUNT ? BUILT_NAME[p->kind] : "?", roman(p->tier));
    text(t, 90, 52, HEAD, INK, 0, 0);
    if (p->kind == K_ICEBERG) snprintf(t, sizeof t, "Goes in %s.", WATER_THE);
    text(p->kind == K_ICEBERG ? t : PERK_TEXT[P_PLACE], 90, 78, SMALL, DIM, 0, 214);
    if (dash_banner_y(s) < 0)   // a message takes the hint's place while it shows
        text(dash_menu_text(DM_PLACE_HINT, p->kind == K_ICEBERG), 160, 128, BODY, INK, C2D_AlignCenter, 0);
}

// One line of the run summary: a label on the left, its value right-aligned.
static void summary_line(float y, const char *label, const char *value) {
    text(label, 14, y, SMALL, INK, 0, 0);
    text(value, 170, y, SMALL, INK, C2D_AlignRight, 0);
}

static void over_bottom(const Session *s) {
    const Game *g = &s->g;
    char t[48], v[24];
    snprintf(t, sizeof t, dash_menu_text(DM_OVER_HEAD, 0), BASE_NAME);
    text(t, 160, 6, HEAD, INK, C2D_AlignCenter, 0);
    snprintf(t, sizeof t, "Day %d   Rank #%d", g->day, session_rank(s, g->day));
    text(t, 160, 30, HEAD, ACCENT, C2D_AlignCenter, 0);
    dash_icon(DASH_ICON_SUN, 160 - text_w(t, HEAD) / 2 - 24, 30, 20);
    rrect(6, 56, 172, 134, 10, CARD);
    snprintf(v, sizeof v, "%lu", (unsigned long)(g->miceBeaten > 999999 ? 999999 : g->miceBeaten));
    summary_line(62, dash_menu_text(DM_SUM_MICE, 0), v);
    snprintf(v, sizeof v, "%u", (unsigned)g->kingsBeaten); summary_line(80, dash_menu_text(DM_SUM_KINGS, 0), v);
    snprintf(v, sizeof v, "%lu", (unsigned long)(g->merges > 999999 ? 999999 : g->merges)); summary_line(98, dash_menu_text(DM_SUM_MERGES, 0), v);
    snprintf(v, sizeof v, "%u %s", (unsigned)g->bestCombo, g->bestCombo == 1 ? "match" : "matches"); summary_line(116, dash_menu_text(DM_SUM_COMBO, 0), v);
    snprintf(v, sizeof v, "%d%s", g->heartsLost / 2, g->heartsLost & 1 ? ".5" : ""); summary_line(134, dash_menu_text(DM_SUM_HEARTS, 0), v);
    dash_icon(DASH_ICON_HEART, 14 + text_w(dash_menu_text(DM_SUM_HEARTS, 0), SMALL) + 4, 135, 12);
    // The best cat still standing: the highest level, Tower/Gun/Archer/Ice Cats only.
    int bk = -1, bt = 0;
    for (int y = 0; y < BH; y++)
        for (int x = 0; x < BW; x++) {
            Tile tl = g->board[y][x];
            if (tl.id && tl.kind <= K_FROST && tl.tier > bt) { bt = tl.tier; bk = tl.kind; }
        }
    if (bk >= 0) snprintf(v, sizeof v, "%s %s", BUILT_NAME[bk], roman(bt));
    else snprintf(v, sizeof v, "%s", dash_menu_text(DM_NONE, 0));
    summary_line(152, dash_menu_text(DM_SUM_CAT, 0), "");
    text(v, 170, 168, SMALL, INK, C2D_AlignRight, 0);
    // Your best runs, this one highlighted.
    rrect(184, 56, 130, 134, 10, CARD);
    text(dash_menu_text(DM_OVER_BEST, 0), 249, 62, SMALL, INK, C2D_AlignCenter, 0);
    bool marked = false;
    for (int i = 0; i < 5; i++) {
        if (s->runs[i] <= 0) { if (i == 0) text(dash_menu_text(DM_NONE_YET, 0), 249, 82, SMALL, DIM, C2D_AlignCenter, 0); break; }
        bool me = !marked && s->overRecorded && s->runs[i] == g->day;
        if (me) marked = true;
        snprintf(t, sizeof t, "%d. Day %d%s", i + 1, s->runs[i], me ? "  <" : "");
        text(t, 196, 82 + i * 18, SMALL, me ? ACCENT : INK, 0, 0);
    }
    text(dash_menu_text(DM_OVER_HINT, 0), 10, 206, BODY, DIM, 0, 0);
}

bool menus_draw_bottom(const Session *s) {
    if (!buf) return false;
    if (dash_tip_shows(s)) return false;   // a tip: dash_draw's bubble, in any play phase
    if (s->screen == SCR_PLAY && (s->g.phase == PH_DAY || s->g.phase == PH_NIGHT)) return false;
    light_background();
    if (s->screen == SCR_TITLE) title_bottom(s);
    else if (s->screen == SCR_PAUSE) pause_bottom(s);
    else if (s->screen == SCR_HELP) help_bottom(s);
    else if (s->screen == SCR_SAMPLE) sample_bottom(s);
    else if (s->g.phase == PH_PERK) reward_bottom(s);
    else if (s->g.phase == PH_PLACE) place_bottom(s);
    else over_bottom(s);
    return true;
}
