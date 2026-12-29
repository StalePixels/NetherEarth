/* Letters on the tilemap, from the font and the texts in the player's file. */
#include <string.h>
#include "ui.h"

extern const uint8_t art_tiles[], art_tilepal[];

int8_t at_row, at_col;
uint8_t building, colours, big_clear;

static uint8_t row, col, first_col, high, wide;

void tile_put(uint8_t r, uint8_t c, uint16_t tile, uint8_t p)
{
    uint8_t *to = TILE_MAP + ((uint16_t)r * 80) + (c << 1);

    to[0] = (uint8_t)tile;
    to[1] = p << 4 | (uint8_t)(tile >> 8);
}

void area(uint8_t r, uint8_t c, uint8_t h, uint8_t w, uint16_t tile, uint8_t p)
{
    uint8_t k;

    for (; h; --h, ++r)
        for (k = 0; k != w; ++k)
            tile_put(r, c + k, tile, p);
}

void recolour(uint8_t r, uint8_t c, uint8_t w, uint8_t p)
{
    uint8_t *to = TILE_MAP + ((uint16_t)r * 80) + (c << 1) + 1;

    for (; w; --w, to += 2)
        *to = (*to & 0x0F) | p << 4;
}

void frame_put(uint8_t r, uint8_t c, uint8_t h, uint8_t w)
{
    area(r - 1, c, 1, w, T_ALONG, P_FRAME);
    area(r + h, c, 1, w, T_ALONG, P_FRAME);
    area(r, c - 1, h, 1, T_DOWN, P_FRAME);
    area(r, c + w, h, 1, T_DOWN, P_FRAME);
    tile_put(r - 1, c - 1, T_CORNERS, P_FRAME);
    tile_put(r - 1, c + w, T_CORNERS + 1, P_FRAME);
    tile_put(r + h, c - 1, T_CORNERS + 2, P_FRAME);
    tile_put(r + h, c + w, T_CORNERS + 3, P_FRAME);
}

/* --- making letters ------------------------------------------------------------------------ */

/* A tile of a letter that is sw times as wide and sh times as high. Colour 1 to 8 goes
 * from the top of a letter to its end, 9 is its shadow. */
static uint8_t shape[9];            /* the rows of the letter; one empty row before them */

static void shape_get(uint8_t c)
{
    uint8_t n;

    shape[0] = 0;
    for (n = 0; n != 8; ++n)
        shape[n + 1] = orig(0x6680 + ((uint16_t)c << 3) + n);
}

static uint8_t pixel(int8_t x, int8_t y)
{
    return x < 0 || y < 0 ? 0 : shape[y + 1] & (uint8_t)(0x80 >> x);
}

static void tile_make(uint16_t tile, uint8_t tx, uint8_t ty, uint8_t sw, uint8_t sh)
{
    uint8_t *to = TILES + (tile << 5);
    uint8_t x, y, c, v = 0;
    uint8_t px, py, back = big_clear && tile >= T_BIG ? 15 : 0;

    for (y = 0; y != 8; ++y) {
        py = (uint8_t)((ty << 3) + y) / sh;
        c = 1 + ((uint8_t)((ty << 3) + y) / sh);
        for (x = 0; x != 8; ++x) {
            px = (uint8_t)((tx << 3) + x) / sw;
            v <<= 4;
            if (pixel(px, py))
                v |= c;
            else {
                /* one pixel to the right and below */
                px = (tx << 3) + x;
                py = (ty << 3) + y;
                v |= px && py && pixel((px - 1) / sw, (py - 1) / sh) ? 9 : back;
                py = (uint8_t)((ty << 3) + y) / sh;
            }
            if (x & 1)
                *to++ = v;
        }
    }
}

void *ui_start(void)
{
    const uint8_t *p;
    uint16_t n;
    uint8_t c;

    window(PAGE_ART);
    ZXN_NEXTREG(REG_PALETTE_CONTROL, 0x30);
    ZXN_NEXTREG(REG_PALETTE_INDEX, 0);
    p = WINDOW + ((uint16_t)art_tilepal & 0x1FFF);
    for (n = 512; n; --n)
        ZXN_NEXTREGA(REG_PALETTE_VALUE_16, *p++);
    memcpy(TILES, WINDOW + ((uint16_t)art_tiles & 0x1FFF), 9 * 32);
    memset(TILES + T_CLEAR * 32, 0xFF, 32);
    memset(TILES + 0x3000, 0, 128 * 32);
    for (c = 0; c != 64; ++c) {
        shape_get(c + 32);
        tile_make(T_LETTERS + c, 0, 0, 1, 1);
        tile_make(T_LETTERS + 64 + c, 0, 0, 1, 2);
        tile_make(T_LETTERS + 128 + c, 0, 1, 1, 2);
    }
    radar_start();
    screen_clear(T_PANEL);
    ZXN_NEXTREG(REG_TILEMAP_BASE_ADDRESS, 0x20);
    ZXN_NEXTREG(REG_TILE_DEFINITIONS_BASE_ADDRESS, 0x00);
    ZXN_NEXTREG(REG_TILEMAP_TRANSPARENCY_INDEX, 0x0F);
    ZXN_NEXTREG(REG_CLIP_WINDOW_CONTROL, 0x08);
    ZXN_NEXTREG(REG_CLIP_WINDOW_TILEMAP, 0);
    ZXN_NEXTREG(REG_CLIP_WINDOW_TILEMAP, 159);
    ZXN_NEXTREG(REG_CLIP_WINDOW_TILEMAP, 0);
    ZXN_NEXTREG(REG_CLIP_WINDOW_TILEMAP, 255);
    ZXN_NEXTREG(REG_FALLBACK_COLOR, 0);
    ZXN_NEXTREG(REG_ULA_CONTROL, 0x80);
    ZXN_NEXTREG(REG_TILEMAP_CONTROL, 0x82);     /* on, 40 x 32, 512 tiles */
    return 0;
}

/* --- large letters --------------------------------------------------------------------------- */

static uint8_t big_count, big_code[8], big_first[8], big_used;

void big_new(void)
{
    big_count = big_used = 0;
}

static uint16_t big_letter(uint8_t c)
{
    uint8_t n, x, y;

    for (n = 0; n != big_count; ++n)
        if (big_code[n] == c)
            return T_BIG + big_first[n];
    if (big_count == 8 || big_used + wide * high > 48)
        return T_BIG;
    big_code[big_count] = c;
    big_first[big_count++] = big_used;
    shape_get(c);
    n = big_used;
    for (y = 0; y != high; ++y)
        for (x = 0; x != wide; ++x)
            tile_make(T_BIG + big_used++, x, y, wide, high);
    return T_BIG + n;
}

/* --- printing ------------------------------------------------------------------------------------ */

void place(uint8_t r, uint8_t c)
{
    if (building) {
        if (c >= 21) {
            /* the parts have 4 lines each here, and 3 in the original */
            r += (uint8_t)(r - 1) / 3;
            c += 8;
        } else {
            r += r > 20 ? 5 : r > 3 ? 2 : 1;
            c += r > 24 ? 2 : 3;
        }
    } else if (c >= 22) {
        c += PANEL_COL - 22;
        ++r;
    } else {
        r += at_row;
        c += at_col;
    }
    row = r;
    first_col = col = c;
}

void small(void)
{
    high = wide = 0;
}

static void next_line(void)
{
    ++row;
    col = first_col;
}

void letter(uint8_t c)
{
    uint16_t t;
    uint8_t x, y;

    if (wide == 2) {
        if (c != ' ') {
            t = big_letter(c);
            for (y = 0; y != high; ++y)
                for (x = 0; x != 2; ++x)
                    tile_put(row + y, col + x, t++, colours);
        }
        col += 2;
        return;
    }
    if (high == 2) {
        tile_put(row, col, T_LETTERS + 32 + c, colours);
        tile_put(row + 1, col++, T_LETTERS + 96 + c, colours);
    } else
        tile_put(row, col++, T_LETTERS - 32 + c, colours);
}

/* The original's attribute of a text, as a palette. */
static uint8_t palette_of(uint8_t a)
{
    switch (a & 0x7F) {
    case 0x46: return P_YELLOW;
    case 0x45: return P_CYAN;
    case 0x44: return P_GREEN;
    case 0x43: return P_MAGENTA;
    case 0x4D: return P_ITEM;
    case 0x4E: return P_CURSOR;
    case 0x4F: return P_CHOSEN;
    case 0x57: return P_RED;
    }
    return P_WHITE;
}

void say(uint16_t text)
{
    uint8_t c, r;

    for (;;) {
        c = orig(text++);
        switch (c) {
        case 0:
            return;
        case 1:
            r = orig(text++);
            place(r, orig(text++));
            break;
        case 2:
            colours = palette_of(orig(text++));
            break;
        case 3:
            next_line();
            break;
        case 4:
            c = orig(text++);
            high = c >> 4;
            wide = c & 15;
            break;
        default:
            letter(c);
        }
    }
}

void number(uint16_t n, uint8_t digits)
{
    static const uint16_t tens[5] = { 10000, 1000, 100, 10, 1 };
    uint8_t k, d, any = 0;

    for (k = 0; k != 5; ++k) {
        for (d = 0; n >= tens[k]; ++d)
            n -= tens[k];
        any |= d;
        if (k >= 5 - digits || any)
            letter(any || k == 4 ? '0' + d : ' ');
    }
}

void number_2(uint8_t n)
{
    number(n, 2);
}

void number_2z(uint8_t n)
{
    letter('0' + n / 10);
    letter('0' + n % 10);
}
