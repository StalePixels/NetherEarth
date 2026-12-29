/* Once, at the start: our art and the painted pictures come to the form that the view
 * draws from. */
#include <string.h>
#include "inside.h"

extern const uint8_t art_ground[], art_palette[], art_fire[];

uint8_t thing_look[9], thing_up[9];
uint8_t faces[16];

#define WORK ((uint8_t *)0x6000)
#define ART(p) (WINDOW + ((uint16_t)(p) & 0x1FFF))

static uint8_t to_page;
static uint16_t to_at;

/* Turns a picture from rows to columns. `more` is added to the colours of robots. */
static void turn(const pic_t *pic, look_t *l, uint8_t more)
{
    uint8_t w = (uint8_t)pic->w, h = (uint8_t)pic->h, x, y, v;
    const uint8_t *from;
    uint8_t *to;

    if (to_at + (uint16_t)w * h > 8192) {
        to_at = 0;
        ++to_page;
    }
    l->page = to_page;
    l->at = to_at;
    l->w = w;
    l->h = h;
    window(pic->page);
    ZXN_NEXTREGA(REG_MMU3, to_page);
    to = WORK + to_at;
    for (x = 0; x != w; ++x) {
        from = WINDOW + pic->off + x;
        for (y = h; y; --y, from += w) {
            v = *from;
            *to++ = v == PIC_TRANSPARENT ? v : v + more;
        }
    }
    to_at += (uint16_t)w * h;
}

static void palettes(void)
{
    const uint8_t *p;
    uint8_t i;
    uint16_t n;

    window(PAGE_ART);
    for (i = 0; i != 2; ++i) {
        ZXN_NEXTREGA(REG_PALETTE_CONTROL, i ? 0x10 : 0x20);     /* Layer 2 last, sprites first */
        ZXN_NEXTREG(REG_PALETTE_INDEX, 0);
        p = ART(art_palette);
        for (n = 512; n; --n)
            ZXN_NEXTREGA(REG_PALETTE_VALUE_16, *p++);
    }
}

void *view_load(void)
{
    static pic_t pic;
    uint8_t n, k, x;
    uint8_t *to;

    palettes();
    /* open ground, as it lies in two pages of a ring */
    for (x = 0; x != 64; ++x) {
        ZXN_NEXTREGA(REG_MMU3, PAGE_SAND + (x >> 5));
        to = WORK + ((uint16_t)(x & 31) << 8);
        for (k = 4; k; --k, to += 64)
            memcpy(to, ART(art_ground) + ((uint16_t)x << 6), 64);
    }
    to_page = PAGE_PICS;
    to_at = 0;
    /* the table has no 19 and 20: they are the ship again */
    for (n = 0; n != LOOKS; ++n)
        if (n != 19 && n != 20) {
            pic_get(n < 19 ? n : n - 2, &pic);
            turn(&pic, looks + n, 0);
        }
    for (n = 0; n != PARTS; ++n) {
        pic_get(n + FIRST_PART - 2, &pic);
        turn(&pic, looks + LOOKS + n, 16);
    }
    for (n = 0; n != 32; ++n)
        part_look[n] = orig(0xD6C8 + n) + FIRST_PART;
    for (n = 0; n != 9; ++n) {
        thing_look[n] = orig(0xCE56 + n);
        thing_up[n] = orig(0xCE5F + n);
    }
    faces[2] = 1;
    faces[4] = 2;
    faces[8] = 3;
    movers_start();
    ZXN_NEXTREG(REG_MMU3, 11);
    return 0;
}
