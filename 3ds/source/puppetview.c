#include "puppetview.h"
#include <3ds.h>
#include <citro2d.h>
#include <math.h>
#include "rigdata.h"

#define Z 0.5f

static C2D_SpriteSheet sheet;

void puppetview_init(void) {
    sheet = C2D_SpriteSheetLoad("romfs:/gfx/parts.t3x");
    if (!sheet) svcBreak(USERBREAK_PANIC);
    // The rig tables number the atlas's images; a stale atlas or rigdata.c (one regenerated without the other)
    // would draw the wrong parts.
    if (C2D_SpriteSheetCount(sheet) != PARTS_COUNT) svcBreak(USERBREAK_PANIC);
    for (size_t i = 0; i < C2D_SpriteSheetCount(sheet); i++)
        C3D_TexSetFilter(C2D_SpriteSheetGetImage(sheet, i).tex, GPU_LINEAR, GPU_LINEAR);
}

void puppetview_exit(void) {
    if (sheet) C2D_SpriteSheetFree(sheet);
    sheet = NULL;
}

void puppet_draw(const Rig *r, const Pose *p, float ox, float oy, float sx, float sy, float alpha) {
    if (!sheet) return;
    PartDraw d[64];
    int n = rig_solve(r, p, ox, oy, sx, sy, d);
    for (int i = 0; i < n; i++) {
        float a = d[i].alpha * alpha;
        if (a <= 0.01f) continue;
        C2D_ImageTint tint;
        bool tinted = a < 0.999f || p->flash > 0 || p->frost > 0;
        if (tinted) {
            // The white flash wins over the frost (a hit slowed mouse flashes); frost tints toward ice blue.
            if (p->flash > 0) C2D_PlainImageTint(&tint, C2D_Color32f(1, 1, 1, a), p->flash);
            else if (p->frost > 0) C2D_PlainImageTint(&tint, C2D_Color32(150, 210, 255, (u8)(a * 255.0f + 0.5f)), 0.45f * p->frost);
            else C2D_AlphaImageTint(&tint, a);
        }
        // C2D_DrawImageAtRotated would do, but for a mirrored part (negative scale): citro2d flips the image for a
        // negative width yet places it from -center with the width's size, so the centre must stay positive.
        C2D_Image img = C2D_SpriteSheetGetImage(sheet, d[i].sprite);
        float w = 0.5f * d[i].sx * img.subtex->width, h = 0.5f * d[i].sy * img.subtex->height;
        C2D_DrawParams dp = {{d[i].x, d[i].y, w, h}, {fabsf(w) / 2, fabsf(h) / 2}, Z, d[i].angle};
        C2D_DrawImage(img, &dp, tinted ? &tint : NULL);
    }
}
