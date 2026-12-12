// Where a rect on the 3DS top screen (400x240, origin top-left) lands in the GPU scissor's coordinates. Platform-free,
// so the host tests pin it. The top screen's framebuffer is rotated: 240 wide and 400 tall, so screen y runs along
// the scissor's x (flipped) and screen x along its y (flipped). This is the formula to hand to
// C3D_SetScissor(GPU_SCISSOR_NORMAL, left, top, right, bottom); it is checked against the emulator's picture
// (3ds/tools/scenery.txt), and this is the one place to fix if the clip shows elsewhere.
#ifndef HOLDFAST_SCISSOR_H
#define HOLDFAST_SCISSOR_H

typedef struct { int left, top, right, bottom; } ScissorRect;

static inline ScissorRect scissor_rect(int x, int y, int w, int h) {
    ScissorRect r = {240 - (y + h), 400 - (x + w), 240 - y, 400 - x};
    return r;
}

#endif
