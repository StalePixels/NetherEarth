/* The window of the world: opening it, a frame of it, and the light of a blast. */
#include <string.h>
#include "inside.h"

static void screen_on(void)
{
    ZXN_NEXTREG(REG_LAYER_2_MODE, 0x10);      /* 320 x 256 */
    ZXN_NEXTREG(REG_CLIP_WINDOW_CONTROL, 0x03);
    /* the window, in Layer 2 and for sprites: across in steps of 2 */
    ZXN_NEXTREGA(REG_CLIP_WINDOW_LAYER_2, view_left >> 1);
    ZXN_NEXTREGA(REG_CLIP_WINDOW_LAYER_2, (view_left >> 1) + VIEW_W / 2 - 1);
    ZXN_NEXTREG(REG_CLIP_WINDOW_LAYER_2, VIEW_AT);
    ZXN_NEXTREGA(REG_CLIP_WINDOW_LAYER_2, (uint8_t)(VIEW_AT + VIEW_H - 1));
    ZXN_NEXTREGA(REG_CLIP_WINDOW_SPRITES, view_left >> 1);
    ZXN_NEXTREGA(REG_CLIP_WINDOW_SPRITES, (view_left >> 1) + VIEW_W / 2 - 1);
    ZXN_NEXTREG(REG_CLIP_WINDOW_SPRITES, VIEW_AT);
    ZXN_NEXTREGA(REG_CLIP_WINDOW_SPRITES, (uint8_t)(VIEW_AT + VIEW_H - 1));
    ZXN_NEXTREG(REG_SPRITE_TRANSPARENCY_INDEX, PIC_TRANSPARENT);
    /* sprites on, over the border, clipped there, the first one on top; the order is
     * sprites, tilemap, Layer 2 */
    ZXN_NEXTREGA(REG_SPRITE_LAYER_SYSTEM, 0x63 | 0x08);
    ZXN_NEXTREG(REG_DISPLAY, 0x80);
}

void *view_open(void)
{
    uint8_t n;

    movers_new();
    ground_all();
    /* one new robot in each round */
    for (n = 20; n; --n) {
        movers_make();
        movers_out();
    }
    frame();
    screen_on();
    return 0;
}

void *view_close(void)
{
    movers_off();
    ZXN_NEXTREG(REG_DISPLAY, 0);
    return 0;
}

void *view_out(void)
{
    movers_out();
    return 0;
}

void *view_make(void)
{
    if (ground_new) {
        ground_new = 0;
        movers_again();
    }
    ground_step();
    STAGE(6);
    movers_make();
    return 0;
}

void *view_pass(void)
{
    ground_moved();
    return 0;
}

/* --- the light of a blast ------------------------------------------------------------------ */

#define SAND 8

extern const uint8_t art_palette[];

static void ramp_set(uint8_t from)
{
    const uint8_t *p;
    uint8_t n;

    window(PAGE_ART);
    p = WINDOW + ((uint16_t)art_palette & 0x1FFF) + ((uint16_t)from << 1);
    ZXN_NEXTREG(REG_PALETTE_CONTROL, 0x10);
    ZXN_NEXTREG(REG_PALETTE_INDEX, SAND);
    for (n = 16; n; --n)
        ZXN_NEXTREGA(REG_PALETTE_VALUE_16, *p++);
}

/* The world stands still for it, as in the original. */
void *view_flash(void)
{
    static const uint8_t ramps[8] = { 56, 40, 64, 56, 40, 64, 40, 56 };     /* gold, rust, red */
    uint8_t n = 0;

    while (sound_is_blast()) {
        if (!(n & 3))
            ramp_set(ramps[n >> 2 & 7]);
        if (n == 12) {
            ground_new = 0;
            movers_again();
            ground_step();
            movers_make();
        }
        frame();
        movers_out();
        /* the ground shakes */
        if (n < 120 && n & 2) {
            ZXN_NEXTREGA(REG_LAYER_2_OFFSET_Y, ZXN_READ_REG(REG_LAYER_2_OFFSET_Y) + 1);
        }
        if (n != 255)
            ++n;
    }
    ramp_set(SAND);
    return 0;
}
