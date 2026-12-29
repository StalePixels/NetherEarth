/* What moves: the ship, its shadow, robots and shots, on hardware sprites.
 *
 * A picture is put together once and kept, column by column (PAGE_LOOKS), and packed for
 * the pattern RAM too (PAGE_PACKED). The pieces of the ground that are nearer than the
 * mover are cut out of a copy of it. Only the patterns that a cut touches are packed
 * again; the others come from the packed picture. That happens when the mover goes on by
 * a pixel and something is in front of it. Without that, only the attributes change.
 *
 * What can be in front is a list, made when the mover comes to another cell.
 *
 * Patterns are column by column too: the rotate and mirror bits turn them. */
#include <string.h>
#include "inside.h"

extern const uint8_t art_fire[];

uint16_t cam_x, cam_y;

/* Patterns of 128 bytes. A mover is two patterns wide. The robots share the first 96:
 * each takes 2 for every 16 rows of its picture. */
#define ROBOT_SLOTS  16
#define POOL         48             /* pairs of patterns */
#define PAT_SHIP     96             /* 4 */
#define PAT_SHADOW   100
#define PAT_SHOT     104            /* 4 for each of 4 */
#define PAT_FIRE     120            /* 8 */
#define SHOTS_SEEN   4

#define PAL_HUMAN    0x80
#define PAL_ENEMY    0x90
#define PAL_SHIP     0xA0
#define PAL_SHOT     0xB0
#define PAL_FIRE     0xC0

#define TURNED       0x0A           /* rotate and mirror */

/* What a mover needs to know what is on the screen for it. */
typedef struct {
    uint16_t x, y;                  /* where it was cut. y 0: its patterns are not there */
    uint16_t cell;                  /* where its list was made. 0: the list is old */
    uint8_t up;                     /* and how high it was */
    uint8_t cut;                    /* the patterns with something cut out, as bits */
    uint8_t what;                   /* a slot: its robot. A shot: its kind and direction */
    uint8_t pattern;                /* the first one */
    uint8_t skip;                   /* rows of 16 without a pixel, at the top */
} cut_t;
static cut_t slots[ROBOT_SLOTS], shot_cuts[SHOTS_SEEN], ship_cut, shadow_cut;

/* The windows on the pages of pictures in work. */
#define BASE  ((uint8_t *)0x4000)   /* MMU2: PAGE_LOOKS and on */
#define WORK  ((uint8_t *)0x6000)   /* MMU3: PAGE_WORK. The copy, what goes out, the lists */
#define OUT_AT   0x800
#define OUT_END  0x1800
#define PAGE_SMALL  79              /* 1K each: the ship, its shadow, 6 shots */
#define PAGE_PACKED 82              /* 1K for each slot */
#define PAGE_SMALL_PACKED 84        /* 512 bytes each */

/* A run of patterns to send. */
typedef struct { uint8_t pattern, page; uint16_t at; } out_t;
#define OUTS 64
static out_t outs[OUTS];
static uint8_t out_count;
static uint16_t out_at;
static uint8_t cuts;                /* robots that were cut again in this frame */
/* The lines that must be left for a robot's cut, and for a new picture. The first one of
 * a frame goes in any case. */
#define LINES_CUT  75
#define LINES_LOOK 170

static uint8_t attributes[128 * 5];
static uint8_t *put;                /* the next sprite */
static uint8_t *shown_end = attributes;         /* the end of those that show */
static uint8_t *send_end = attributes + sizeof(attributes);
static uint8_t scroll_x, scroll_x9, scroll_y;

/* --- pixels ------------------------------------------------------------------------------------- *
 *
 * Both work on box_cols columns of box_rows pixels. The source is at box_src in MMU0,
 * box_step apart. The target is at box_to, box_high apart. */
static uint16_t box_src, box_to;
static uint8_t box_cols, box_rows, box_step, box_high;

/* Puts a picture on it. */
static void box_put(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld hl,(_box_src)
    ld de,(_box_to)
    ld a,(_box_cols)
    ld b,a
box_put_column:
    push bc
    push hl
    push de
    ld a,(_box_rows)
    ld c,a
    ld b,0
    ld a,0xE3
    ldirx
    pop de
    pop hl
    ld a,(_box_step)
    add hl,a
    ld a,(_box_high)
    add de,a
    pop bc
    djnz box_put_column
    ret
__endasm;
}
/* The same in C:
static void box_put(void)
{
    uint8_t c, r, v;

    for (c = 0; c != box_cols; ++c)
        for (r = 0; r != box_rows; ++r) {
            v = WINDOW[box_src + c * box_step + r];
            if (v != PIC_TRANSPARENT)
                *(uint8_t *)(box_to + c * box_high + r) = v;
        }
}
 */

/* Cuts a picture out of it. */
static void box_cut(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld hl,(_box_src)
    ld de,(_box_to)
    ld a,(_box_cols)
    ld b,a
box_cut_column:
    push bc
    push hl
    push de
    ld a,(_box_rows)
    ld b,a
    ld c,0xE3
box_cut_pixel:
    ld a,(hl)
    inc hl
    cp c
    jr z,box_cut_not
    ld a,c
    ld (de),a
box_cut_not:
    inc de
    djnz box_cut_pixel
    pop de
    pop hl
    ld a,(_box_step)
    add hl,a
    ld a,(_box_high)
    add de,a
    pop bc
    djnz box_cut_column
    ret
__endasm;
}
/* The same in C:
static void box_cut(void)
{
    uint8_t c, r;

    for (c = 0; c != box_cols; ++c)
        for (r = 0; r != box_rows; ++r)
            if (WINDOW[box_src + c * box_step + r] != PIC_TRANSPARENT)
                *(uint8_t *)(box_to + c * box_high + r) = PIC_TRANSPARENT;
}
 */

/* A pattern of 16 x 16 pixels from box_to, to box_src: two pixels in a byte. */
static void box_pack(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld hl,(_box_to)
    ld de,(_box_src)
    ld b,16
box_pack_column:
    push bc
    ld b,4
box_pack_4:
    ld a,(hl)
    inc hl
    swapnib
    xor (hl)
    and 0xF0
    xor (hl)
    inc hl
    ld (de),a
    inc de
    ld a,(hl)
    inc hl
    swapnib
    xor (hl)
    and 0xF0
    xor (hl)
    inc hl
    ld (de),a
    inc de
    djnz box_pack_4
    ld a,(_box_high)
    sub 16
    add hl,a
    pop bc
    djnz box_pack_column
    ld (_box_src),de
    ret
__endasm;
}
/* The same in C:
static void box_pack(void)
{
    uint8_t *from = (uint8_t *)box_to, *to = (uint8_t *)box_src;
    uint8_t c, r;

    for (c = 16; c; --c, from += box_high - 16)
        for (r = 8; r; --r, from += 2)
            *to++ = from[0] << 4 | (from[1] & 15);
    box_src = (uint16_t)to;
}
 */

/* DMA programs: len bytes from src to a port, to memory, or one byte all over it. */
static uint8_t dma[16] = {
    0x83, 0x7D, 0, 0, 0, 0,         /* off; from A to B, address and length */
    0x54, 0x02,                     /* A is memory and goes up, 2 cycles. 0x64: it stays */
    0x68, 0x02,                     /* B is a port that stays. 0x50: memory that goes up */
    0xAD, 0, 0,                     /* all at once, the address of B */
    0x82, 0xCF, 0x87
};

static void dma_go(void) __naked __preserves_regs(d,e,iyl,iyh)
{
__asm
    ld hl,_dma
    ld bc,0x106B
    otir
    nop
    nop
    nop
    nop
    ret
__endasm;
}

static void port_out(const void *src, uint16_t len, uint8_t port)
{
    *(uint16_t *)(dma + 2) = (uint16_t)src;
    *(uint16_t *)(dma + 4) = len;
    dma[6] = 0x54;
    dma[8] = 0x68;
    *(uint16_t *)(dma + 11) = port;
    dma_go();
}

static void block_copy(void *to, const void *from, uint16_t len)
{
    *(uint16_t *)(dma + 2) = (uint16_t)from;
    *(uint16_t *)(dma + 4) = len;
    dma[6] = 0x54;
    dma[8] = 0x50;
    *(uint16_t *)(dma + 11) = (uint16_t)to;
    dma_go();
}

static void block_clear(void *to, uint16_t len)
{
    static const uint8_t nothing = PIC_TRANSPARENT;

    *(uint16_t *)(dma + 2) = (uint16_t)&nothing;
    *(uint16_t *)(dma + 4) = len;
    dma[6] = 0x64;
    dma[8] = 0x50;
    *(uint16_t *)(dma + 11) = (uint16_t)to;
    dma_go();
}

/* Puts look l on a picture at `to`, `high` rows, with its bottom row at row `y`. */
static void box_look(const look_t *l, uint8_t *to, uint8_t high, int8_t y)
{
    int8_t top = y + 1 - l->h;

    box_src = l->at;
    box_rows = y + 1;
    if (top < 0)
        box_src -= top;
    else {
        to += top;
        box_rows = l->h;
    }
    box_to = (uint16_t)to;
    box_cols = l->w;
    box_step = l->h;
    box_high = high;
    window(l->page);
    box_put();
}

/* --- what is in front ---------------------------------------------------------------------------- */

typedef struct {
    int16_t cell;                   /* from the mover's cell */
    int8_t x, y;                    /* and in pixels */
} front_t;
#define FRONTS 120
static front_t fronts[FRONTS];
static uint8_t front_count, near_count;      /* the near ones come first */

static void fronts_make(void)
{
    int8_t dx, dy, x, y;
    uint8_t near, round;
    front_t *f = fronts;

    for (round = 1; round != 0xFF; --round) {
        for (dy = -4; dy != 9; ++dy)
        for (dx = -7; dx != 8; ++dx) {
            x = (dx << 1) + dy;             /* in 4 pixels */
            y = (dy << 1) - dx;
            if (x <= -9 || x >= 9 || y <= -16 || y >= 16)
                continue;
            /* apart on one side: that side decides. Apart on both: what is first drawn */
            near = dy >= 2 ? dx < 2 || dx < dy : dx <= -2 && (dy > -2 || dx < dy);
            if (near != round)
                continue;
            f->cell = (int16_t)dy * ROW + dx;
            f->x = x << 2;
            f->y = y << 2;
            ++f;
        }
        front_count = f - fronts;
        if (round)
            near_count = front_count;
    }
}

/* The mover: its cell, its place on the screen, its picture. */
static uint16_t me_cell;
static int8_t me_dx, me_dy;         /* from its cell's place to where it is now */
static uint8_t me_high;             /* the rows of its picture: 32 or 64 */
static uint8_t me_up;               /* its height over the ground */
static uint8_t me_all;              /* 1: every piece is in front (the shadow) */
static uint8_t *me_base;            /* its picture, in MMU2 */
static uint8_t me_page;             /* and packed: the page, and where */
static uint16_t me_packed;
static uint8_t touched;             /* the patterns that a cut touches */

/* A list: how many, then a look and its place from the mover's cell, in pixels. */
typedef struct { uint8_t look; int8_t x, y; } item_t;
#define LIST_SIZE 88
#define LIST_MOST 29
#define LISTS (WORK + 0x1800)
#define LIST_SHIP   ROBOT_SLOTS
#define LIST_SHADOW (ROBOT_SLOTS + 1)
#define LIST_SHOT   (ROBOT_SLOTS + 2)
static uint8_t *me_list;

static item_t *list_put;
static uint8_t list_count;

static void list_add(uint8_t look, int8_t x, int8_t y)
{
    int8_t from = y + me_up;        /* its last row, from the mover's */

    if (from + 8 <= -(int8_t)me_high || from - (int8_t)looks[look].h >= 8 || list_count == LIST_MOST)
        return;
    list_put->look = look;
    list_put->x = x;
    list_put->y = y;
    ++list_put;
    ++list_count;
}

static void list_make(void)
{
    front_t *f = fronts;
    uint16_t cell;
    uint8_t n, c;
    thing_t *t;

    list_count = 0;
    list_put = (item_t *)(me_list + 1);
    /* the near ones are in front of a mover that stands on 2 x 2 cells */
    for (n = me_all ? front_count : near_count; n; --n, ++f) {
        cell = me_cell + f->cell;
        if (cell < WORLD_AT || cell >= WORLD_END)
            continue;
        c = CELL(cell);
        if (!(c & CELL_PIECE))
            continue;
        if (!(c & CELL_PART))
            list_add(c & CELL_PIECE, f->x, f->y);
        if (c & CELL_THING && ON_ROOF(c)) {
            t = thing_at(cell);
            if (t)
                list_add(thing_look[t->kind], f->x, f->y - thing_up[t->kind]);
        }
    }
    *me_list = list_count;
}

/* Cuts look l out of the copy. dx and dy: from the mover's place to that of the look. */
static void cut_out(const look_t *l, int8_t dx, int8_t dy)
{
    int8_t top;
    uint8_t n, k, *to = WORK;

    n = l->w;
    if (dx >= 32 || dx <= -(int8_t)n)
        return;
    /* rows of the copy: its last one is the mover's place */
    dy += me_high - 1;
    top = dy + 1 - l->h;
    if (dy < 0 || top >= (int8_t)me_high)
        return;
    if (!touched)
        block_copy(WORK, me_base, me_high == 64 ? 2048 : 1024);
    box_src = l->at;
    if (dx < 0) {
        n += dx;
        for (; dx; ++dx)
            box_src += l->h;
    } else {
        to += me_high == 64 ? (uint16_t)(uint8_t)dx << 6 : (uint16_t)(uint8_t)dx << 5;
        if (n > 32 - (uint8_t)dx)
            n = 32 - (uint8_t)dx;
    }
    box_cols = n;
    /* the columns of patterns, as bits: 1 left, 2 right */
    k = (uint8_t)dx < 16 ? 1 : 0;
    if ((uint8_t)dx + n > 16)
        k |= 2;
    n = l->h;
    if (top < 0) {
        box_src -= top;
        n += top;
        top = 0;
    } else
        to += top;
    if (dy >= (int8_t)me_high) {
        n -= dy - me_high + 1;
        dy = me_high - 1;
    }
    box_rows = n;
    for (n = (uint8_t)top >> 4; n <= (uint8_t)dy >> 4; ++n)
        touched |= k << (n << 1);
    box_to = (uint16_t)to;
    box_step = l->h;
    box_high = me_high;
    window(l->page);
    box_cut();
}

/* Pattern n of a picture: where it starts. */
static uint16_t pattern_at(uint8_t n)
{
    return (n & 1 ? (uint16_t)me_high << 4 : 0) + ((n >> 1) << 4);
}

/* Packs the picture itself, for the patterns that nothing cuts. */
static void base_pack(uint8_t skip)
{
    uint8_t n = skip << 1, last = me_high >> 3;

    ZXN_NEXTREGA(REG_MMU3, me_page);
    box_high = me_high;
    box_src = (uint16_t)WORK + me_packed + ((uint16_t)n << 7);
    for (; n != last; ++n) {
        box_to = (uint16_t)me_base + pattern_at(n);
        box_pack();
    }
    ZXN_NEXTREG(REG_MMU3, PAGE_WORK);
}

static void out_add(uint8_t pattern, uint8_t page, uint16_t at)
{
    out_t *o = outs + out_count++;

    o->pattern = pattern;
    o->page = page;
    o->at = at;
}

/* Sees what is in front of the mover, and sends its patterns when they change. `fresh`:
 * its picture is new. */
static void mover_cut(cut_t *c, uint16_t x, uint16_t y, uint8_t list, uint8_t fresh)
{
    item_t *i;
    uint8_t n, bit, all;

    if (c->x == x && c->y == y && !fresh)
        return;
    if (out_count > OUTS - 8 || out_at > OUT_END - 1024)
        return;                     /* no room in this frame: the next one does it */
    me_list = LISTS + list * LIST_SIZE;
    if (c->cell != me_cell || c->up != me_up) {
        list_make();
        c->cell = me_cell;
        c->up = me_up;
    }
    c->x = x;
    c->y = y;
    touched = 0;
    i = (item_t *)(me_list + 1);
    for (n = *me_list; n; --n, ++i)
        cut_out(looks + i->look, i->x - me_dx, i->y - me_dy + me_up);
    all = touched | c->cut | (fresh ? 0xFF : 0);
    n = c->skip << 1;
    for (bit = 1 << n; n != me_high >> 3; ++n, bit <<= 1) {
        if (!(all & bit))
            continue;
        if (touched & bit) {
            box_high = me_high;
            box_to = (uint16_t)WORK + pattern_at(n);
            box_src = (uint16_t)WORK + out_at;
            box_pack();
            out_add(c->pattern + n, PAGE_WORK, out_at);
            out_at += 128;
        } else
            out_add(c->pattern + n, me_page, me_packed + ((uint16_t)n << 7));
    }
    c->cut = touched;
}

/* --- sprites ------------------------------------------------------------------------------------------ */

/* rows_put writes rows_count rows of two sprites to `put`, from rows_y down. A column with
 * a place of 0 is left out. */
static uint8_t rows_count, rows_y, rows_pattern;
static uint8_t rows_y9;             /* 0x80, and the ninth bit of y */
static uint8_t rows_left, rows_right;           /* 1: the column shows */
static uint8_t rows_x, rows_look, rows_look2;   /* x of the left one; colours, turn and bit 8 of x */

static void rows_put(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld a,(_rows_count)
    ld b,a
    ld a,(_rows_y)
    ld e,a
    ld a,(_rows_pattern)
    srl a
    or 0xC0
    ld d,a                    ; shown, five bytes, the pattern
    ld a,(_rows_y9)
    ld c,a
    ld hl,(_put)
rows_next:
    ld a,(_rows_left)
    or a
    jr z,rows_second
    ld a,(_rows_x)
    ld (hl),a
    inc hl
    ld (hl),e
    inc hl
    ld a,(_rows_look)
    ld (hl),a
    inc hl
    ld (hl),d
    inc hl
    ld (hl),c
    inc hl
rows_second:
    ld a,(_rows_right)
    or a
    jr z,rows_done
    ld a,(_rows_x)
    add a,16
    ld (hl),a
    inc hl
    ld (hl),e
    inc hl
    ld a,(_rows_look2)
    ld (hl),a
    inc hl
    ld (hl),d
    inc hl
    ld a,c
    or 0x40
    ld (hl),a
    inc hl
rows_done:
    inc d
    ld a,e
    add a,16
    ld e,a
    jr nc,rows_same
    res 0,c                   ; from above the screen into it
rows_same:
    djnz rows_next
    ld (_put),hl
    ret
__endasm;
}
/* The same in C:
static void rows_put(void)
{
    uint8_t *p = put;

    for (; rows_count; --rows_count, rows_pattern += 2) {
        if (rows_left) {
            *p++ = rows_x;
            *p++ = rows_y;
            *p++ = rows_look;
            *p++ = 0xC0 | rows_pattern >> 1;
            *p++ = rows_y9;
        }
        if (rows_right) {
            *p++ = rows_x + 16;
            *p++ = rows_y;
            *p++ = rows_look2;
            *p++ = 0xC0 | rows_pattern >> 1;
            *p++ = rows_y9 | 0x40;
        }
        rows_y += 16;
        if (rows_y < 16)
            rows_y9 &= 0xFE;
    }
    put = p;
}
 */

/* Two columns of patterns, with the left column at x and the last row at y. */
static void sprites_put(uint16_t x, uint16_t y, uint8_t high, uint8_t skip, uint8_t pattern, uint8_t colours)
{
    uint8_t n;

    x += view_left - cam_x;
    /* a tile is left out when none of its pixels is in the window */
    rows_left = (uint16_t)(x + 15 - view_left) < VIEW_W + 15;
    rows_right = (uint16_t)(x + 31 - view_left) < VIEW_W + 15;
    if (!rows_left && !rows_right)
        return;
    rows_x = (uint8_t)x;
    colours |= TURNED;
    rows_look = colours | ((uint8_t)(x >> 8) & 1);
    x += 16;
    rows_look2 = colours | ((uint8_t)(x >> 8) & 1);
    n = (high >> 4) - skip;
    y += VIEW_AT + 1 - cam_y;
    /* from here y is the end of the last row; rows below and above the window go */
    while (n && (int16_t)(y - 16 - VIEW_AT) >= VIEW_H) {
        y -= 16;
        --n;
    }
    pattern += skip << 1;
    y -= (uint16_t)n << 4;
    while (n && (int16_t)(y + 15 - VIEW_AT) < 0) {
        y += 16;
        pattern += 2;
        --n;
    }
    if (!n)
        return;
    rows_count = n;
    rows_y = (uint8_t)y;
    rows_y9 = 0x80 | ((uint8_t)(y >> 8) & 1);
    rows_pattern = pattern;
    rows_put();
}

/* --- robots ---------------------------------------------------------------------------------------------- */

/* Which robot has each pair of patterns of the pool. 0: none, else its slot + 1. */
static uint8_t pool[POOL];

static void pool_free(uint8_t slot)
{
    uint8_t n;

    ++slot;
    for (n = 0; n != POOL; ++n)
        if (pool[n] == slot)
            pool[n] = 0;
}

/* Finds `count` pairs in a row. Returns the first, or NO_SLOT. */
static uint8_t pool_get(uint8_t slot, uint8_t count)
{
    uint8_t n, run = 0;

    for (n = 0; n != POOL; ++n) {
        run = pool[n] ? 0 : run + 1;
        if (run == count) {
            for (run = count; run; --run)
                pool[n--] = slot + 1;
            return n + 1;
        }
    }
    return NO_SLOT;
}

/* How many rows a robot's picture has, in the direction with the most. */
static uint8_t robot_rows(const robot_t *r)
{
    const uint8_t *look = part_look;
    uint8_t n, k, h, most = 0, up = 0, parts = r->parts;

    for (n = 0; parts; ++n, parts >>= 1, look += 4)
        if (parts & 1) {
            for (k = 0; k != 4; ++k) {
                h = up + looks[look[k]].h;
                if (h > most)
                    most = h;
            }
            up += part_high[n];
        }
    return most;
}

static uint8_t in_view[ROBOTS];
static uint8_t pool_full;           /* 1: no use to ask again in this frame */

static void slot_drop(uint8_t s)
{
    if (slots[s].what != NO_SLOT) {
        walks[slots[s].what].slot = NO_SLOT;
        slots[s].what = NO_SLOT;
        pool_free(s);
    }
}

/* A slot and patterns for robot n. NO_SLOT when all are taken by robots in view. */
static uint8_t slot_get(uint8_t n, const robot_t *r)
{
    uint8_t s, first, rows;

    if (pool_full)
        return NO_SLOT;
    rows = robot_rows(r) > 48 ? 4 : 3;
    for (s = 0; s != ROBOT_SLOTS; ++s)
        if (slots[s].what != NO_SLOT && !in_view[slots[s].what])
            slot_drop(s);
    for (s = 0; slots[s].what != NO_SLOT; )
        if (++s == ROBOT_SLOTS) {
            pool_full = 1;
            return NO_SLOT;
        }
    first = pool_get(s, rows);
    if (first == NO_SLOT) {
        pool_full = 1;
        return NO_SLOT;
    }
    slots[s].what = n;
    slots[s].cut = 0;
    slots[s].cell = 0;
    slots[s].y = 0;
    slots[s].skip = 4 - rows;
    slots[s].pattern = (first << 1) - (slots[s].skip << 1);
    walks[n].slot = s;
    walks[n].look = 1;
    return s;
}

static void robot_look(robot_t *r)
{
    uint8_t n, parts = r->parts;
    int8_t y = 63;

    block_clear(me_base, 2048);
    for (n = 0; n != 8 && y > 0; ++n, parts >>= 1)
        if (parts & 1) {
            box_look(looks + part_look[(n << 2) + faces[r->face & 15]], me_base, 64, y);
            y -= part_high[n];
        }
}

typedef struct {
    int16_t depth;                  /* small is near */
    uint16_t x, y;
    uint8_t high, skip, pattern, colours;
    uint16_t cx;                    /* its cell */
    uint8_t cy;
} mover_t;
#define MOVERS (ROBOT_SLOTS + SHOTS_SEEN)
static mover_t movers[MOVERS];
static uint8_t order[MOVERS], mover_count;

static mover_t *mover_add(uint16_t x, uint8_t y)
{
    int16_t depth = (int16_t)((x - y) << 4) + 15 - y;
    uint8_t n = mover_count++, k;

    for (k = n; k && movers[order[k - 1]].depth > depth; --k)
        order[k] = order[k - 1];
    order[k] = n;
    movers[n].depth = depth;
    movers[n].cx = x;
    movers[n].cy = y;
    return movers + n;
}

/* Where a mover is that has `rest` of 8 steps to go. */
static void walk_place(int8_t dx, int8_t dy, uint8_t rest)
{
    uint8_t half = rest >> 1;

    me_dx = me_dy = 0;
    for (; dx > 0; --dx) {
        me_dx -= rest;
        me_dy += half;
    }
    for (; dx < 0; ++dx) {
        me_dx += rest;
        me_dy -= half;
    }
    for (; dy > 0; --dy) {
        me_dx -= half;
        me_dy -= rest;
    }
    for (; dy < 0; ++dy) {
        me_dx += half;
        me_dy += rest;
    }
}

static void flat_ask(uint16_t cell)
{
    cell -= WORLD_AT;
    ask_ground((cell & (WIDE - 1)) | SPOT_TALL, (uint8_t)(cell >> 8) >> 1);
}

/* A robot that is part of the ground: the ground is drawn again when it changes. */
static void flat_set(uint8_t n, uint16_t cell)
{
    uint16_t old = flat_at[n];

    if (old == cell && !walks[n].look)
        return;
    walks[n].look = 0;
    flat_at[n] = cell;
    /* the drawn place is wide enough for a step */
    if (old)
        flat_ask(old);
    if (cell && (!old || (cell != old + 1 && cell != old - 1 && cell != old + ROW && cell != old - ROW)))
        flat_ask(cell);
}

static uint8_t looks_made;          /* new pictures in this frame */

/* Where each robot is on the screen of the world. It changes only when it goes on. */
typedef struct {
    uint16_t at;                    /* for this cell */
    uint16_t x, y;
    int8_t dx, dy;
    uint8_t up;
    uint8_t rest;                   /* and with so many steps to go */
} place_t;
static place_t places[ROBOTS];

static void place_make(place_t *p, const robot_t *r, const walk_t *w)
{
    uint8_t rest = w->rest, up = r->ground;

    me_dx = me_dy = 0;
    if (rest) {
        walk_place(w->way == GO_RIGHT ? 1 : w->way == GO_LEFT ? -1 : 0, w->way == GO_DOWN ? 1 : w->way == GO_UP ? -1 : 0, rest);
        if (w->from > up)
            up += (uint16_t)(uint8_t)(w->from - up) * rest >> 3;
        else if (w->from < up)
            up -= (uint16_t)(uint8_t)(up - w->from) * rest >> 3;
    }
    p->at = r->at;
    p->rest = rest;
    p->dx = me_dx;
    p->dy = me_dy;
    p->up = up;
    p->x = PX(r->x, r->y) + me_dx;
    p->y = PY(r->x, r->y) + me_dy - up;
}

static void robot_make(uint8_t n, robot_t *r)
{
    walk_t *w = walks + n;
    uint16_t x, y;
    int16_t at;
    uint8_t s, fresh;
    cut_t *c;
    mover_t *m;
    place_t *p;

    if (w->rest) {
        w->sum += 8;
        while (w->sum >= w->time && w->rest) {
            w->sum -= w->time;
            --w->rest;
        }
    }
    p = places + n;
    if (p->at == r->at && p->rest == w->rest && p->at) {
        x = p->x;
        y = p->y;
    } else {
        place_make(p, r, w);
        x = p->x;
        y = p->y;
    }
    at = x - cam_x;
    fresh = at > -32 && at < VIEW_W;
    at = y - cam_y;
    in_view[n] = fresh && at >= 0 && at < VIEW_H + 64;
    if (!in_view[n]) {
        if (flat_at[n])
            flat_set(n, 0);
        return;
    }
    s = w->slot;
    if (s == NO_SLOT) {
        s = slot_get(n, r);
        if (s == NO_SLOT) {
            flat_set(n, r->at);
            return;
        }
        if (flat_at[n])
            flat_set(n, 0);
        w->look = 1;
    }
    c = slots + s;
    fresh = !c->y;
    if (c->x != x || c->y != y || w->look || fresh) {
        me_cell = r->at;
        me_dx = p->dx;
        me_dy = p->dy;
        me_up = p->up;
        me_base = BASE + ((uint16_t)(s & 3) << 11);
        me_page = PAGE_PACKED + (s >> 3);
        me_packed = (uint16_t)(s & 7) << 10;
        me_high = 64;
        me_all = 0;
        ZXN_NEXTREGA(REG_MMU2, PAGE_LOOKS + (s >> 2));
        if (w->look && !looks_made && (!cuts || lines_left() > LINES_LOOK)) {
            looks_made = 1;
            robot_look(r);
            base_pack(c->skip);
            w->look = 0;
            fresh = 1;
        } else if (w->look)
            fresh = 0;
        if (c->y || fresh) {
            at = c->cut || *(LISTS + s * LIST_SIZE) || c->cell != me_cell || fresh;
            if (!at || fresh || !cuts || lines_left() > LINES_CUT) {
                if (at)
                    ++cuts;
                mover_cut(c, x, y, s, fresh);
            }
        }
        if (!c->y)
            return;                 /* it has no patterns yet */
    }
    if (r->strength < 0 && ticks & 2)
        return;                     /* it burns */
    m = mover_add(r->x, r->y);
    m->x = x;
    m->y = y;
    m->high = 64;
    m->skip = c->skip;
    m->pattern = c->pattern;
    m->colours = ENEMY_OF(r) ? PAL_ENEMY : PAL_HUMAN;
}

static uint8_t seen;                /* shots on sprites: the fifth one has to wait */

static void shot_make(uint8_t n, shot_t *s)
{
    fly_t *f = flies + n;
    uint8_t look = 6 - (s->kind << 1) + (s->dir & (GO_DOWN | GO_UP) ? 1 : 0);
    cut_t *c;
    uint16_t x, y;
    mover_t *m;

    if (f->rest) {
        f->sum += 8;
        while (f->sum >= f->time && f->rest) {
            f->sum -= f->time;
            --f->rest;
        }
    }
    if (seen == SHOTS_SEEN)
        return;
    walk_place(f->dx, f->dy, f->rest);
    me_up = s->high;
    x = PX(s->x, s->y) + me_dx;
    y = PY(s->x, s->y) + me_dy - me_up;
    me_cell = s->at;
    me_base = BASE + 0x800 + ((uint16_t)look << 10);
    me_page = PAGE_SMALL_PACKED;
    me_packed = 0x400 + ((uint16_t)look << 9);
    me_high = 32;
    me_all = 0;
    c = shot_cuts + seen;
    if (c->what != look) {
        c->what = look;
        c->y = 0;
    }
    mover_cut(c, x, y, LIST_SHOT + seen, !c->y);
    ++seen;
    if (!c->y)
        return;
    m = mover_add(s->x, s->y);
    m->x = x;
    m->y = y;
    m->high = 32;
    m->skip = 0;
    m->pattern = c->pattern;
    m->colours = PAL_SHOT;
}

/* --- the ship ------------------------------------------------------------------------------------------------ */

static uint16_t ship_px, ship_py, shadow_py;

static void ship_make(void)
{
    uint8_t rest = ship_fly.rest, n;

    walk_place(ship_fly.dx, ship_fly.dy, rest);
    ship_px = PX(g.ship_x, g.ship_y) + me_dx;
    shadow_py = PY(g.ship_x, g.ship_y) + me_dy;
    me_up = g.ship_z;
    /* it is one or two pixels lower or higher at the start; more after a jump */
    n = ship_dz < 0 ? -ship_dz : ship_dz;
    n = (uint16_t)n * rest >> 3;
    me_up = ship_dz > 0 ? me_up - n : me_up + n;
    ship_py = shadow_py - me_up;
    me_cell = cell_at(g.ship_x, g.ship_y);
    me_high = 32;
    me_base = BASE;
    me_page = PAGE_SMALL_PACKED;
    me_packed = 0;
    me_all = 0;
    mover_cut(&ship_cut, ship_px, ship_py, LIST_SHIP, !ship_cut.y);
    me_base = BASE + 0x400;
    me_packed = 0x200;
    me_up = 0;
    me_all = 1;
    mover_cut(&shadow_cut, ship_px, shadow_py, LIST_SHADOW, !shadow_cut.y);
}

/* Is a mover in front of the ship? The ship is over what it touches. */
static uint8_t over_ship(const mover_t *m)
{
    int16_t dx = m->cx - g.ship_x, dy = m->cy - g.ship_y;

    if (dy >= 2)
        return dx < 2 || dx < dy;
    return dx <= -2 && (dy > -2 || dx < dy);
}

static void fires_put(void)
{
    fire_t *f = fires;
    uint8_t n, *p = put;
    uint16_t x, y;

    for (n = FIRES; n; --n, ++f) {
        if (!f->age)
            continue;
        x = PX(f->x, f->y) + view_left - 4 - cam_x;
        y = PY(f->x, f->y) + VIEW_AT - 24 - f->z - cam_y;
        if ((uint16_t)(x + 31 - view_left) < VIEW_W + 31 && (uint16_t)(y + 31 - VIEW_AT) < VIEW_H + 31) {
            *p++ = (uint8_t)x;
            *p++ = (uint8_t)y;
            *p++ = PAL_FIRE | ((uint8_t)(x >> 8) & 1);
            *p++ = 0xC0 | (PAT_FIRE + ((f->age - 1) >> 1)) >> 1;
            *p++ = 0x8A | (((f->age - 1) >> 1) & 1) << 6 | ((uint8_t)(y >> 8) & 1);
        }
        if (++f->age == 17)
            f->age = 0;
    }
    put = p;
}

/* --- a frame ---------------------------------------------------------------------------------------------------- */

void movers_make(void)
{
    static uint8_t first;
    uint8_t *p;
    robot_t *r = g.robots;
    shot_t *s = g.shots;
    uint8_t n, k, shipped = 0, rest;
    int16_t view;
    mover_t *m;

    /* the ship's steps carry the view */
    rest = ship_fly.rest;
    if (rest) {
        ship_fly.sum += 8;
        while (ship_fly.sum >= ship_fly.time && rest) {
            ship_fly.sum -= ship_fly.time;
            --rest;
        }
        ship_fly.rest = rest;
    }
    cam_x = CAM_X(g.view_x);
    cam_y = CAM_Y(g.view_x);
    if (view_dx > 0) {
        cam_x -= rest;
        cam_y += rest >> 1;
    } else if (view_dx < 0) {
        cam_x += rest;
        cam_y -= rest >> 1;
    }
    view = ring_x(cam_x) - view_left;
    if (view < 0)
        view += 320;
    scroll_x = (uint8_t)view;
    scroll_x9 = view >> 8;
    scroll_y = (uint8_t)cam_y - VIEW_AT;

    out_count = 0;
    out_at = OUT_AT;
    looks_made = seen = pool_full = 0;
    cuts = 0;
    mover_count = 0;
    put = attributes;
    ZXN_NEXTREG(REG_MMU3, PAGE_WORK);
    if (!demo) {
        ZXN_NEXTREG(REG_MMU2, PAGE_SMALL);
        ship_make();
        for (n = 0; n != SHOTS; ++n, ++s)
            if (s->at)
                shot_make(n, s);
    }
    view = g.view_x - 5;
    /* another robot is the first in each frame, so that each gets its turn */
    first += 5;
    if (first >= ROBOTS)
        first -= ROBOTS;
    n = first;
    r += n;
    do {
        if (r->at && (uint16_t)(r->x - view) < 48)
            robot_make(n, r);
        else {
            in_view[n] = 0;
            if (flat_at[n])
                flat_set(n, 0);
        }
        ++r;
        if (++n == ROBOTS) {
            n = 0;
            r = g.robots;
        }
    } while (n != first);
    ZXN_NEXTREG(REG_MMU2, 10);
    ZXN_NEXTREG(REG_MMU3, 11);

    fires_put();
    for (k = 0; k != mover_count; ++k) {
        m = movers + order[k];
        if (!demo && !shipped && !over_ship(m)) {
            shipped = 1;
            sprites_put(ship_px, ship_py, 32, 0, PAT_SHIP, PAL_SHIP);
        }
        sprites_put(m->x, m->y, m->high, m->skip, m->pattern, m->colours);
    }
    if (!demo) {
        if (!shipped)
            sprites_put(ship_px, ship_py, 32, 0, PAT_SHIP, PAL_SHIP);
        sprites_put(ship_px, shadow_py, 32, 0, PAT_SHADOW, PAL_SHIP);
    }
    /* those that only the last frame had are hidden, and keep their five bytes */
    for (p = put; p < shown_end; p += 5)
        p[3] = 0x40;
    send_end = p > shown_end ? p : shown_end;
    shown_end = put;
}

/* Right after a frame began, before the beam comes to the window. */
void movers_out(void)
{
    out_t *o = outs;

    ZXN_NEXTREGA(REG_LAYER_2_OFFSET_X, scroll_x);
    ZXN_NEXTREGA(REG_LAYER_2_X9, scroll_x9);
    ZXN_NEXTREGA(REG_LAYER_2_OFFSET_Y, scroll_y);
    ZXN_NEXTREGA(REG_LAYER_2_RAM_BANK, ring_shown >> 1);
    if (out_count) {
        for (; out_count; --out_count, ++o) {
            ZXN_NEXTREGA(REG_MMU3, o->page);
            IO_SPRITE_SLOT = o->pattern >> 1 | (o->pattern & 1) << 7;
            port_out(WORK + o->at, 128, 0x5B);
        }
        ZXN_NEXTREG(REG_MMU3, 11);
    }
    IO_SPRITE_SLOT = 0;
    if (send_end != attributes)
        port_out(attributes, send_end - attributes, 0x57);
}

void movers_off(void)
{
    uint8_t *p = attributes;

    while (p < attributes + sizeof(attributes)) {
        p[3] = 0x40;
        p += 5;
    }
    IO_SPRITE_SLOT = 0;
    port_out(attributes, sizeof(attributes), 0x57);
    out_count = 0;
    shown_end = attributes;
}

/* Pictures that never change, and tables. After looks[] is there. */
void movers_start(void)
{
    static const uint8_t small[8] = { 0, 1, 45, 46, 47, 48, 49, 50 };
    uint8_t n;

    fronts_make();
    window(PAGE_ART);
    IO_SPRITE_SLOT = PAT_FIRE >> 1;
    port_out(WINDOW + ((uint16_t)art_fire & 0x1FFF), 1024, 0x5B);
    ZXN_NEXTREG(REG_MMU2, PAGE_SMALL);
    block_clear(BASE, 8192);
    me_high = 32;
    me_page = PAGE_SMALL_PACKED;
    for (n = 0; n != 8; ++n) {
        me_base = BASE + ((uint16_t)n << 10);
        box_look(looks + small[n], me_base, 32, 31);
        me_packed = (uint16_t)n << 9;
        base_pack(0);
    }
    ship_cut.pattern = PAT_SHIP;
    shadow_cut.pattern = PAT_SHADOW;
    for (n = 0; n != SHOTS_SEEN; ++n)
        shot_cuts[n].pattern = PAT_SHOT + (n << 2);
    ZXN_NEXTREG(REG_MMU2, 10);
}

/* All patterns are old, and no robot has a slot. */
void movers_new(void)
{
    uint8_t n;

    for (n = 0; n != ROBOT_SLOTS; ++n)
        slots[n].what = NO_SLOT;
    memset(pool, 0, sizeof(pool));
    for (n = 0; n != SHOTS_SEEN; ++n)
        shot_cuts[n].y = 0;
    ship_cut.y = shadow_cut.y = 0;
    memset(in_view, 0, sizeof(in_view));
    memset(places, 0, sizeof(places));
    memset(flat_at, 0, sizeof(flat_at));
    out_count = 0;
    movers_again();
}

/* The ground changed: what was cut is old. */
void movers_again(void)
{
    uint8_t n;

    for (n = 0; n != ROBOT_SLOTS; ++n)
        slots[n].x = slots[n].cell = 0;
    for (n = 0; n != SHOTS_SEEN; ++n)
        shot_cuts[n].cell = 0;
    ship_cut.x = ship_cut.cell = shadow_cut.x = shadow_cut.cell = 0;
}
