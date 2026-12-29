/* The player's ship: it flies one cell a pass, and stands on what is below it. */
#include "rules.h"
#include "inside.h"

#define SHIP_TOP   48
#define X_FIRST    14
#define X_LAST     501

static uint8_t most;

static void floor_thing(uint16_t at)
{
    robot_t *r;
    thing_t *t;
    uint8_t h;

    if (!(CELL(at) & CELL_THING))
        return;
    r = robot_at(at);
    if (r)
        h = r->high + r->ground;
    else {
        t = thing_at(at);
        if (!t)
            return;
        h = thing_high[t->kind];
    }
    if (h > most)
        most = h;
}

static void floor_cell(uint16_t at)
{
    uint8_t h = piece_high[CELL(at) & CELL_PIECE];

    if (h > most)
        most = h;
    floor_thing(at);
}

/* The height of what is under the ship at a place. */
static uint8_t floor_at(uint16_t x, uint8_t y)
{
    uint16_t at = cell_at(x, y);

    most = 0;
    floor_cell(at);
    floor_cell(at + 1);
    floor_cell(at - ROW + 1);
    floor_cell(at - ROW);
    floor_thing(at - ROW - 1);
    floor_thing(at - 1);
    at += ROW;
    if (at < WORLD_END) {
        floor_thing(at - 1);
        floor_thing(at);
        floor_thing(at + 1);
    }
    return most;
}

/* The radar moves by 64 columns when the ship comes near its edge. */
static void radar_follow(void)
{
    uint8_t n = (uint8_t)(g.ship_x >> 3) - g.radar;

    if (n < 2) {
        if (g.radar)
            g.radar -= 8;
    } else if (n >= 14 && g.radar != 48)
        g.radar += 8;
}

/* The ship goes by `keys`. */
void ship_step(void)
{
    uint8_t way, n;
    uint16_t x;

    CELL(cell_at(g.ship_x, g.ship_y)) &= ~CELL_SHIP;
    if ((keys & (GO_DOWN | GO_UP)) && g.rise)
        --g.rise;
    way = keys & (GO_LEFT | GO_RIGHT);
    x = g.ship_x;
    if (way == GO_RIGHT && x != X_LAST)
        ++x;
    else if (way == GO_LEFT && x != X_FIRST)
        --x;
    if (x != g.ship_x) {
        if (g.ship_z >= floor_at(x, g.ship_y))
            g.ship_x = x;
        n = (uint8_t)(g.ship_x - g.view_x);
        if (n == 13)
            --g.view_x;
        else if (n == 22)
            ++g.view_x;
    }
    way = keys & (GO_DOWN | GO_UP);
    if (way && way != (GO_DOWN | GO_UP)) {
        n = (way == GO_DOWN ? g.ship_y + 1 : g.ship_y - 1) & 15;
        if (n && g.ship_z >= floor_at(g.ship_x, n))
            g.ship_y = n;
    }
    if (g.rise) {
        --g.rise;
        way = 1;
    } else
        way = keys & KEY_FIRE;
    if (way) {
        if (g.ship_z < SHIP_TOP)
            g.ship_z += 2;
    } else if (g.ship_z) {
        n = g.ship_z - 1;
        if (n >= floor_at(g.ship_x, g.ship_y))
            g.ship_z = n;
    }
    radar_follow();
    CELL(cell_at(g.ship_x, g.ship_y)) |= CELL_SHIP;
}
