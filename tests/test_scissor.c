// Host tests for the screen-rect -> GPU scissor mapping (scissor.h): the top screen's framebuffer is rotated, 240 wide
// and 400 tall, so a rect on the 400x240 screen turns and flips. The formula is checked on screen separately.
#include "scissor.h"
#include <stdio.h>

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, msg); failures++; } } while (0)

static int same(ScissorRect r, int left, int top, int right, int bottom) {
    return r.left == left && r.top == top && r.right == right && r.bottom == bottom;
}

int test_scissor_run(void) {
    failures = 0;
    CHECK(same(scissor_rect(0, 0, 400, 240), 0, 0, 240, 400), "the whole screen is the whole framebuffer");
    // The wall strip over the third column: x 152..184, y 0..22.
    CHECK(same(scissor_rect(152, 0, 32, 22), 218, 216, 240, 248), "a wall-strip cell turns to the framebuffer's top edge");
    CHECK(same(scissor_rect(88, 22, 224, 160), 58, 88, 218, 312), "the board's rect");
    CHECK(same(scissor_rect(399, 239, 1, 1), 0, 0, 1, 1), "the bottom-right pixel is the framebuffer's first");
    ScissorRect r = scissor_rect(10, 20, 30, 40);
    CHECK(r.right - r.left == 40 && r.bottom - r.top == 30, "width and height swap");
    return failures;
}
