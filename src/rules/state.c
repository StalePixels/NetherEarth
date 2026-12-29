/* The state, and the small questions about it. In main memory. */
#include "rules.h"

state_t g;
uint8_t keys, side, slice, clock_result, chosen, ship_held;
uint8_t new_parts, stock[GOODS], new_order, new_miles, weapon;

/* The tables of the original, from the player's file. */
uint8_t part_high[8], piece_high[32], thing_high[9], robot_waits[9], part_cost[8], part_goods[8];

static void table(uint8_t *to, uint16_t from, uint8_t n)
{
    for (; n; --n)
        *to++ = orig(from++);
}

void tables_make(void)
{
    table(part_high, 0xD7B4, 8);
    table(piece_high, 0xD7BC, 23);
    table(thing_high, 0xB0C1, 9);
    table(robot_waits, 0xB61D, 9);
    table(part_cost, 0xCAF0, 8);
    table(part_goods, 0xCAF8, 8);
}

/* The original's random numbers: 32 bits that shift by one, and a byte
 * picks which byte is the result. */
uint8_t chance(void)
{
    uint8_t *s = (uint8_t *)&g.seed;
    uint8_t in, out;

    in = (uint8_t)((s[0] & 0x48) + 0x38) >> 6 & 1;
    out = s[3] >> 7;
    s[3] = s[3] << 1 | in;
    in = out;
    out = s[2] >> 7;
    s[2] = s[2] << 1 | in;
    in = out;
    out = s[1] >> 7;
    s[1] = s[1] << 1 | in;
    s[0] = s[0] << 1 | out;
    g.pick = s[g.pick] & 3;
    return s[g.pick];
}

uint16_t cell_at(uint16_t x, uint8_t y)
{
    return (WORLD_AT + x) + ((uint16_t)(uint8_t)(y << 1) << 8);
}

robot_t *robot_at(uint16_t at)
{
    robot_t *r = g.robots;
    uint8_t n;

    for (n = ROBOTS; n; --n, ++r)
        if (r->at == at)
            return r;
    return 0;
}

thing_t *thing_at(uint16_t at)
{
    thing_t *t = g.things;
    uint8_t n;

    for (n = THINGS; n; --n, ++t)
        if (t->at == at)
            return t;
    return 0;
}

uint8_t ground_at(uint16_t x, uint8_t y)
{
    uint16_t a = cell_at(x, y);
    uint8_t h, most = piece_high[CELL(a) & CELL_PIECE];

    h = piece_high[CELL(a + 1) & CELL_PIECE];
    if (h > most)
        most = h;
    a -= ROW;
    h = piece_high[CELL(a) & CELL_PIECE];
    if (h > most)
        most = h;
    h = piece_high[CELL(a + 1) & CELL_PIECE];
    return h > most ? h : most;
}

uint8_t bits_in(uint8_t dirs)
{
    static const uint8_t bits[16] = { 0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4 };

    return bits[dirs & 15];
}
