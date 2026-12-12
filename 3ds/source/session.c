// Game flow ported from the GBA's source/main.c (day_input, start_night, night_update, play_frame, start_game,
// the pause menu, the title menu, record_run, rank_for). No drawing or sound playback: those come from
// the app (the coach tips' logic is coach.c). Sounds are queued in s->sfx, messages go to s->msg. The board's playback (s->anim, boardanim.c) runs here
// as the GBA's start_animation / update_animation calls do, and day input waits for it.
#include "session.h"
#include "coach.h"
#include "fxfeed.h"
#include "layout.h"
#include "sfx.h"
#include "texts.h"
#include <string.h>
#include <stdio.h>

// Four speed steps of up to MAX_CEVENTS events each must fit, so frameEvents never drops one.
typedef char frame_events_hold_four_steps[FRAME_EVENTS >= 4 * MAX_CEVENTS ? 1 : -1];

static void say(Session *s, const char *t) { snprintf(s->msg, sizeof s->msg, "%s", t); s->msgTimer = 150; }
static void sfx(Session *s, int id) { if (s->nSfx < (int)sizeof s->sfx) s->sfx[s->nSfx++] = (uint8_t)id; }
// The GBA's save_write(): the file says whether a run is in progress, so the title offers Continue.
static void save_point(Session *s) { s->hasGame = s->g.phase != PH_OVER; s->wantSave = true; }

// The frame number the app draws this session_frame's result with (frameCount counts up at session_frame's end):
// boardanim's frames are in these numbers, so a mover's start is the frame fieldview first draws it at t == 0.
static uint32_t draw_frame(const Session *s) { return s->frameCount + 1; }
#define FLOAT_MID_X ((float)(FX0 + CELLPX * BW / 2))       // the board's centre
#define FLOAT_MID_Y ((float)(FY0 + CELLPX * BH / 2 - 8))
#define FLOAT_GOLD 0xFFEB6Eu
#define FLOAT_WHITE 0xFFF6DCu
// The playback's sounds and message for this call go out through the session's own queue and message.
static void anim_out(Session *s) {
    for (int i = 0; i < s->anim.nSfx; i++) sfx(s, s->anim.sfx[i]);
    if (s->anim.msg[0]) {
        say(s, s->anim.msg);   // the GBA's message line, kept for every message
        if (s->anim.msgWhere != MSG_BOTTOM) {   // and a field message also floats where it concerns: over its cell, or mid-field
            float x = FLOAT_MID_X, y = FLOAT_MID_Y;
            if (s->anim.msgWhere == MSG_CELL) { x = (float)(cell_x(s->anim.msgX) + CELLPX / 2); y = (float)cell_y(s->anim.msgY) - CELLPX / 2; if (y < (float)FY0) y = (float)FY0; }   // half a cell above its cell (the pill must not sit on the merged tile), kept inside the field
            floattext_push(&s->floats, s->anim.msg, x, y, FLOAT_GOLD, s->anim.msgFrame > draw_frame(s) ? s->anim.msgFrame : draw_frame(s));
        }
    }
    s->anim.nSfx = 0; s->anim.msg[0] = 0;
}
// The GBA's start_animation: play dayLog's events from the screen as it is now.
static void anim_start(Session *s) { boardanim_start(&s->anim, &s->g, &s->dayLog, draw_frame(s)); anim_out(s); }
static void anim_sync(Session *s) { boardanim_sync(&s->anim, &s->g); }

int session_rank(const Session *s, int day) {
    int better = 0;
    for (int i = 0; i < 6; i++) if (RIVAL_DAY[i] > day) better++;
    for (int i = 0; i < 5; i++) if (s->runs[i] > day) better++;
    return better + 1;
}
uint16_t input_stick_dirs(int dx, int dy) {
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    if (ax >= ay) return ax < STICK_DEADZONE ? 0 : dx > 0 ? BTN_RIGHT : BTN_LEFT;
    return ay < STICK_DEADZONE ? 0 : dy > 0 ? BTN_UP : BTN_DOWN;
}

static void record_run(Session *s, int day) {
    for (int i = 0; i < 5; i++) {
        if (day > s->runs[i]) {
            for (int j = 4; j > i; j--) s->runs[j] = s->runs[j - 1];
            s->runs[i] = (int16_t)day;
            return;
        }
    }
}

static void enter_title(Session *s) {
    s->screen = SCR_TITLE;
    fxfeed_reset(&s->fx, &s->weather);
    light_reset(&s->light, false);
    floattext_clear(&s->floats); s->floatEvent = 0;
    anim_sync(s);
    s->titleSel = s->hasGame ? TI_CONTINUE : TI_NEW;
}

void session_title(Session *s) { enter_title(s); }

void session_init(Session *s) {
    memset(s, 0, sizeof *s);
    s->speed = 1;
    s->cx = 3; s->cy = 3;
    s->lastEvent = EVT_NONE;
    s->hintDir = -1;
    enter_title(s);
}

static void start_game(Session *s, bool fresh, uint32_t seed) {
    if (fresh) game_new(&s->g, seed);
    else {
        // Saves from before the lane was stored: take the King's lane from tonight's plan.
        Game *g = &s->g;
        if (!g->bossLane) for (int i = 0; i < g->nPlan; i++) if (g->plan[i].type == E_BOSS) g->bossLane = (uint8_t)(g->plan[i].col + 1);
    }
    s->screen = SCR_PLAY;
    s->grabbed = s->confirmEnd = s->inspecting = false;
    s->canUndo = false;
    s->cx = 3; s->cy = 3; s->speed = 1; s->idleFrames = 0; s->autoNight = 0;
    s->tookDamage = false;
    s->hintDir = -1;
    coach_reset(s);
    floattext_clear(&s->floats); s->floatEvent = 0;
    nightanim_reset(&s->night);
    s->overRecorded = false;
    fxfeed_reset(&s->fx, &s->weather);
    light_reset(&s->light, s->g.phase == PH_NIGHT);   // no transition to watch: a run continued into a night is night at once
    s->perkSel = 0;
    s->lastEvent = fresh ? EVT_NONE : s->g.event;   // a continued game doesn't re-announce its event
    s->msg[0] = 0; s->msgTimer = 0;
    s->dayLog.n = 0;
    if (fresh) boardanim_start_drop(&s->anim, &s->g, draw_frame(s));   // the board drops in, columns 3 frames apart
    else anim_sync(s);
    s->undoBlur = 0;
    // As start_game: the welcome, the first door, then what is coming tonight (a continued run has seen them, unless tips were turned back on).
    coach_once(s, SEEN_WELCOME, 0, 0);
    for (int x = 0; x < BW; x++) if (s->g.wall[x] == W_DOOR) { coach_once(s, SEEN_DOOR, x, WALL_ROW); break; }
    coach_enemy_tips(s);
    save_point(s);
}
void session_new_game(Session *s, uint32_t seed) { start_game(s, true, seed); }
void session_continue(Session *s) { start_game(s, false, 0); }

static void start_night(Session *s) {
    Game *g = &s->g;
    s->canUndo = false;
    bool boss = false;
    for (int i = 0; i < g->nPlan; i++) if (g->plan[i].type == E_BOSS) boss = true;
    sfx(s, boss ? SFX_BOSS : SFX_NIGHT);
    game_end_day(g);
    s->speed = 1;
    s->grabbed = s->confirmEnd = false;
    s->msgTimer = 0;
    s->tookDamage = false;
    nightanim_reset(&s->night);
    fxfeed_phase(&s->fx);
    light_set(&s->light, true, draw_frame(s));   // dusk
}

static void day_input(Session *s, const Input *in) {
    Game *g = &s->g;
    uint16_t P = in->pressed, R = in->repeated | in->pressed;
    if (R & (BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT | BTN_A | BTN_B | BTN_R)) { s->idleFrames = 0; s->hintDir = -1; }
    if (s->grabbed) {
        int dir = -1;
        if (P & BTN_UP) dir = D_UP;
        else if (P & BTN_DOWN) dir = D_DOWN;
        else if (P & BTN_LEFT) dir = D_LEFT;
        else if (P & BTN_RIGHT) dir = D_RIGHT;
        if (P & BTN_B) { s->grabbed = false; sfx(s, SFX_MENU); return; }
        if (P & BTN_A) {
            s->grabbed = false;
            if (s->cy >= 0 && s->cy < BH && g->board[s->cy][s->cx].kind == K_CACHE && g->board[s->cy][s->cx].tier > 0 &&
                game_open_cache(g, s->cx, s->cy, &s->dayLog) == OK) {
                s->dayLogSeq++;
                s->canUndo = false;
                anim_start(s);
                save_point(s);
            }
            return;
        }
        if (dir < 0) return;
        s->grabbed = false;
        s->undoGame = *g;
        s->undoCx = s->cx; s->undoCy = s->cy;
        int r = game_move(g, s->cx, s->cy, dir, &s->dayLog);
        s->dayLogSeq++;
        switch (r) {
        case OK:
            sfx(s, SFX_SWAP);
            s->firstMoveDone = 1;
            s->canUndo = true;
            // A plain swap (nothing matched) can be played backwards on undo.
            s->undoSimple = s->dayLog.n > 0 && s->dayLog.e[0].type == EV_SWAP;
            for (int i = 0; i < s->dayLog.n; i++)
                if (s->dayLog.e[i].type != EV_SWAP && s->dayLog.e[i].type != EV_STEP_END) s->undoSimple = false;
            if (s->undoSimple) s->undoSwap = s->dayLog.e[0];
            coach_notice_builds(s);
            anim_start(s);
            if (dir == D_LEFT && s->cx > 0) s->cx--;
            if (dir == D_RIGHT && s->cx < BW - 1) s->cx++;
            if (dir == D_UP && s->cy > WALL_ROW && !(s->cy == 0 && g->wall[s->cx] != W_DOOR)) s->cy--;
            if (dir == D_DOWN && s->cy < BH - 1) s->cy++;
            save_point(s);
            break;
        case ERR_NO_MOVES: say(s, "No moves left!"); sfx(s, SFX_NOPE); break;
        case ERR_SAME: say(s, "Same tile."); break;
        case ERR_CANT_LEAVE: say(s, "Only heal tiles go up."); break;
        case ERR_NO_LAND: {
            char t[64]; snprintf(t, sizeof t, "%ss stay in %s.", BLOCK_NAME, WATER_THE); say(s, t); break;
        }
        case ERR_WATER_TAKEN: say(s, "That water is taken."); break;
        case ERR_HEARTS_FULL: say(s, "25 hearts is the most."); break;
        case ERR_NOT_DOOR: say(s, "Only doors open."); break;
        default: break;
        }
        if (r != OK && r != ERR_NO_MOVES) sfx(s, SFX_NOPE);
        return;
    }
    if (P & BTN_L) {
        if (!s->canUndo) { say(s, "Nothing to undo."); sfx(s, SFX_NOPE); }
        else {
            *g = s->undoGame;
            s->canUndo = false;
            s->cx = s->undoCx; s->cy = s->undoCy;
            s->confirmEnd = false;
            if (s->undoSimple) {
                // Play the swap backwards, then show the restored game.
                Event e = s->undoSwap;
                e.ax = s->undoSwap.bx; e.ay = s->undoSwap.by; e.bx = s->undoSwap.ax; e.by = s->undoSwap.ay;
                s->dayLog.e[0] = e; s->dayLog.n = 1;
                s->dayLogSeq++;
                anim_start(s);
            } else anim_sync(s);
            s->undoBlur = draw_frame(s);
            floattext_clear(&s->floats);   // the undone move's words go with it
            say(s, "Move undone.");
            sfx(s, SFX_UNDO);
            save_point(s);
        }
        return;
    }
    int ox = s->cx, oy = s->cy;
    if ((R & BTN_UP) && s->cy > WALL_ROW) s->cy--;
    if ((R & BTN_DOWN) && s->cy < WATER_ROW) s->cy++;
    if ((R & BTN_LEFT) && s->cx > 0) s->cx--;
    if ((R & BTN_RIGHT) && s->cx < BW - 1) s->cx++;
    if (ox != s->cx || oy != s->cy) sfx(s, SFX_CURSOR);
    // Hold B to inspect the tile under the cursor (the app shows the merge partners and range).
    s->inspecting = (in->held & BTN_B) != 0;
    if (P & BTN_B) sfx(s, SFX_MENU);
    if (P & BTN_A) {
        if (s->cy == WALL_ROW && g->wall[s->cx] != W_DOOR) { say(s, g->wall[s->cx] == W_WINDOW ? "Windows can't open." : "That's a wall."); sfx(s, SFX_NOPE); }
        else if (s->cy == WATER_ROW && !g->water[s->cx].id) {
            char t[64]; snprintf(t, sizeof t, "Nothing in %s here.", WATER_THE); say(s, t); sfx(s, SFX_NOPE);
        }
        else { s->grabbed = true; s->confirmEnd = false; s->inspecting = false; sfx(s, SFX_PICK); }
    }
    if (P & BTN_R) {
        if (s->confirmEnd || g->moves == 0) { start_night(s); return; }
        else { s->confirmEnd = true; say(s, "R or tap again to start the night"); sfx(s, SFX_MENU); }
    }
    // First-launch hint: only until the first move is made.
    if (!s->firstMoveDone && !s->tipsOff && ++s->idleFrames == 150) {
        int hx, hy, hd;
        if (game_hint(g, &hx, &hy, &hd)) { s->cx = (int8_t)hx; s->cy = (int8_t)hy; s->hintDir = (int8_t)hd; }
    }
    // Out of moves (nothing to cash in): night falls by itself.
    if (game_day_is_over(g)) {
        if (++s->autoNight > 50) { s->autoNight = 0; start_night(s); return; }
    } else s->autoNight = 0;
}

static void set_speed(Session *s, int speed) {
    s->speed = (uint8_t)speed;
    char t[16]; snprintf(t, sizeof t, "Speed %dx", speed); say(s, t);
    sfx(s, SFX_MENU);
}

static void night_update(Session *s, const Input *in) {
    Game *g = &s->g;
    static CombatLog clog;
    if (in->pressed & BTN_A) set_speed(s, s->speed >= 4 ? 1 : s->speed * 2);
    else if (in->touch == TA_SPEED1) set_speed(s, 1);
    else if (in->touch == TA_SPEED2) set_speed(s, 2);
    else if (in->touch == TA_SPEED4) set_speed(s, 4);
    bool nightOver = false, quakeShake = false;
    for (int st = 0; st < s->speed && g->phase == PH_NIGHT; st++) {
        int hearts = g->hearts;
        game_step_night(g, &clog);
        if (g->hearts < hearts) s->tookDamage = true;
        for (int i = 0; i < clog.n; i++) {
            const CEvent *c = &clog.e[i];
            if (s->nFrameEvents < FRAME_EVENTS) s->frameEvents[s->nFrameEvents++] = *c;
            if (c->type == CE_SHOT) {
                if (s->frameCount - s->lastShotSound >= 4) {
                    sfx(s, c->kind == K_SENTRY ? SFX_SHOOT : c->kind == K_LANCER ? SFX_ARROW : SFX_GUN);
                    s->lastShotSound = s->frameCount;
                }
            }
            else if (c->type == CE_BASEHIT) sfx(s, SFX_HIT);
            else if (c->type == CE_DIED) sfx(s, c->etype == E_BOSS ? SFX_BOSS_DIE : SFX_DIE);
            else if (c->type == CE_BURST) { if (c->value == 1) sfx(s, SFX_BOSS_DIE); }
            else if (c->type == CE_NIGHT_OVER) {
                sfx(s, g->phase == PH_PERK ? SFX_REWARD : SFX_DAWN);
                // The reward screen shows no message on the GBA: drop a night banner (the speed) still showing.
                if (g->phase == PH_PERK) { s->perkSel = 0; s->msgTimer = 0; }
                if (g->phase == PH_DAY) {
                    char t[64];
                    snprintf(t, sizeof t, "%s%d moves", g->lastDayMoves >= 10 + 2 * g->perks[P_EXTRA_MOVES] ? "Perfect! +" : "Dawn: +", g->lastDayMoves);
                    say(s, t);
                    // Warn about the Rat King the day before (no lane yet), and show its lane on the day.
                    if (game_is_boss_day(g->day)) {
                        snprintf(t, sizeof t, "Tonight: Rat King, lane %d!", game_boss_lane(g));
                        say(s, t); s->msgTimer = 360;
                    } else if (game_is_boss_day(g->day + 1)) { say(s, "Rat King tomorrow night!"); s->msgTimer = 360; }
                    coach_once(s, SEEN_MOVES, 0, 0);
                }
                if (g->phase == PH_DAY && g->event == EVT_QUAKE) {   // the board shook at dawn
                    boardanim_start_shuffle(&s->anim, g, draw_frame(s));
                    anim_out(s);
                } else anim_sync(s);
                fxfeed_phase(&s->fx);   // (clears the shake: the quake's goes after it)
                quakeShake = g->phase == PH_DAY && g->event == EVT_QUAKE;
                light_set(&s->light, false, draw_frame(s));   // dawn
                coach_enemy_tips(s);
                if (s->tookDamage) coach_once(s, SEEN_HEAL, 0, 0);
                nightOver = true;   // tookDamage is cleared below, after nightanim has seen it (a cheer needs a clean night)
                s->cx = 3; s->cy = 3;
                save_point(s);
            }
        }
    }
    // This frame is drawn with the next frame number (frameCount counts up at session_frame's end).
    nightanim_events(&s->night, g, s->frameEvents, s->nFrameEvents, draw_frame(s), s->tookDamage);
    fxfeed_night(&s->fx, g, s->frameEvents, s->nFrameEvents, draw_frame(s));
    if (quakeShake) {   // the shuffle's length; set after the night's events so a burst's shorter shake can't replace it (it keeps the stronger amplitude)
        float amp = s->fx.shakeAmp > 3 ? s->fx.shakeAmp : 3;   // (fxfeed_phase zeroed it at dawn: any amplitude left is this frame's burst)
        s->fx.shakeAmp = 0;
        fx_shake(&s->fx, amp, s->anim.phaseLen, draw_frame(s));
    }
    if (nightOver) s->tookDamage = false;
}

static void perk_phase(Session *s, const Input *in) {
    Game *g = &s->g;
    uint16_t R = in->repeated | in->pressed;
    bool choose = (in->pressed & BTN_A) != 0;
    if ((R & BTN_UP) && s->perkSel > 0) { s->perkSel--; sfx(s, SFX_CURSOR); }
    if ((R & BTN_DOWN) && s->perkSel < g->nOffered - 1) { s->perkSel++; sfx(s, SFX_CURSOR); }
    if (in->touch >= TA_PERK0 && in->touch <= TA_PERK2 && in->touch - TA_PERK0 < g->nOffered) {
        uint8_t t = (uint8_t)(in->touch - TA_PERK0);
        if (t == s->perkSel) choose = true;   // a tap on the offer the cursor is on takes it, as A does
        else { s->perkSel = t; sfx(s, SFX_CURSOR); }   // the first tap selects it (its description shows), as UP/DOWN do
    }
    if (choose) {
        sfx(s, SFX_SELECT);
        game_choose_perk(g, s->perkSel, &s->dayLog);
        s->dayLogSeq++;
        s->perkSel = 0;
        s->canUndo = false;
        if (g->phase == PH_PLACE) { s->cx = 3; s->cy = g->pending.kind == K_ICEBERG ? WATER_ROW : 3; }
        else { anim_start(s); coach_enemy_tips(s); }
        save_point(s);
    }
}

static void place_phase(Session *s, const Input *in) {
    Game *g = &s->g;
    uint16_t R = in->repeated | in->pressed;
    int ox = s->cx, oy = s->cy;
    bool ice = g->pending.kind == K_ICEBERG;   // icebergs can only go in the water
    if (ice) s->cy = WATER_ROW;
    if ((R & BTN_UP) && s->cy > 0 && !ice) s->cy--;
    if ((R & BTN_DOWN) && s->cy < BH - 1 && !ice) s->cy++;
    if ((R & BTN_LEFT) && s->cx > 0) s->cx--;
    if ((R & BTN_RIGHT) && s->cx < BW - 1) s->cx++;
    if (ox != s->cx || oy != s->cy) sfx(s, SFX_CURSOR);
    if (in->pressed & BTN_A) {
        game_place(g, s->cx, s->cy, &s->dayLog);
        s->dayLogSeq++;
        sfx(s, SFX_BUILD);
        say(s, "Placed!");
        anim_start(s);
        coach_enemy_tips(s);
        save_point(s);
    }
}

static void game_over_phase(Session *s, const Input *in) {
    if (!s->overRecorded) {
        record_run(s, s->g.day);
        s->overRecorded = true;
        save_point(s);
        sfx(s, SFX_GAMEOVER);
    }
    if (in->pressed & (BTN_A | BTN_START)) { s->overRecorded = false; enter_title(s); }
}

// The effects layer's frame: what the board and the night just did, the weather, then one step of every particle.
static void effects_frame(Session *s, const Game *g) {
    uint32_t f = draw_frame(s);
    fxfeed_day(&s->fx, &s->anim, f);
    weather_step(&s->weather, &s->fx, g, s->light.night != 0, s->idleFull, f);   // the light, not the phase: a lost night keeps its night look
    fx_step(&s->fx, f);
    floattext_step(&s->floats, f);
}

static void play_inner(Session *s, const Input *in) {
    Game *g = &s->g;
    if (s->msgTimer > 0) s->msgTimer--;
    if (g->phase == PH_OVER) { game_over_phase(s, in); return; }
    if (g->phase == PH_PERK && !s->anim.animating && !s->coach.active) { perk_phase(s, in); return; }
    if (g->phase == PH_PLACE && !s->anim.animating && !s->coach.active) { place_phase(s, in); return; }
    if (g->event != s->lastEvent) {
        if (g->event) { coach_force(s, COACH_EVENT + g->event); if (g->event != EVT_QUAKE) s->floatEvent = g->event; }   // (the quake's shuffle already floats its name)   // the modal announcement, tips off or not; the name floats once it closes
        else {
            char t[64]; snprintf(t, sizeof t, "%s is over", EVENT_NAME[s->lastEvent]); say(s, t);
        }
        s->lastEvent = g->event;
    }
    if (coach_frame(s, in)) return;   // a tip on show takes the input; the day and the night wait (effects_frame still runs)
    if (s->floatEvent) {   // the announcement has closed: now the name floats over the field, where the player is looking again
        char t[32]; snprintf(t, sizeof t, "%s!", EVENT_NAME[s->floatEvent]);
        if (floattext_find(&s->floats, t) < 0) floattext_push(&s->floats, t, FLOAT_MID_X, FLOAT_MID_Y, FLOAT_WHITE, draw_frame(s));
        s->floatEvent = 0;
    }
    if (in->pressed & BTN_START) { sfx(s, SFX_MENU); s->screen = SCR_PAUSE; s->grabbed = false; return; }
    boardanim_step(&s->anim, g, &s->dayLog, draw_frame(s));   // the GBA's update_animation
    anim_out(s);
    if (g->phase == PH_DAY) { if (!s->anim.animating) day_input(s, in); }   // day input waits for the playback
    else if (g->phase == PH_NIGHT) night_update(s, in);
}

static void play_frame(Session *s, const Input *in) {
    play_inner(s, in);
    effects_frame(s, &s->g);   // on the reward and game-over screens too: the rain and the last sparks keep going
}

static void help_open(Session *s, uint8_t from) { s->helpReturn = from; s->screen = SCR_HELP; s->helpPage = 0; sfx(s, SFX_MENU); }

static void help_frame(Session *s, const Input *in) {
    uint16_t P = in->pressed;
    if ((P & BTN_B) || ((P & (BTN_A | BTN_START)) && s->helpPage == HELP_PAGES - 1)) {
        sfx(s, SFX_MENU);
        s->screen = s->helpReturn;
        return;
    }
    if ((P & (BTN_RIGHT | BTN_A | BTN_START)) && s->helpPage < HELP_PAGES - 1) { s->helpPage++; sfx(s, SFX_CURSOR); }
    else if ((P & BTN_LEFT) && s->helpPage > 0) { s->helpPage--; sfx(s, SFX_CURSOR); }
}

static void pause_frame(Session *s, const Input *in) {
    uint16_t P = in->pressed;
    if (P & BTN_R) { help_open(s, SCR_PAUSE); return; }
    if (P & BTN_L) { s->musicOff = !s->musicOff; s->wantSave = true; sfx(s, SFX_SELECT); }
    if (P & (BTN_A | BTN_START)) s->screen = SCR_PLAY;
    else if (P & BTN_B) { s->hasGame = s->g.phase != PH_OVER; s->wantSave = true; enter_title(s); }
    else if (P & BTN_SELECT) {
        s->tipsOff = !s->tipsOff; s->wantSave = true;
        say(s, s->tipsOff ? "Tips off" : "Tips on");
        s->screen = SCR_PLAY;
    }
}

// ---- The gallery's effects page ------------------------------------------------------------------------------
// It runs a stage game of its own (s->fxGame: the run in s->g is never touched) and plays each effect through the same
// calls the game makes: a move's EventLog through boardanim_start (and fxfeed_day), a night's CombatLog through
// nightanim_events and fxfeed_night, the weather through weather_step. s->anim, s->night, s->light, s->dayLog and
// s->frameEvents are free while the gallery is up (every way back into a run resets them).
static Tile STAGE_TILE(int x, int y) { return (Tile){(uint16_t)(1000 + y * BW + x), (uint8_t)((x + 2 * y) % 4), (uint8_t)(1 + (x + y) % 3)}; }

// The stage: a mixed board of cats, the event on show, no mice. The screen shows it (boardanim_sync) at once.
static void fx_stage(Session *s, bool night) {
    Game *g = &s->fxGame;
    game_new(g, 5);
    for (int y = 0; y < BH; y++) for (int x = 0; x < BW; x++) g->board[y][x] = STAGE_TILE(x, y);
    g->phase = night ? PH_NIGHT : PH_DAY;
    g->event = s->fxEvent; g->day = 3; g->moves = 20; g->bossLane = 0;
    g->nEnemies = 0; g->nPlan = 0; g->nextSpawn = 0;
    boardanim_sync(&s->anim, g);
    nightanim_reset(&s->night);
    s->undoBlur = 0; s->dayLog.n = 0; s->nFrameEvents = 0;
    light_reset(&s->light, night);
}

void fxpage_enter(Session *s) {
    fxfeed_reset(&s->fx, &s->weather);
    s->fxNext = s->fxShown = s->fxEvent = 0;
    fx_stage(s, false);
}
// Leaving the page leaves nothing behind: no particles, flipbooks, shake, flash or weather, and the board display is the run's.
static void fxpage_leave(Session *s) {
    fxfeed_reset(&s->fx, &s->weather);
    light_reset(&s->light, false);
    nightanim_reset(&s->night);
    s->undoBlur = 0; s->dayLog.n = 0; s->nFrameEvents = 0;
    anim_sync(s);
}

static void log_add(EventLog *l, uint8_t type, int ax, int ay, int bx, int by, Tile tile, int value) {
    l->e[l->n++] = (Event){type, (int8_t)ax, (int8_t)ay, (int8_t)bx, (int8_t)by, tile, (int16_t)value};
}
static void combat_add(Session *s, uint8_t type, uint8_t kind, uint8_t tier, uint8_t etype, int x, int y, int id, int32_t ey, int value) {
    if (s->nFrameEvents < FRAME_EVENTS) s->frameEvents[s->nFrameEvents++] = (CEvent){type, kind, tier, etype, (int8_t)x, (int8_t)y, (uint16_t)id, ey, (int16_t)value};
}

// Plays effect `which` now. A day effect starts with the board before the move on screen, the rules' board after it in
// the stage game, and the move's events in dayLog: what game_move leaves for day_input.
static void fx_play(Session *s, int which) {
    uint32_t f = draw_frame(s);
    Game *g = &s->fxGame;
    EventLog *L = &s->dayLog;
    const bool night = which >= FXE_POOF && which <= FXE_SHOT_ICE;
    const Tile none = {0, 0, 0};
    fx_stage(s, night);
    L->n = 0;
    const int Q = 65536;
    switch (which) {
    case FXE_MERGE: {   // three Tower Cats I in a row become one II
        Tile a = {2000, K_SENTRY, 1}, b = {2001, K_SENTRY, 1}, c = {2002, K_SENTRY, 1}, m = {2003, K_SENTRY, 2};
        g->board[2][2] = a; g->board[2][3] = b; g->board[2][4] = c;
        boardanim_sync(&s->anim, g);
        g->board[2][2] = none; g->board[2][3] = m; g->board[2][4] = none;
        log_add(L, EV_CONSUME, 2, 2, 3, 2, a, 0); log_add(L, EV_CONSUME, 4, 2, 3, 2, c, 0); log_add(L, EV_MERGE, 3, 2, 0, 0, m, 0);
        log_add(L, EV_STEP_END, 0, 0, 0, 0, none, 0);
        boardanim_start(&s->anim, g, L, f);
        break; }
    case FXE_CHEST: case FXE_TOSS: case FXE_HEART: {   // a chest opens / a piece goes off the bottom into the sea / a Yarn goes into the wall
        int x = 3, y = which == FXE_TOSS ? 4 : which == FXE_HEART ? 0 : 2;
        Tile t = {2010, which == FXE_CHEST ? K_CACHE : K_SENTRY, 2};
        g->board[y][x] = t;
        boardanim_sync(&s->anim, g);
        g->board[y][x] = none;
        log_add(L, EV_REMOVE, x, y, 0, 1, t, which == FXE_CHEST ? 2 : which == FXE_TOSS ? 0 : 1);
        boardanim_start(&s->anim, g, L, f);
        break; }
    case FXE_BONUS:
        log_add(L, EV_BONUS, 3, 1, 0, 0, (Tile){0, 0, 0}, 2);   // tile.kind 0: a big match
        boardanim_start(&s->anim, g, L, f);
        break;
    case FXE_PUSH: case FXE_UNDO: {   // a swap; the undo plays one backwards, over the blur
        Tile a = g->board[2][2], b = g->board[2][3];
        if (which == FXE_UNDO) { g->board[2][2] = b; g->board[2][3] = a; boardanim_sync(&s->anim, g); g->board[2][2] = a; g->board[2][3] = b; log_add(L, EV_SWAP, 3, 2, 2, 2, none, 0); s->undoBlur = f; }
        else { g->board[2][2] = b; g->board[2][3] = a; log_add(L, EV_SWAP, 2, 2, 3, 2, none, 0); }
        boardanim_start(&s->anim, g, L, f);
        break; }
    case FXE_DROP:
        boardanim_start_drop(&s->anim, g, f);
        break;
    case FXE_QUAKE: {   // the dawn shuffle: every tile flies to a new cell, and the room shakes for as long
        Tile row[BW];
        for (int x = 0; x < BW; x++) row[x] = g->board[1][x];
        for (int x = 0; x < BW; x++) { g->board[1][x] = g->board[3][x]; g->board[3][x] = row[x]; }
        boardanim_start_shuffle(&s->anim, g, f);
        fx_shake(&s->fx, 3, s->anim.phaseLen, f);
        break; }
    case FXE_POOF:   // three mice die in their lanes
        combat_add(s, CE_DIED, 0, 0, E_GRUNT, 1, 0, 5001, 2 * Q + Q / 2, 0);
        combat_add(s, CE_DIED, 0, 0, E_RUNNER, 3, 0, 5002, 3 * Q, 0);
        combat_add(s, CE_DIED, 0, 0, E_BRUTE, 5, 0, 5003, 2 * Q, 0);
        break;
    case FXE_BITE:   // two mice reach the wall
        combat_add(s, CE_BASEHIT, 0, 0, E_GRUNT, 2, 0, 5004, Q / 3, 1);
        combat_add(s, CE_BASEHIT, 0, 0, E_BRUTE, 4, 0, 5005, Q / 3, 2);
        break;
    case FXE_BURST:   // the Rat King dies in lane 4: the death, then its burst
        g->enemies[0] = (Enemy){3 * Q, 0, 0, 5006, E_BOSS, 3, 0, 0};
        combat_add(s, CE_DIED, 0, 0, E_BOSS, 3, 0, 5006, 3 * Q, 0);
        combat_add(s, CE_BURST, 0, 0, E_BOSS, 3, 0, 5006, 3 * Q, 0);
        g->nEnemies = 0;
        break;
    default: {   // a cat of that family fires from (1,2) at a mouse in lane 5
        static const uint8_t KIND[4] = {K_SENTRY, K_LAUNCHER, K_LANCER, K_FROST};
        uint8_t k = KIND[which - FXE_SHOT_TOWER];
        g->board[2][1] = (Tile){2020, k, 2};
        boardanim_sync(&s->anim, g);
        g->enemies[0] = (Enemy){Q * 7 / 2, 60 * 256, 60 * 256, 5007, E_GRUNT, 5, 0, 0}; g->nEnemies = 1;
        combat_add(s, CE_SHOT, k, 2, E_GRUNT, 1, 2, 5007, Q * 7 / 2, 5);
        break; }
    }
    s->fxShown = (uint8_t)(which + 1);
}

// One frame of the page: the board's playback, then the night's events, the weather and a step of every particle, as play_frame does.
static void fxpage_frame(Session *s, const Input *in) {
    Game *g = &s->fxGame;
    uint16_t R = in->repeated | in->pressed;
    boardanim_step(&s->anim, g, &s->dayLog, draw_frame(s));
    anim_out(s);
    if (R & BTN_UP) s->fxEvent = (uint8_t)((s->fxEvent + EVT_COUNT - 1) % EVT_COUNT);
    if (R & BTN_DOWN) s->fxEvent = (uint8_t)((s->fxEvent + 1) % EVT_COUNT);
    if (R & (BTN_UP | BTN_DOWN)) { g->event = s->fxEvent; sfx(s, SFX_CURSOR); }
    if (in->pressed & BTN_A) {
        fx_play(s, s->fxNext);
        s->fxNext = (uint8_t)((s->fxNext + 1) % FXE_COUNT);
        anim_out(s);
    }
    if (g->phase == PH_NIGHT) {
        nightanim_events(&s->night, g, s->frameEvents, s->nFrameEvents, draw_frame(s), false);
        fxfeed_night(&s->fx, g, s->frameEvents, s->nFrameEvents, draw_frame(s));
    }
    effects_frame(s, g);
}

void session_set_tips(Session *s, bool on) {
    s->tipsOff = !on;
    if (on) { s->seen = 0; s->firstMoveDone = 0; }   // sound and music settings live apart from the tips
}

static void title_activate(Session *s, int item, const Input *in) {
    if (item == TI_HELP) { help_open(s, SCR_TITLE); return; }
    if (item == TI_TIPS) {
        session_set_tips(s, s->tipsOff != 0);
        s->wantSave = true; sfx(s, SFX_SELECT);
    } else if (item == TI_SOUND) { s->soundOff = !s->soundOff; s->wantSave = true; sfx(s, SFX_SELECT); }
    else if (item == TI_MUSIC) { s->musicOff = !s->musicOff; s->wantSave = true; sfx(s, SFX_SELECT); }
    else {
        sfx(s, SFX_SELECT);
        // The GBA seeds from its frame counter and the keys held: same here.
        start_game(s, item == TI_NEW, s->frameCount * 2654435761u ^ (uint32_t)in->held ^ 0xA5A5u);
    }
}

static void title_frame(Session *s, const Input *in) {
    int minSel = s->hasGame ? TI_CONTINUE : TI_NEW;
    uint16_t R = in->repeated | in->pressed;
    // The items sit in a grid of TITLE_COLS columns (as drawn): UP/DOWN move a row, LEFT/RIGHT a column, never onto
    // Continue without a run (UP from under it lands on New game, the first item left).
    int sel = s->titleSel;
    if ((R & BTN_UP) && sel - TITLE_COLS >= 0) sel = sel - TITLE_COLS < minSel ? minSel : sel - TITLE_COLS;
    if ((R & BTN_DOWN) && sel + TITLE_COLS < TITLE_ITEMS) sel += TITLE_COLS;
    if ((R & BTN_LEFT) && sel % TITLE_COLS > 0 && sel - 1 >= minSel) sel--;
    else if ((R & BTN_RIGHT) && sel % TITLE_COLS < TITLE_COLS - 1 && sel + 1 < TITLE_ITEMS) sel++;
    if (sel != s->titleSel) { s->titleSel = (uint8_t)sel; sfx(s, SFX_CURSOR); }
    if (in->pressed & BTN_SELECT) { fxfeed_reset(&s->fx, &s->weather); light_reset(&s->light, false); s->screen = SCR_SAMPLE; s->samplePop = s->frameCount + 20; if (s->samplePage == SAMPLE_PAGE_FX) fxpage_enter(s); sfx(s, SFX_SELECT); return; }
    if (in->touch >= TA_TITLE0 && in->touch - TA_TITLE0 < TITLE_ITEMS && in->touch - TA_TITLE0 >= minSel) {
        s->titleSel = (uint8_t)(in->touch - TA_TITLE0);
        title_activate(s, s->titleSel, in);
    } else if (in->pressed & (BTN_A | BTN_START)) title_activate(s, s->titleSel, in);
}

// The gallery: LEFT/RIGHT turn the page (no wrap), A replays the merge pop (chests: the lid), L switches idle (blinking only / full), R the crowd.
static void sample_frame(Session *s, const Input *in) {
    uint16_t P = in->pressed;
    const bool wasFx = s->samplePage == SAMPLE_PAGE_FX;
    if (wasFx) fxpage_frame(s, in);   // (its A and UP/DOWN are its own)
    if ((P & BTN_LEFT) && s->samplePage > 0) { s->samplePage--; sfx(s, SFX_CURSOR); }
    if ((P & BTN_RIGHT) && s->samplePage < SAMPLE_PAGES - 1) { s->samplePage++; sfx(s, SFX_CURSOR); }
    if (P & BTN_A) { if (!wasFx) s->samplePop = s->frameCount + 1; sfx(s, SFX_SELECT); }
    if (P & BTN_L) { s->idleFull = !s->idleFull; say(s, s->idleFull ? "Idle: full" : "Idle: blinking only"); sfx(s, SFX_CURSOR); }
    if (P & BTN_R) { s->sampleCrowd = !s->sampleCrowd; sfx(s, SFX_CURSOR); }
    if (P & (BTN_B | BTN_SELECT | BTN_START)) { s->screen = SCR_TITLE; sfx(s, SFX_MENU); }
    const bool isFx = s->screen == SCR_SAMPLE && s->samplePage == SAMPLE_PAGE_FX;
    if (wasFx && !isFx) fxpage_leave(s);
    else if (!wasFx && isFx) fxpage_enter(s);
}

void session_frame(Session *s, const Input *inp) {
    Input in = *inp;
    s->nSfx = 0;
    s->nFrameEvents = 0;
    // The Earthquake's shake counts down every frame, whatever the screen (the GBA's main loop does it after drawing:
    // a quake set during a frame is drawn at full strength first).
    if (s->anim.quake > 0) s->anim.quake--;
    // Touch buttons act like the matching GBA key press.
    if (s->screen == SCR_PLAY) {
        if (in.touch == TA_UNDO) in.pressed |= BTN_L;
        else if (in.touch == TA_NIGHT) in.pressed |= BTN_R;
    }
    if (in.touch == TA_MENU && (s->screen == SCR_PLAY || s->screen == SCR_PAUSE)) in.pressed |= BTN_START;
    // Pause items press the pause menu's button for that item.
    if (s->screen == SCR_PAUSE && in.touch >= TA_TITLE0 && in.touch < TA_TITLE0 + PAUSE_ITEMS) {
        static const uint16_t PAUSE_BUTTON[PAUSE_ITEMS] = {
            [PI_RESUME] = BTN_A, [PI_HELP] = BTN_R, [PI_MUSIC] = BTN_L, [PI_TIPS] = BTN_SELECT, [PI_TITLE] = BTN_B};
        in.pressed |= PAUSE_BUTTON[in.touch - TA_TITLE0];
    }
    // How to Play and the gallery: Back is B, Prev and Next the page keys.
    if (s->screen == SCR_HELP || s->screen == SCR_SAMPLE) {
        if (in.touch == TA_BACK) in.pressed |= BTN_B;
        else if (in.touch == TA_PAGE_PREV) in.pressed |= BTN_LEFT;
        else if (in.touch == TA_PAGE_NEXT) in.pressed |= BTN_RIGHT;
    }
    // Placing a reward: the four directions are the D-pad, Place is A.
    if (s->screen == SCR_PLAY && s->g.phase == PH_PLACE) {
        if (in.touch == TA_LEFT) in.pressed |= BTN_LEFT;
        else if (in.touch == TA_RIGHT) in.pressed |= BTN_RIGHT;
        else if (in.touch == TA_UP) in.pressed |= BTN_UP;
        else if (in.touch == TA_DOWN) in.pressed |= BTN_DOWN;
        else if (in.touch == TA_PLACE) in.pressed |= BTN_A;
    }
    switch (s->screen) {
    case SCR_TITLE: title_frame(s, &in); break;
    case SCR_PLAY: play_frame(s, &in); break;
    case SCR_PAUSE: pause_frame(s, &in); break;
    case SCR_HELP: help_frame(s, &in); break;
    case SCR_SAMPLE: sample_frame(s, &in); break;
    }
    if (s->screen == SCR_PAUSE || s->screen == SCR_HELP)   // the floating words wait while paused
        for (int i = 0; i < s->floats.n; i++) s->floats.t[i].start++;
    s->frameCount++;
}

// The song for what is on screen, as source/main.c's loop picks it: the title plays the day tune, game over is quiet,
// a night plays the Rat King's song on boss days and the night song otherwise, anything else the day tune.
int session_song(const Session *s) {
    bool title = s->screen == SCR_TITLE || s->screen == SCR_SAMPLE || (s->screen == SCR_HELP && s->helpReturn == SCR_TITLE);
    if (title) return MUS_DAY;
    if (s->g.phase == PH_OVER) return MUS_NONE;
    if (s->g.phase == PH_NIGHT) return game_is_boss_day(s->g.day) ? MUS_KING : MUS_NIGHT;
    return MUS_DAY;
}
