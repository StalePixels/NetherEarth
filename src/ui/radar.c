/* The radar: 128 x 16 cells, 2 x 2 pixels each, in 32 x 4 tiles of its own. */
#include "ui.h"

#define RADAR_TILES ((uint8_t *)0x7000)

/* Colours of its palette (tools/art/own.py), in both pixels of a byte. */
#define C_ROUGH 0x11
#define C_MOUNTAIN 0x22
#define C_BLOCK 0x33
#define C_HUMAN 0x44
#define C_ENEMY 0x55
#define C_SHIP  0x66
#define C_PIT   0x99

static uint8_t marks[512];
static uint8_t *mark_of;             /* 256 of them, at a page of 256 */

void radar_start(void)
{
    uint16_t n;
    uint8_t p;

    mark_of = (uint8_t *)(((uint16_t)marks + 255) & 0xFF00);
    for (n = 0; n != 256; ++n) {
        p = (uint8_t)n & CELL_PIECE;
        mark_of[n] = !p ? 0 : p < 8 ? C_ROUGH : p < 12 ? C_MOUNTAIN : p < 15 ? C_PIT : C_BLOCK;
    }
}

/* A row of 128 cells from row_from, to the tiles at row_to. */
static const uint8_t *row_from;
static uint8_t *row_to;

static void row_make(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld hl,(_row_from)
    ld de,(_row_to)
    ld a,(_mark_of + 1)
    ld b,a
    ld a,32
row_tile:
    ex af,af
    ld c,(hl)
    inc hl
    ld a,(bc)
    ld (de),a
    inc e
    ld c,(hl)
    inc hl
    ld a,(bc)
    ld (de),a
    inc e
    ld c,(hl)
    inc hl
    ld a,(bc)
    ld (de),a
    inc e
    ld c,(hl)
    inc hl
    ld a,(bc)
    ld (de),a
    inc e
    ; the same again, in the pixels below
    push hl
    push bc
    ld h,d
    ld l,e
    dec l
    dec l
    dec l
    dec l
    ldi
    ldi
    ldi
    ldi
    pop bc
    ld hl,24
    add hl,de
    ex de,hl
    pop hl
    ex af,af
    dec a
    jr nz,row_tile
    ret
__endasm;
}
/* The same in C:
static void row_make(void)
{
    uint8_t t, c;

    for (t = 32; t; --t, row_to += 28)
        for (c = 4; c; --c, ++row_to)
            row_to[0] = row_to[4] = mark_of[*row_from++];
}
 */

static uint8_t *dot_at(uint16_t x, uint8_t y)
{
    x -= (uint16_t)g.radar << 3;
    if (x >= 128)
        return 0;
    return RADAR_TILES + ((uint16_t)(y >> 2) << 10) + ((x & 0x7C) << 3) + ((y & 3) << 3) + ((uint8_t)x & 3);
}

static void dot(uint16_t x, uint8_t y, uint8_t c)
{
    uint8_t *p = dot_at(x, y);

    if (p) {
        p[0] = c;
        p[4] = c;
    }
}

/* Two rows, by the slice of the pass. */
void *radar_make(void)
{
    uint8_t n = slice << 1, k;
    robot_t *r = g.robots;

    if (n >= ROWS)
        return 0;
    for (k = n; k != n + 2; ++k) {
        row_from = (const uint8_t *)cell_at((uint16_t)g.radar << 3, k);
        row_to = RADAR_TILES + ((uint16_t)(k >> 2) << 10) + ((k & 3) << 3);
        row_make();
    }
    for (k = 0; k != ROBOTS; ++k, ++r) {
        if (!r->at)
            continue;
        if ((r->y & 0xFE) == n) {
            dot(r->x, r->y, k < SIDE_ROBOTS ? C_HUMAN : C_ENEMY);
            dot(r->x + 1, r->y, k < SIDE_ROBOTS ? C_HUMAN : C_ENEMY);
        }
        if (((r->y - 1) & 0xFE) == n) {
            dot(r->x, r->y - 1, k < SIDE_ROBOTS ? C_HUMAN : C_ENEMY);
            dot(r->x + 1, r->y - 1, k < SIDE_ROBOTS ? C_HUMAN : C_ENEMY);
        }
    }
    /* the ship blinks */
    if (g.minute % 10) {
        for (k = g.ship_y - 1; k != (uint8_t)(g.ship_y + 1); ++k)
            if ((k & 0xFE) == n) {
                dot(g.ship_x, k, C_SHIP);
                dot(g.ship_x + 1, k, C_SHIP);
            }
    }
    return 0;
}
