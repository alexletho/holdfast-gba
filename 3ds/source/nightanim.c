#include "nightanim.h"
#include <string.h>

void nightanim_reset(NightAnim *a) { memset(a, 0, sizeof *a); }

bool nightanim_ghost_live(const MouseGhost *g, uint32_t frame) {
    return g->start && frame >= g->start && frame - g->start < (uint32_t)(g->kind ? GHOST_BITE_FRAMES : GHOST_DIE_FRAMES);
}

static void add_ghost(NightAnim *a, const CEvent *c, uint32_t frame, uint8_t kind) {
    // Slots are filled in turn, so the one up next is always the oldest.
    a->ghosts[a->nextGhost] = (MouseGhost){c->etype, c->x < 0 ? 0 : (uint8_t)c->x, c->ey, c->enemyId, frame, kind};
    a->nextGhost = (uint8_t)((a->nextGhost + 1) % MAX_GHOSTS);
}

void nightanim_events(NightAnim *a, const Game *g, const CEvent *ev, int n, uint32_t frame, bool tookDamage) {
    (void)g;
    for (int i = 0; i < n; i++) {
        const CEvent *c = &ev[i];
        if (c->type == CE_DIED) add_ghost(a, c, frame, 0);
        else if (c->type == CE_BASEHIT) { add_ghost(a, c, frame, 1); a->flinch = frame; }
        else if (c->type == CE_NIGHT_OVER) { if (!tookDamage) a->cheer = frame; }   // a clean night: the cats cheer at dawn
        else if (c->type == CE_SHOT) {
            if (c->x < 0 || c->x >= BW || c->y < 0 || c->y >= BH || c->value < 0 || c->value >= BW) continue;
            // The cat fires (not again until most of the last shot is done), facing its target's lane.
            uint32_t *w = &a->shot[c->y][c->x];
            if (!*w || frame - *w > 10) {
                *w = frame;
                a->shotDir[c->y][c->x] = c->value < c->x ? -1 : 1;
            }
        }
    }
}
