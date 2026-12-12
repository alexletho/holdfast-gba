#include "rig.h"
#include <math.h>
#include <string.h>

void pose_rest(Pose *p) {
    memset(p, 0, sizeof *p);
    for (int i = 0; i < ROLE_COUNT; i++) { p->role[i].sx = p->role[i].sy = p->role[i].alpha = 1; }
}

// A part's frame on screen: x' = a*x + b*y + tx, y' = c*x + d*y + ty; plus the turn, scale and opacity it carries
// (drawn as a turned, scaled image: a parent's squash on a turned child is approximated, never sheared).
typedef struct { float a, b, c, d, tx, ty, angle, sx, sy, alpha; } Frame;

int rig_solve(const Rig *r, const Pose *p, float ox, float oy, float sx, float sy, PartDraw *out) {
    Frame f[64];
    PartDraw tmp[64];
    int n = r->n < 64 ? r->n : 64;
    for (int i = 0; i < n; i++) {
        const RigPart *rp = &r->parts[i];
        const PartPose *pp = &p->role[rp->role < ROLE_COUNT ? rp->role : ROLE_NONE];
        Frame parent = {sx, 0, 0, sy, ox, oy, 0, sx, sy, 1};
        float lx = rp->px, ly = rp->py;
        if (rp->parent >= 0 && rp->parent < i) { parent = f[rp->parent]; lx -= r->parts[rp->parent].px; ly -= r->parts[rp->parent].py; }
        lx += pp->dx; ly += pp->dy;
        float cs = 1, sn = 0;
        if (pp->angle != 0) { cs = cosf(pp->angle); sn = sinf(pp->angle); }
        // local = translate(lx, ly) * rotate(angle) * scale(sx, sy); this frame = parent * local
        float la = cs * pp->sx, lb = -sn * pp->sy, lc = sn * pp->sx, ld = cs * pp->sy;
        Frame *w = &f[i];
        w->a = parent.a * la + parent.b * lc; w->b = parent.a * lb + parent.b * ld;
        w->c = parent.c * la + parent.d * lc; w->d = parent.c * lb + parent.d * ld;
        w->tx = parent.a * lx + parent.b * ly + parent.tx;
        w->ty = parent.c * lx + parent.d * ly + parent.ty;
        // Under a mirrored parent a turn shows the other way round: mirror * turn(a) = turn(-a) * mirror.
        w->angle = parent.angle + ((parent.sx < 0) != (parent.sy < 0) ? -pp->angle : pp->angle);
        w->sx = parent.sx * pp->sx; w->sy = parent.sy * pp->sy;
        w->alpha = parent.alpha * pp->alpha;
        tmp[i] = (PartDraw){rp->sprite, w->a * rp->cx + w->b * rp->cy + w->tx, w->c * rp->cx + w->d * rp->cy + w->ty,
                            w->angle, w->sx, w->sy, w->alpha};
    }
    int m = 0;
    for (int k = 0; k < n; k++) {
        int i = r->order[k];
        if (i >= n || p->role[r->parts[i].role < ROLE_COUNT ? r->parts[i].role : ROLE_NONE].hidden) continue;
        out[m++] = tmp[i];
    }
    return m;
}
