/* The ground, on Layer 2.
 *
 * Layer 2 is a ring of 320 x 256 pixels: the pixel at X, Y of the world is always at
 * X mod 320, Y mod 256. The scroll registers put the window of the screen on it. When
 * the view goes on, only the new edges are drawn. There are two rings. All that is on
 * the screen already is drawn again in the other one, and then copied. */
#include <string.h>
#include "inside.h"

uint8_t ring = PAGE_RING_1, ring_shown = PAGE_RING_1;
uint16_t rect_x, rect_y;
uint8_t rect_w, rect_h;
uint16_t flat_at[ROBOTS];

#define VOID_COLOUR  1
#define WATER        80
#define RIM          13

/* --- columns of a ring -------------------------------------------------------------------- *
 *
 * run_draw draws run_cols columns of run_rows pixels to run_x, run_y in `ring`. They come
 * from run_src in MMU0, run_stride apart, and 0xE3 is transparent.
 * run_copy copies the same place from pages like those of a ring: run_from, and
 * run_from + (n & run_mask) for page n. */
static uint16_t run_x, run_src;
static uint8_t run_y, run_cols, run_rows, run_stride, run_from, run_mask;
static uint8_t run_page;            /* the page of the ring, 0 to 9 */

static void run_draw(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld hl,(_run_x)
    ld a,l
    and 31
    or 0x60
    ld d,a
    add hl,hl
    add hl,hl
    add hl,hl
    ld a,h
    ld (_run_page),a
    ld hl,_ring
    add a,(hl)
    nextreg 0x53,a
    ld hl,(_run_src)
    ld a,(_run_cols)
    ld b,a
run_draw_column:
    push bc
    push hl
    push de
    ld a,(_run_y)
    ld e,a
    ld a,(_run_rows)
    ld c,a
    ld b,0
    add a,e
    jr nc,run_draw_rest
    jr z,run_draw_rest
    ; the column goes over the bottom of the ring: a is what is left for the top
    push de
    push af
    neg
    add a,c
    ld c,a
    ld a,0xE3
    ldirx
    pop af
    pop de
    ld c,a
    ld e,b
run_draw_rest:
    ld a,0xE3
    ldirx
    pop de
    pop hl
    ld a,(_run_stride)
    add hl,a
    inc d
    bit 7,d
    call nz,run_next_page
    pop bc
    djnz run_draw_column
    nextreg 0x53,11
    ret

run_next_page:
    ld d,0x60
    ld a,(_run_page)
    inc a
    cp 10
    jr nz,run_next_page_in
    xor a
run_next_page_in:
    ld (_run_page),a
    push hl
    ld hl,_ring
    add a,(hl)
    pop hl
    nextreg 0x53,a
    ret
__endasm;
}
/* The same in C:
static void run_draw(void)
{
    uint8_t c, r, v;

    for (c = 0; c != run_cols; ++c)
        for (r = 0; r != run_rows; ++r) {
            v = WINDOW[run_src + c * run_stride + r];
            if (v != PIC_TRANSPARENT)
                ring_pixel((run_x + c) % 320, (uint8_t)(run_y + r)) = v;
        }
}
 */

static void run_copy(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld hl,(_run_x)
    ld a,l
    and 31
    or 0x60
    ld d,a
    add hl,hl
    add hl,hl
    add hl,hl
    ld a,h
    ld (_run_page),a
    call run_copy_pages
    ld a,(_run_cols)
    ld b,a
run_copy_column:
    push bc
    ld a,(_run_y)
    ld e,a
    ld a,(_run_rows)
    ld c,a
    ld b,0
    push de
    add a,e
    jr nc,run_copy_rest
    jr z,run_copy_rest
    push de
    push af
    neg
    add a,c
    ld c,a
    ld l,e
    ld a,d
    and 31
    ld h,a
    ldir
    pop af
    pop de
    ld c,a
    ld e,b
run_copy_rest:
    ld l,e
    ld a,d
    and 31
    ld h,a
    ldir
    pop de
    inc d
    bit 7,d
    jr z,run_copy_next
    call run_next_page
    call run_copy_pages
run_copy_next:
    pop bc
    djnz run_copy_column
    nextreg 0x53,11
    ret

run_copy_pages:
    ld a,(_run_page)
    ld c,a
    ld hl,_ring
    add a,(hl)
    nextreg 0x53,a
    ld a,(_run_mask)
    and c
    ld hl,_run_from
    add a,(hl)
    nextreg 0x50,a
    ret
__endasm;
}
/* The same in C:
static void run_copy(void)
{
    uint8_t c, r;

    for (c = 0; c != run_cols; ++c)
        for (r = 0; r != run_rows; ++r)
            ring_pixel((run_x + c) % 320, (uint8_t)(run_y + r)) = the pixel there of run_from;
}
 */

uint16_t ring_x(uint16_t x)
{
    static const uint8_t fives[70] = {
        0, 1, 2, 3, 4, 0, 1, 2, 3, 4, 0, 1, 2, 3, 4, 0, 1, 2, 3, 4, 0, 1, 2, 3, 4, 0, 1, 2, 3, 4, 0, 1, 2, 3, 4,
        0, 1, 2, 3, 4, 0, 1, 2, 3, 4, 0, 1, 2, 3, 4, 0, 1, 2, 3, 4, 0, 1, 2, 3, 4, 0, 1, 2, 3, 4, 0, 1, 2, 3, 4
    };

    return ((uint16_t)fives[(uint8_t)(x >> 6)] << 6) + ((uint8_t)x & 63);
}

/* --- a part of the world --------------------------------------------------------------------- */

void look_draw(const look_t *l, uint16_t x, uint16_t y)
{
    int16_t at;
    uint8_t skip, n;

    /* across */
    at = x - rect_x;
    n = l->w;
    run_src = l->at;
    if (at < 0) {
        if (at <= -(int16_t)n)
            return;
        skip = (uint8_t)-at;
        n -= skip;
        while (skip) {
            run_src += l->h;
            --skip;
        }
        at = 0;
    } else if (at >= rect_w)
        return;
    if (n > rect_w - (uint8_t)at)
        n = rect_w - (uint8_t)at;
    run_cols = n;
    run_x = ring_x(rect_x + at);
    /* down */
    n = l->h;
    at = y + 1 - n - rect_y;
    if (at < 0) {
        if (at <= -(int16_t)n)
            return;
        run_src -= at;
        n += (uint8_t)at;
        at = 0;
    } else if (at >= rect_h)
        return;
    if (n > rect_h - (uint8_t)at)
        n = rect_h - (uint8_t)at;
    run_rows = n;
    run_y = (uint8_t)rect_y + (uint8_t)at;
    run_stride = l->h;
    window(l->page);
    run_draw();
}

/* A robot without sprites. */
static void flat_draw(uint16_t cell, uint16_t x, uint16_t y)
{
    robot_t *r = robot_at(cell);
    uint8_t n, parts;

    if (!r || flat_at[r - g.robots] != cell)
        return;
    y -= r->ground;
    parts = r->parts;
    for (n = 0; n != 8; ++n, parts >>= 1)
        if (parts & 1) {
            look_draw(looks + part_look[(n << 2) + faces[r->face & 15]] + (ENEMY_OF(r) ? LOOK_ENEMY : 0), x, y);
            y -= part_high[n];
        }
}

/* Pixels of one colour in a column of the rect. */
static uint8_t *column;

static void column_fill(int16_t from, int16_t to, uint8_t colour)
{
    uint8_t n, y;

    if (from < 0)
        from = 0;
    if (to > rect_h)
        to = rect_h;
    if (from >= to)
        return;
    y = (uint8_t)rect_y + (uint8_t)from;
    for (n = (uint8_t)(to - from); n; --n)
        column[y++] = colour;
}

/* The world ends at a row: nothing is above it. Below it are water, then nothing. */
static void edges_draw(void)
{
    uint16_t x = rect_x, at;
    int16_t top, end;
    uint8_t n, k;

    /* the top and the end of the last and of the first column */
    if ((int16_t)(rect_y - (2045 - (x >> 1))) >= 0 && (int16_t)(rect_y + rect_h - (2203 - ((x + rect_w) >> 1))) < 0)
        return;
    at = ring_x(x);
    for (n = rect_w; n; --n, ++x) {
        top = 2044 - (x >> 1) - rect_y;
        end = 2203 - (x >> 1) - rect_y;
        if (top >= 0 || end < rect_h) {
            ZXN_NEXTREGA(REG_MMU3, ring + (uint8_t)(at >> 5));
            column = (uint8_t *)0x6000 + ((uint16_t)((uint8_t)at & 31) << 8);
            column_fill(0, top, VOID_COLOUR);
            column_fill(top, top + 1, RIM);
            if (end < rect_h) {
                for (k = 0; k != 8; ++k)
                    column_fill(end + k, end + k + 1, WATER + 6 - (k > 6 ? 6 : k));
                column_fill(end + 8, rect_h, VOID_COLOUR);
            }
        }
        if (++at == 320)
            at = 0;
    }
    ZXN_NEXTREG(REG_MMU3, 11);
}

#define MOST_HIGH 64                /* a picture and what it stands on */

void ground_rect(void)
{
    int16_t k, last, limit, column_of, skip;
    uint16_t cell, x, y, last_y = rect_y + rect_h + MOST_HIGH;
    uint8_t row, c;
    thing_t *t;

    run_x = ring_x(rect_x);
    run_y = (uint8_t)rect_y;
    run_cols = rect_w;
    run_rows = rect_h;
    run_from = PAGE_SAND;
    run_mask = 1;
    run_copy();
    edges_draw();
    /* from far to near: by x - y, then by y */
    k = (int16_t)(rect_x + rect_w - 1) >> 3;
    limit = (int16_t)(2108 - rect_y) >> 2;
    if (k > limit)
        k = limit;
    if (k > WIDE - 1)
        k = WIDE - 1;
    last = (int16_t)(rect_x - 205) >> 3;
    limit = (int16_t)(2048 - MOST_HIGH - rect_h - rect_y) >> 2;
    if (last < limit)
        last = limit;
    if (last < -15)
        last = -15;
    for (; k >= last; --k) {
        x = k << 3;
        y = 2048 - (k << 2);
        column_of = k;
        cell = WORLD_AT + k;
        /* The first row that counts: not all left of the rect (12 pixels a row), not all
         * over it (4 a row), and inside the world. */
        row = 0;
        skip = rect_x - 31 - x;
        if (skip > 0)
            row = (uint16_t)((uint8_t)skip + 11) * 171 >> 11;
        skip = rect_y - y;
        if (skip > 0 && (uint8_t)(skip + 3) >> 2 > row)
            row = (uint8_t)(skip + 3) >> 2;
        if (k < 0 && (uint8_t)-k > row)
            row = (uint8_t)-k;
        if (row >= ROWS)
            continue;
        x += (uint16_t)row * 12;
        y += (uint16_t)row << 2;
        column_of += row;
        cell += (uint16_t)row * (ROW + 1);
        for (; row != ROWS && (int16_t)(x - rect_x) < rect_w && column_of < WIDE && (int16_t)(y - last_y) < 0;
                ++row, x += 12, y += 4, ++column_of, cell += ROW + 1) {
            c = CELL(cell);
            if (!(c & (CELL_PIECE | CELL_THING)))
                continue;
            if (!(c & CELL_PART) && c & CELL_PIECE)
                look_draw(looks + (c & CELL_PIECE), x, y);
            if (c & CELL_THING) {
                if (ON_ROOF(c)) {
                    t = thing_at(cell);
                    if (t)
                        look_draw(looks + thing_look[t->kind], x, y - thing_up[t->kind]);
                } else
                    flat_draw(cell, x, y);
            }
        }
    }
}

void rect_copy(void)
{
    run_x = ring_x(rect_x);
    run_y = (uint8_t)rect_y;
    run_cols = rect_w;
    run_rows = rect_h;
    run_from = ring_shown ^ PAGE_RING_1 ^ PAGE_RING_2;
    run_mask = 15;
    ring = ring_shown;
    run_copy();
}

/* --- the region around the window ---------------------------------------------------------------- *
 *
 * One step more than the window is there on each side, so the view can go on while the
 * next edge is not drawn yet. */
#define REGION_W 240
#define REGION_H 216

static uint16_t region_view;        /* the view that the region is for */
#define REGION_X (CAM_X(region_view) - 8)
#define REGION_Y (CAM_Y(region_view) - 4)

typedef struct { uint16_t x, y; uint8_t w, h; } edge_t;
#define EDGES 32
static edge_t edges[EDGES];
static uint8_t edge_in, edge_out;

void ground_all(void)
{
    region_view = g.view_x;
    edge_in = edge_out = 0;
    spots = all_changed = 0;
    ring = ring_shown ^ PAGE_RING_1 ^ PAGE_RING_2;
    rect_x = REGION_X;
    rect_y = REGION_Y;
    rect_w = REGION_W;
    rect_h = REGION_H;
    ground_rect();
    ring_shown = ring;
}

static void edge_add(uint16_t x, uint16_t y, uint8_t w, uint8_t h)
{
    edge_t *e = edges + edge_in;

    e->x = x;
    e->y = y;
    e->w = w;
    e->h = h;
    edge_in = (edge_in + 1) & (EDGES - 1);
}

void ground_moved(void)
{
    uint8_t n;
    uint16_t x, y;

    while (region_view != g.view_x) {
        if (((edge_in - edge_out) & (EDGES - 1)) > EDGES - 9) {
            all_changed = 1;
            return;
        }
        if (region_view < g.view_x) {
            ++region_view;
            x = REGION_X + REGION_W - 8;
            y = REGION_Y;
        } else {
            --region_view;
            x = REGION_X;
            y = REGION_Y + REGION_H - 4;
        }
        for (n = 0; n != 3; ++n)
            edge_add(x, REGION_Y + 72 * n, 8, 72);
        for (n = 0; n != 4; ++n)
            edge_add(REGION_X + 60 * n, y, 60, 4);
    }
}

static void edge_draw(void)
{
    edge_t *e = edges + edge_out;

    edge_out = (edge_out + 1) & (EDGES - 1);
    rect_x = e->x;
    rect_y = e->y;
    rect_w = e->w;
    rect_h = e->h;
    ring = ring_shown;
    ground_rect();
}

/* Draws the ground again where something changed, 32 pixels wide. The height is that of a
 * thing on a roof, or of a robot on a mountain. */
#define LINES_SPOT 200
#define SPOT_H 56
#define SPOT_H_TALL 80

static void spot_draw(void)
{
    uint16_t x, y;
    int16_t from, to;
    uint8_t high = SPOT_H, more = 0;

    --spots;
    x = spot_x[spots];
    if (x & SPOT_TALL) {
        x &= ~SPOT_TALL;
        high = SPOT_H_TALL;
        more = 8;
    }
    y = PY(x, spot_y[spots]);
    x = PX(x, spot_y[spots]);
    /* a robot can have gone a step from there, to any side */
    from = x - REGION_X;
    to = from + 32 + more;
    from -= more;
    if (from < 0)
        from = 0;
    if (to > REGION_W)
        to = REGION_W;
    if (from >= to)
        return;
    rect_x = REGION_X + from;
    rect_w = (uint8_t)(to - from);
    to = y + 1 - REGION_Y;
    from = to - high - more;
    to += more;
    if (from < 0)
        from = 0;
    if (to > REGION_H)
        to = REGION_H;
    if (from >= to)
        return;
    rect_y = REGION_Y + from;
    rect_h = (uint8_t)(to - from);
    ring = ring_shown ^ PAGE_RING_1 ^ PAGE_RING_2;
    ground_rect();
    rect_copy();
}

void ground_step(void)
{
    uint8_t n;

    if (all_changed) {
        ground_all();
        return;
    }
    n = (edge_in - edge_out) & (EDGES - 1);
    if (n)
        edge_draw();
    if (n > 8)
        edge_draw();
    /* a changed place can wait for a frame with time */
    if (n < 2 && spots && (spots > 8 || lines_left() > LINES_SPOT))
        spot_draw();
}
