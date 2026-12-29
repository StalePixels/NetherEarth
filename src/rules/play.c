/* A pass, and what the player does in menus. */
#include <string.h>
#include "rules.h"
#include "inside.h"

void *pass_slice(void)
{
    uint8_t n = slice, k;

    if (!n) {
        if (!ship_held)
            ship_step();
        enemy_think();
    } else if (n < 7) {
        for (k = n * 8 - 8, n = 8; n; --n, ++k)
            robot_step(k);
    } else if (n == 7) {
        for (k = 0; k != SHOTS; ++k)
            shot_step(k);
    } else if (n == SLICES - 1)
        clock_step();
    slice = slice == SLICES - 1 ? 0 : slice + 1;
    return 0;
}

#define HERE (g.robots + chosen)

void *ship_over(void)
{
    uint16_t at = cell_at(g.ship_x, g.ship_y);
    robot_t *r;
    thing_t *t;

    if (!(CELL(at) & CELL_THING))
        return (void *)OVER_NOTHING;
    r = robot_at(at);
    if (r) {
        chosen = r - g.robots;
        return chosen < SIDE_ROBOTS && g.ship_z == r->high + r->ground ? (void *)OVER_ROBOT : (void *)OVER_NOTHING;
    }
    t = thing_at(at);
    if (!t || t->kind != THING_PAD || g.ship_z != thing_high[THING_PAD])
        return (void *)OVER_NOTHING;
    at += 4 * ROW;
    if ((CELL(at) | CELL(at + ROW) | CELL(at + ROW - 1) | CELL(at + ROW + 1)) & CELL_THING)
        return (void *)OVER_NOTHING;
    return (void *)OVER_PAD;
}

/* --- the construction screen ------------------------------------------------------- */

static robot_t *new_one;

/* What a new robot gets, whether it started or not. */
static void build_end(void)
{
    new_one->dir = GO_DOWN;
    new_one->steps = 5;
    new_one->order = ORDER_STOP;
    new_one->strength = 100;
    new_one->wait = 1;
    robots_count();
    ask_panel();
}

void *build_open(void)
{
    uint8_t n;

    new_one = g.robots;
    for (n = 0; n != SIDE_ROBOTS; ++n, ++new_one)
        if (!new_one->at)
            break;
    new_parts = 0;
    memcpy(stock, g.goods, GOODS);
    if (n == SIDE_ROBOTS) {
        /* Fault: with 24 robots, the first of the enemy gets this in their place. */
        build_end();
        return 0;
    }
    return (void *)1;
}

/* Gives back what a part cost: its own goods first, the rest as general ones. */
static void part_back(uint8_t n)
{
    uint8_t k = part_goods[n], v = stock[k] + part_cost[n];

    if (v > g.goods[k]) {
        stock[0] += v - g.goods[k];
        v = g.goods[k];
    }
    stock[k] = v;
}

void *build_part(void)
{
    uint8_t n = chosen, bit = 1 << n, k, more;

    if (new_parts & bit) {
        part_back(n);
        new_parts ^= bit;
        return 0;
    }
    if (n < 3 && new_parts & 7) {
        part_back(new_parts & 1 ? 0 : new_parts & 2 ? 1 : 2);
        new_parts &= 0xF8;
    }
    if (((new_parts | bit) & 0x78) == 0x78)
        return 0;                   /* 3 weapons at most */
    k = part_goods[n];
    if (stock[k] >= part_cost[n])
        stock[k] -= part_cost[n];
    else {
        more = part_cost[n] - stock[k];
        if (*stock < more)
            return 0;
        *stock -= more;
        stock[k] = 0;
    }
    new_parts |= bit;
    return (void *)1;
}

void *build_start(void)
{
    if (!(new_parts & 7) || !(new_parts & 0x78))
        return 0;
    memcpy(g.goods, stock, GOODS);
    new_one->mode = 0;
    new_one->x = g.ship_x;
    new_one->y = g.ship_y + 4;
    robot_place(new_one);
    new_one->parts = new_parts;
    new_one->face = GO_DOWN;
    new_one->ground = 0;
    new_one->high = parts_high(new_parts);
    build_close();
    ask_look(new_one - g.robots);
    return (void *)1;
}

void *build_close(void)
{
    g.rise = RISE_AFTER_MENU;
    build_end();
    return 0;
}

/* --- the menus of a robot ------------------------------------------------------------- */

void *menu_open(void)
{
    HERE->mode = MODE_MENU;
    ship_held = 1;
    return 0;
}

void *menu_close(void)
{
    if (HERE->at) {
        HERE->steps = 0;
        HERE->mode = 0;
        g.rise = RISE_AFTER_MENU;
    }
    ship_held = 0;
    return 0;
}

void *order_give(void)
{
    uint8_t n = new_order;

    me = HERE;
    if (n == ORDER_ADVANCE || n == ORDER_RETREAT) {
        me->target = new_miles << 1;
        if (!new_miles)
            n = ORDER_STOP;
    } else if (n) {
        me->order = n;
        if ((n == ORDER_FACTORIES || n == ORDER_WARBASES) && !(me->parts & PART_NUCLEAR))
            n = ORDER_STOP;
        else {
            side = 0;
            me->target = NOBODY;
            me->target = building_find(n);
            if (me->target == NOBODY)
                n = ORDER_STOP;
        }
    }
    me->order = n;
    return 0;
}

void *drive_on(void)
{
    HERE->mode = MODE_DRIVEN;
    HERE->dir = 0;
    return 0;
}

void *drive_off(void)
{
    if (HERE->at)
        HERE->mode = MODE_MENU;
    return 0;
}

void *weapon_fire(void)
{
    robot_t *r = HERE;

    if (!(r->parts & (uint8_t)(PART_ELECTRONICS >> weapon)))
        return 0;
    if (weapon == 1) {
        blast(r);
        return (void *)2;
    }
    if (g.shots[0].at)
        return 0;
    shot_fire(0, r, 5 - weapon);
    return (void *)1;
}
