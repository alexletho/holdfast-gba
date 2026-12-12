// The GBA's board playback (source/main.c: sync_display, next_phase, finish_phase, update_animation, the state
// changes inside draw_movers, start_shuffle_anim) with the drawing and sound playback taken out: sounds and
// messages are left in a->sfx / a->msg for the session, pixels are the 3DS top screen's (layout.h).
#include "boardanim.h"
#include "sfx.h"
#include "texts.h"
#include <stdio.h>
#include <string.h>

// The GBA's falling bounce is in 24-px cells; the 3DS cells are CELLPX.
static const int8_t BOUNCE[4] = {3, 4, 2, 1};

static Tile *disp_at(BoardAnim *a, int x, int y) { return y == WALL_ROW ? &a->next[x] : y == WATER_ROW ? &a->water[x] : &a->board[y][x]; }

static void sfx(BoardAnim *a, int id) { if (a->nSfx < (int)sizeof a->sfx) a->sfx[a->nSfx++] = (uint8_t)id; }
static void say(BoardAnim *a, const char *t) { snprintf(a->msg, sizeof a->msg, "%s", t); a->msgWhere = MSG_BOTTOM; }
// A message that floats over the field: at cell (x, y) from `frame`, or mid-field when the cell is off the board (x < 0).
static void say_float(BoardAnim *a, const char *t, int x, int y, uint32_t frame) {
    say(a, t);
    a->msgWhere = x < 0 ? MSG_FIELD : MSG_CELL; a->msgX = (int8_t)x; a->msgY = (int8_t)y; a->msgFrame = frame;
}
static void clear_out(BoardAnim *a) { a->nSfx = 0; a->msg[0] = 0; a->msgWhere = MSG_BOTTOM; }

static void show(BoardAnim *a, const Game *g) {
    memcpy(a->board, g->board, sizeof a->board);
    memcpy(a->next, g->next, sizeof a->next);
    memcpy(a->water, g->water, sizeof a->water);
}
// The GBA's end of playback: the board as the rules have it, nothing in flight (pops keep playing).
static void stop(BoardAnim *a, const Game *g) {
    a->animating = false;
    a->nMovers = a->nWrites = 0;
    show(a, g);
}

static void add_mover(BoardAnim *a, Tile t, int x0, int y0, int x1, int y1, int delay, int dur, int ease, uint32_t frame) {
    if (a->nMovers >= BA_MOVERS || !t.id) return;
    a->movers[a->nMovers++] = (Mover){t, (int16_t)x0, (int16_t)y0, (int16_t)x1, (int16_t)y1, (uint8_t)delay, (uint8_t)dur,
                                      (uint8_t)ease, 0, -1, -1, frame + (uint32_t)delay, 0};
}
static void add_write(BoardAnim *a, int x, int y, Tile t) {
    if (a->nWrites >= BA_MOVERS) return;
    a->writes[a->nWrites].x = (int8_t)x; a->writes[a->nWrites].y = (int8_t)y; a->writes[a->nWrites].t = t; a->nWrites++;
}
static void add_bonus(BoardAnim *a, int x, int y, uint32_t frame) {
    if (a->nBonus >= BA_BONUSES) { memmove(a->bonus, a->bonus + 1, (BA_BONUSES - 1) * sizeof a->bonus[0]); a->nBonus = BA_BONUSES - 1; }
    a->bonus[a->nBonus++] = (BonusMark){(int8_t)x, (int8_t)y, frame};
}
static void add_pop(BoardAnim *a, uint16_t id, uint32_t frame) {
    if (!id) return;
    if (a->nPops >= BA_POPS) { memmove(a->pops, a->pops + 1, (BA_POPS - 1) * sizeof a->pops[0]); a->nPops = BA_POPS - 1; }
    a->pops[a->nPops++] = (PopMark){id, frame};
}

// Build the next phase from the event log, starting at `frame`. False when the log is done.
static bool next_phase(BoardAnim *a, const EventLog *log, uint32_t frame) {
    a->nMovers = a->nWrites = 0;
    a->phaseT = 0;
    a->phaseLen = 0;
    int n = log ? log->n : 0;
    char t[32];
    while (a->evPos < n) {
        const Event *e = &log->e[a->evPos];
        switch (e->type) {
        case EV_SWAP: {
            Tile ta = *disp_at(a, e->ax, e->ay), tb = *disp_at(a, e->bx, e->by);
            disp_at(a, e->ax, e->ay)->id = 0;
            disp_at(a, e->bx, e->by)->id = 0;
            add_mover(a, ta, cell_x(e->ax), cell_y(e->ay), cell_x(e->bx), cell_y(e->by), 0, 14, 0, frame);
            add_mover(a, tb, cell_x(e->bx), cell_y(e->by), cell_x(e->ax), cell_y(e->ay), 0, 14, 3, frame);   // the pushed one eases out
            add_write(a, e->bx, e->by, ta);
            add_write(a, e->ax, e->ay, tb);
            a->phaseLen = 15;
            a->evPos++;
            return true;
        }
        case EV_REMOVE: {
            sfx(a, e->value == 1 ? SFX_HEAL : e->value == 2 ? SFX_CACHE : SFX_MENU);
            Tile tile = *disp_at(a, e->ax, e->ay);
            disp_at(a, e->ax, e->ay)->id = 0;
            int tx = cell_x(e->ax), ty = cell_y(e->ay);
            int ease = 0, dur = 12;
            if (e->value == 1) ty = cell_y(WALL_ROW);   // into the wall: heal
            else if (e->value == 0) {
                // Tossed off the map: it flies the way it was pushed (bx/by = step) until it leaves the screen.
                if (e->bx < 0) tx = -CELLPX - 8;
                else if (e->bx > 0) tx = BA_SCREEN_W + 8;
                else ty = BA_SCREEN_H + 8;
                ease = 2; dur = 16;
            }
            int before = a->nMovers;
            add_mover(a, tile, cell_x(e->ax), cell_y(e->ay), tx, ty, 0, dur, ease, frame);
            if (a->nMovers > before) a->movers[before].style = (uint8_t)e->value;
            if (e->value == 1) say(a, "+1 heart!");
            a->phaseLen = 13;
            a->evPos++;
            return true;
        }
        case EV_CONSUME:
        case EV_MERGE: {
            int snd = SFX_MATCH;
            while (a->evPos < n && (log->e[a->evPos].type == EV_CONSUME || log->e[a->evPos].type == EV_MERGE ||
                                    log->e[a->evPos].type == EV_BONUS)) {
                const Event *m = &log->e[a->evPos++];
                if (m->type == EV_CONSUME) {
                    Tile tile = *disp_at(a, m->ax, m->ay);
                    disp_at(a, m->ax, m->ay)->id = 0;
                    add_mover(a, tile, cell_x(m->ax), cell_y(m->ay), cell_x(m->bx), cell_y(m->by), 0, 14, 0, frame);
                } else if (m->type == EV_MERGE) {
                    add_write(a, m->ax, m->ay, m->tile);
                    add_pop(a, m->tile.id, frame + 12);   // as the tiles arrive
                    if (m->tile.tier >= 2) snd = SFX_UPGRADE;
                    else if (m->tile.kind != K_CACHE && snd != SFX_UPGRADE) snd = SFX_BUILD;
                    if (m->tile.kind == K_CACHE) { snprintf(t, sizeof t, "%s!", CHEST_NAME[m->tile.tier <= MAX_TIER ? m->tile.tier : MAX_TIER]); say(a, t); }
                    else if (m->tile.tier == 1 && m->tile.kind < K_COUNT) { snprintf(t, sizeof t, "%s!", BUILT_NAME[m->tile.kind]); say(a, t); }
                } else {
                    if (m->tile.kind <= 1) add_bonus(a, m->ax, m->ay, frame + 12);
                    snprintf(t, sizeof t, "+%d%s", m->value, m->value == 1 ? " move" : " moves"); say_float(a, t, m->ax, m->ay, frame + 12);
                }
            }
            a->phaseLen = 16;
            sfx(a, snd);
            return true;
        }
        case EV_FALL: {
            int longest = 0;
            while (a->evPos < n && log->e[a->evPos].type == EV_FALL) {
                const Event *f = &log->e[a->evPos++];
                int fromY = f->ay < 0 ? WALL_ROW : f->ay;
                int delay = f->ay < -1 ? (-f->ay - 1) * 5 : 0;
                if (f->ay >= 0) disp_at(a, f->ax, f->ay)->id = 0;
                else if (f->ay == -1) a->next[f->ax].id = 0;
                int dur = 6 + 3 * (f->by - fromY);
                add_mover(a, f->tile, cell_x(f->ax), cell_y(fromY), cell_x(f->bx), cell_y(f->by), delay, dur, 1, frame);
                add_write(a, f->bx, f->by, f->tile);
                if (delay + dur > longest) longest = delay + dur;
            }
            a->phaseLen = longest + 1;
            return true;
        }
        case EV_BONUS:
            sfx(a, SFX_BONUS);
            if (e->tile.kind <= 1) add_bonus(a, e->ax, e->ay, frame);
            if (e->tile.kind == 1) snprintf(t, sizeof t, "Combo! +%d", e->value);
            else snprintf(t, sizeof t, "+%d%s", e->value, e->value == 1 ? " move" : " moves");
            say_float(a, t, e->tile.kind == 1 ? -1 : e->ax, e->ay, frame);
            a->evPos++;
            break;
        case EV_UPGRADED:
            *disp_at(a, e->ax, e->ay) = e->tile;
            add_pop(a, e->tile.id, frame);
            a->evPos++;
            a->phaseLen = 10;
            return true;
        case EV_WALL:
            sfx(a, SFX_UPGRADE);
            a->evPos++;
            a->phaseLen = 20;
            say(a, "The wall changed!");
            return true;
        default:   // EV_HEAL, EV_STEP_END
            a->evPos++;
            break;
        }
    }
    return false;
}

static void finish_phase(BoardAnim *a, const Game *g) {
    for (int i = 0; i < a->nWrites; i++) *disp_at(a, a->writes[i].x, a->writes[i].y) = a->writes[i].t;
    // Wall slots show whatever is waiting now.
    for (int x = 0; x < BW; x++) if (!a->next[x].id) a->next[x] = g->next[x];
    a->nMovers = a->nWrites = 0;
}

// What the GBA's draw_movers changes on the board at this phaseT: a tile lifts off its old cell as it starts, and
// goes onto its new one as it lands.
static void settle_movers(BoardAnim *a) {
    for (int i = 0; i < a->nMovers; i++) {
        Mover *m = &a->movers[i];
        if (m->done) continue;
        int t = a->phaseT - m->delay;
        if (t < 0) continue;
        if (t == 0 && m->fromX >= 0 && a->board[m->fromY][m->fromX].id == m->tile.id) a->board[m->fromY][m->fromX].id = 0;
        if (t >= m->dur) {
            m->done = 1;
            for (int k = 0; k < a->nWrites; k++)
                if (a->writes[k].t.id == m->tile.id) *disp_at(a, a->writes[k].x, a->writes[k].y) = a->writes[k].t;
        }
    }
}

void boardanim_sync(BoardAnim *a, const Game *g) {
    stop(a, g);
    a->phaseT = a->phaseLen = a->evPos = 0;
    a->quake = 0;
    a->nPops = a->nBonus = 0;
    clear_out(a);
}

void boardanim_start(BoardAnim *a, const Game *g, const EventLog *log, uint32_t frame) {
    clear_out(a);
    a->evPos = 0;
    a->animating = true;
    if (!next_phase(a, log, frame)) { stop(a, g); return; }
    settle_movers(a);
}

// Earthquake: last night's board is still on screen; every tile flies to where the quake put it.
void boardanim_start_shuffle(BoardAnim *a, const Game *g, uint32_t frame) {
    clear_out(a);
    a->nMovers = a->nWrites = 0;
    int n = 0;
    for (int y = 0; y < BH; y++)
        for (int x = 0; x < BW; x++) {
            Tile t = g->board[y][x];
            if (!t.id) continue;
            int ox = -1, oy = -1;
            for (int yy = 0; yy < BH && ox < 0; yy++)
                for (int xx = 0; xx < BW; xx++) if (a->board[yy][xx].id == t.id) { ox = xx; oy = yy; break; }
            if (ox == x && oy == y) continue;
            if (ox < 0) { a->board[y][x] = t; continue; }
            int before = a->nMovers;
            add_mover(a, t, cell_x(ox), cell_y(oy), cell_x(x), cell_y(y), 12 + (n * 7) % 30, 14, 0, frame);
            if (a->nMovers > before) { a->movers[before].fromX = (int8_t)ox; a->movers[before].fromY = (int8_t)oy; }
            add_write(a, x, y, t);
            n++;
        }
    memcpy(a->next, g->next, sizeof a->next);
    memcpy(a->water, g->water, sizeof a->water);
    a->phaseT = 0; a->phaseLen = 12 + 30 + 14 + 2;
    a->evPos = MAX_EVENTS;   // no events follow (the GBA empties its log)
    a->animating = true;
    a->quake = 40;
    sfx(a, SFX_BOSS_DIE);
    say_float(a, "Earthquake!", -1, -1, frame);
}

// A new game: the board is empty and every cell falls in from above, a column 3 frames after the one before it.
void boardanim_start_drop(BoardAnim *a, const Game *g, uint32_t frame) {
    clear_out(a);
    memset(a->board, 0, sizeof a->board);
    memcpy(a->next, g->next, sizeof a->next);
    memcpy(a->water, g->water, sizeof a->water);
    a->nMovers = a->nWrites = a->nPops = a->nBonus = 0;
    int longest = 0;
    for (int x = 0; x < BW; x++)
        for (int y = 0; y < BH; y++) {
            Tile t = g->board[y][x];
            if (!t.id) { a->board[y][x] = t; continue; }
            int delay = x * 3, dur = 10 + 3 * y;   // the lower rows fall farther and land later
            add_mover(a, t, cell_x(x), -CELLPX, cell_x(x), cell_y(y), delay, dur, 1, frame);
            add_write(a, x, y, t);
            if (delay + dur > longest) longest = delay + dur;
        }
    a->phaseT = 0; a->phaseLen = longest + 1;
    a->evPos = MAX_EVENTS;   // no events follow
    a->animating = true;
    a->quake = 0;
}

void boardanim_step(BoardAnim *a, const Game *g, const EventLog *log, uint32_t frame) {
    clear_out(a);
    if (!a->animating) return;
    a->phaseT++;
    if (a->phaseT >= a->phaseLen) {
        finish_phase(a, g);
        if (!next_phase(a, log, frame)) { stop(a, g); return; }
    }
    settle_movers(a);
}

bool boardanim_mover_pos(const Mover *m, int phaseT, int *x, int *y) {
    int t = phaseT - m->delay;
    if (m->done || t < 0 || t >= m->dur) return false;
    int dx = m->x1 - m->x0, dy = m->y1 - m->y0, d = m->dur;
    if (m->ease == 3) {   // pushed aside: fast at first, slowing into its cell
        int k = d * d - (d - t) * (d - t);
        *x = m->x0 + dx * k / (d * d); *y = m->y0 + dy * k / (d * d);
    } else if (m->ease == 2) {   // tossed: speeds up as it flies off the screen
        *x = m->x0 + dx * t * t / (d * d); *y = m->y0 + dy * t * t / (d * d);
    } else if (m->ease && d >= 10) {   // falling: speed up, then a little bounce on landing
        int fall = d - 4;
        if (t < fall) { *x = m->x0 + dx * t * t / (fall * fall); *y = m->y0 + dy * t * t / (fall * fall); }
        else { *x = m->x1; *y = m->y1 - BOUNCE[t - fall] * CELLPX / 24; }
    } else {
        int num = m->ease ? t * t : t, den = m->ease ? d * d : d;
        *x = m->x0 + dx * num / den; *y = m->y0 + dy * num / den;
    }
    return true;
}

uint32_t boardanim_mover_open(const Mover *m) { return m->style == 2 ? m->start : 0; }

float boardanim_mover_alpha(const Mover *m, int phaseT) {
    if (m->ease == 2 && m->dur) {   // tossed: gone by the last frame it is drawn
        float u = (float)(phaseT - m->delay) / (float)(m->dur < BA_TOSS_SHOWN ? m->dur : BA_TOSS_SHOWN);
        return u <= 0 ? 1 : u >= 1 ? 0 : 1 - u;
    }
    if (m->style != 2 || m->dur == 0) return 1;
    float u = (float)(phaseT - m->delay) / (float)m->dur;   // slow at first, so the lid's flip shows
    return u <= 0 ? 1 : u >= 1 ? 0 : 1 - u * u;
}

float boardanim_mover_spin(const Mover *m, int phaseT) {
    if (m->ease != 2 || m->dur == 0) return 0;
    float u = (float)(phaseT - m->delay) / (float)(m->dur < BA_TOSS_SHOWN ? m->dur : BA_TOSS_SHOWN);   // 1.5 turns over what is drawn
    return u <= 0 ? 0 : 9.42478f * (u > 1 ? 1 : u);
}

uint32_t boardanim_mover_splash(const Mover *m) {
    if (m->ease != 2 || m->style != 0) return 0;
    if (m->y1 < BA_SCREEN_H && m->y0 < cell_y(WATER_ROW)) return 0;   // flew off a side from the board: no water there
    return m->start + (m->dur < BA_TOSS_SHOWN ? m->dur : BA_TOSS_SHOWN);
}

uint32_t boardanim_pop_frame(const BoardAnim *a, uint16_t id) {
    for (int i = a->nPops - 1; i >= 0; i--) if (a->pops[i].id == id) return a->pops[i].frame;
    return 0;
}
