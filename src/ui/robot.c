/* The pictures of the construction screen, on Layer 2 without a scroll. */
#include <string.h>
#include "ui.h"

#define PAPER 2

static uint8_t *screen_at(uint16_t x, uint8_t y)
{
    ZXN_NEXTREGA(REG_MMU3, PAGE_RING_1 + (uint8_t)(x >> 5));
    return (uint8_t *)0x6000 + ((uint16_t)((uint8_t)x & 31) << 8) + y;
}

/* A picture on the plain screen, with its bottom row at y. */
static void look_put(const look_t *l, uint16_t x, uint8_t y)
{
    const uint8_t *from = WINDOW + l->at;
    uint8_t *to, w, h;

    window(l->page);
    for (w = l->w; w; --w, ++x) {
        to = screen_at(x, y + 1 - l->h);
        for (h = l->h; h; --h, ++to, ++from)
            if (*from != PIC_TRANSPARENT)
                *to = *from;
    }
}

static void area_clear(uint16_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t c)
{
    for (; w; --w, ++x)
        memset(screen_at(x, y), c, h);
}

void build_picture(void)
{
    uint8_t n;

    for (n = 0; n != 10; ++n) {
        ZXN_NEXTREGA(REG_MMU3, PAGE_RING_1 + n);
        memset((uint8_t *)0x6000, PAPER, 8192);
    }
    /* electronics is the first line, bipod the last */
    for (n = 0; n != 8; ++n) {
        area_clear(188, 1 + (n << 5), 36, 30, 3);
        look_put(looks + part_look[((7 - n) << 2) + 2], 194, 29 + (n << 5));
    }
    area_clear(8, 176, 40, 74, 3);
    ZXN_NEXTREG(REG_MMU3, 11);
    ZXN_NEXTREG(REG_LAYER_2_OFFSET_X, 0);
    ZXN_NEXTREG(REG_LAYER_2_X9, 0);
    ZXN_NEXTREG(REG_LAYER_2_OFFSET_Y, 0);
    ZXN_NEXTREGA(REG_LAYER_2_RAM_BANK, PAGE_RING_1 >> 1);
    ZXN_NEXTREG(REG_LAYER_2_MODE, 0x10);
    ZXN_NEXTREG(REG_CLIP_WINDOW_CONTROL, 0x01);
    ZXN_NEXTREG(REG_CLIP_WINDOW_LAYER_2, 0);
    ZXN_NEXTREG(REG_CLIP_WINDOW_LAYER_2, 159);
    ZXN_NEXTREG(REG_CLIP_WINDOW_LAYER_2, 0);
    ZXN_NEXTREG(REG_CLIP_WINDOW_LAYER_2, 255);
    ZXN_NEXTREG(REG_SPRITE_LAYER_SYSTEM, 0x08);
    ZXN_NEXTREG(REG_DISPLAY, 0x80);
}

/* The robot of new_parts, as it looks to the front. */
void build_robot(void)
{
    uint8_t n, c, parts = new_parts, y = 247;

    /* a bright edge at the parts that it has */
    for (n = 0; n != 8; ++n) {
        c = new_parts & (uint8_t)(0x80 >> n) ? 62 : 4;
        area_clear(188, 1 + (n << 5), 36, 1, c);
        area_clear(188, 30 + (n << 5), 36, 1, c);
        area_clear(188, 1 + (n << 5), 1, 30, c);
        area_clear(223, 1 + (n << 5), 1, 30, c);
    }
    area_clear(8, 176, 40, 74, 3);
    for (n = 0; n != 8; ++n, parts >>= 1)
        if (parts & 1) {
            look_put(looks + part_look[(n << 2) + 2], 16, y);
            y -= part_high[n];
        }
    ZXN_NEXTREG(REG_MMU3, 11);
}
