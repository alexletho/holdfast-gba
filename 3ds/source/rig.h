// Puppets: characters drawn in parts (tools/asset-generator Art3DS writes the parts atlas and rigdata.c).
// A Pose moves parts by role, relative to where they rest; rig_solve turns it into where each part's image is
// drawn. Platform-free, so the host tests check the maths.
#ifndef HOLDFAST_RIG_H
#define HOLDFAST_RIG_H

#include <stdbool.h>
#include <stdint.h>

enum {
    ROLE_NONE, ROLE_GLOW, ROLE_CARD, ROLE_STAR1, ROLE_STAR2, ROLE_STAR3, ROLE_STAR4,
    ROLE_BODY, ROLE_HEAD, ROLE_EYES, ROLE_EYES_SHUT, ROLE_EAR_L, ROLE_EAR_R, ROLE_TAIL, ROLE_PAW_L, ROLE_PAW_R,
    ROLE_SCARF, ROLE_HAT, ROLE_LEG_FL, ROLE_LEG_FR, ROLE_LEG_BL, ROLE_LEG_BR, ROLE_SHADOW, ROLE_THREAD, ROLE_BALL,
    ROLE_GUN, ROLE_MUZZLE, ROLE_BOW, ROLE_STRING_U, ROLE_STRING_L, ROLE_PUFF,
    ROLE_LID, ROLE_GLINT, ROLE_LEAF, ROLE_ITEM,
    ROLE_ARMOR, ROLE_CROWN, ROLE_CAPE,   // the Rat's helmet and plate, the Rat King's crown and cape
    ROLE_MOUTH, ROLE_MOUTH_OPEN,         // the guide's closed mouth and open mouth (one shows at a time)
    ROLE_COUNT
};

// One part at rest. Positions are screen px (at scale 1) from the rig's origin, the top-left of its cell.
typedef struct {
    uint16_t sprite;   // index in the parts atlas
    int8_t parent;     // earlier index in the same table, -1 = none
    uint8_t role;
    float px, py;      // the pivot: the point the part turns and scales around
    float cx, cy;      // the image's centre, from the pivot
} RigPart;

// parts are listed parents first; order is back to front.
typedef struct { const RigPart *parts; const uint8_t *order; uint8_t n; } Rig;

// How one role is moved from rest, in its parent's frame: a shift in px, a turn in radians (clockwise on screen,
// as y points down), a scale, an opacity. Hidden parts are not drawn (their children still are).
// A negative scale mirrors the part and everything on it (a Gun Cat facing left: BODY sx = -1).
typedef struct { float dx, dy, angle, sx, sy, alpha; bool hidden; } PartPose;
// flash: 0..1 toward white, the whole puppet; frost: 0..1 toward ice blue (a slowed mouse); the flash wins when both apply
typedef struct { PartPose role[ROLE_COUNT]; float flash, frost; } Pose;

void pose_rest(Pose *p);

// Where to draw one part's image: its centre on screen, its turn and scale (at 2x art, so draw at 0.5 x sx).
typedef struct { uint16_t sprite; float x, y, angle, sx, sy, alpha; } PartDraw;

// Places rig r posed as p with its origin at (ox, oy), the whole puppet scaled by (sx, sy) around the origin.
// Fills out[] (room for r->n) back to front and returns how many to draw.
int rig_solve(const Rig *r, const Pose *p, float ox, float oy, float sx, float sy, PartDraw *out);

#endif
