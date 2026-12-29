/* Where a robot goes, the enemy's building of robots, and nuclear bombs. */
#include <string.h>
#include "rules.h"
#include "inside.h"



/* One of these ways, by chance. */
uint8_t way_random(uint8_t from)
{
    uint8_t way = from;

    for (;;) {
        way &= chance();
        if (!bits_in(way))
            way = from;
        else if (bits_in(way) == 1)
            return way;
    }
}

/* --- targets ------------------------------------------------------------------------- */

/* What an order looks for: the first building, how many, and their owner. */
static building_t *wanted;
static uint8_t wanted_count, wanted_owner;

static void order_wants(uint8_t order)
{
    if (order == ORDER_WARBASES || order == ORDER_TAKE_WARBASES) {
        wanted = g.buildings;
        wanted_count = WARBASES;
    } else {
        wanted = g.buildings + WARBASES;
        wanted_count = BUILDINGS - WARBASES;
    }
    wanted_owner = order == ORDER_TAKE_NEUTRAL ? 0 : side ? OWNER_HUMAN : OWNER_ENEMY;
}

static uint16_t far_from(uint16_t a, uint16_t b)
{
    return a < b ? b - a : a - b;
}

/* The nearest robot of the other side, by columns only. NOBODY: there is none. */
static uint8_t robot_find(void)
{
    robot_t *r = g.robots + (side ? 0 : SIDE_ROBOTS);
    uint16_t d, least = 0x2000;
    uint8_t n, found = NOBODY;

    for (n = 0; n != SIDE_ROBOTS; ++n, ++r)
        if (r->at) {
            d = far_from(r->x, me->x);
            if (d < least) {
                least = d;
                found = n;
            }
        }
    return found;
}

static uint8_t is_taken(uint8_t order, uint8_t n)
{
    robot_t *r = g.robots + (side ? SIDE_ROBOTS : 0);
    uint8_t k;

    for (k = SIDE_ROBOTS; k; --k, ++r)
        if (r->target == n && r->at && r->order == order)
            return 1;
    return 0;
}

/* The nearest building of an order that no robot of this side goes to. */
uint8_t building_find(uint8_t order)
{
    building_t *b;
    uint16_t d, least = 0x2000;
    uint8_t n, found = NOBODY;

    if (order == ORDER_ROBOTS)
        return robot_find();
    order_wants(order);
    b = wanted;
    for (n = 0; n != wanted_count; ++n, ++b)
        if ((b->kind & OWNER_ANY) == wanted_owner && !is_taken(order, n)) {
            d = far_from(b->x, me->x);
            if (d < least) {
                least = d;
                found = n;
            }
        }
    return found;
}

/* --- a robot decides -------------------------------------------------------------------- */

/* `to` and 1 or 2 more: the way of an advance, or a side step. */
static uint8_t way_on(uint8_t to)
{
    uint8_t way;

    to &= 3;
    if (!(to & ways))
        return way_random(ways);
    way = chance() & to;
    if (way)
        return way;
    way = chance() & to;
    if (way)
        return way;
    return way_random(ways & (to ^ 0xFC));
}

/* To a place: dx and dy are from there to the robot. */
static uint8_t way_to(int16_t dx, uint8_t dy)
{
    uint8_t to = 0, off, way;

    if (dx)
        to = ((uint8_t)((uint16_t)dx >> 9) & 3) ^ 2;
    if (dy)
        to |= (dy >> 2 & 12) ^ 8;
    if (!to) {
        if (me->order == ORDER_FACTORIES || me->order == ORDER_WARBASES) {
            blast(me);
            return 0;
        }
        if (me->face == GO_DOWN)
            return 0;
        me->steps = -1;
        return GO_DOWN;
    }
    /* Fault: only the low byte of the distance counts, so 250 columns are near. */
    off = (uint8_t)dx;
    if (off & 0x80)
        off = -off;
    if (off >= 8)
        return way_on(to);
    way = to & ways;
    if (!way)
        return way_random(ways);
    if ((way & 3) && off)
        me->steps = off - 1;
    return way_random(way);
}

uint8_t way_decide(void)
{
    robot_t *r;
    building_t *b;
    uint8_t n, y;
    uint16_t x;

    if (me->order == ORDER_STOP)
        return 0;
    if (me->order < ORDER_ROBOTS)
        return way_on(me->order);
    if (me->order == ORDER_ROBOTS) {
        n = me->target;
        r = g.robots + (side ? 0 : SIDE_ROBOTS);
        if (n & 0x80 || !r[n].at || far_from(r[n].x, me->x) >= 50) {
            me->target = NOBODY;
            n = robot_find();
            me->target = n;
            if (n == NOBODY)
                return way_random(ways);
        }
        r += n;
        return way_to(me->x - r->x, me->y - r->y);
    }
    order_wants(me->order);
    n = me->target;
    b = wanted + n;
    if (n >= wanted_count || (b->kind & OWNER_ANY) != wanted_owner) {
        n = building_find(me->order);
        if (n == NOBODY) {
            if (side)
                me->order = ORDER_ROBOTS;
            return 0;
        }
        me->target = n;
        /* Fault: this one time it goes by what is after the table in memory. */
        if (wanted_count == WARBASES) {
            x = wanted[WARBASES].x;
            y = wanted[WARBASES].y;
        } else {
            x = 0xC300;
            y = 0x66;
        }
    } else {
        x = b->x;
        y = b->y;
    }
    x = me->x - x;
    y = me->y - y;
    if (x)
        y -= 3;                     /* it goes round the building */
    return way_to(x, y);
}

/* --- the enemy builds robots -------------------------------------------------------------- */

/* An enemy robot thinks again about its order. */
static void enemy_order(void)
{
    building_t *b;
    uint8_t n, order = me->order;

    if (order) {
        if (chance() & 31)
            return;
        if (order >= ORDER_FACTORIES) {
            order_wants(order);
            n = me->target;
            b = wanted + n;
            if (n < wanted_count && (b->kind & OWNER_ANY) != wanted_owner && me->y == b->y && me->x == b->x)
                return;
        }
    }
    me->order = ORDER_ROBOTS;
    if (me->parts & PART_NUCLEAR) {
        n = chance();
        order = ORDER_FACTORIES + ((n >> 7 | n) & 1);
    } else {
        n = chance();
        order = ORDER_TAKE_NEUTRAL + (n & 1 ? 0 : n & 2 ? 1 : 2);
    }
    me->order = order;
    me->target = NOBODY;
    n = building_find(order);
    me->target = n;
    if (n == NOBODY)
        me->order = ORDER_ROBOTS;
}

/* What the parts cost, from the goods in `stock`. General goods pay what is
 * missing: returns how many. */
static uint8_t parts_pay(uint8_t parts)
{
    uint8_t n, general = 0;
    int8_t rest;
    uint8_t *good;

    for (n = 0; parts; ++n, parts >>= 1)
        if (parts & 1) {
            good = stock + part_goods[n];
            rest = *good - part_cost[n];
            if (rest < 0) {
                general -= rest;
                rest = 0;
            }
            *good = rest;
        }
    return general;
}

uint8_t parts_high(uint8_t parts)
{
    const uint8_t *h = part_high;
    uint8_t sum = 0;

    for (; parts; parts >>= 1, ++h)
        if (parts & 1)
            sum += *h;
    return sum;
}

/* One robot of the enemy each pass: it thinks, or a new one takes its place. */
void enemy_think(void)
{
    building_t *b = g.buildings;
    uint8_t n = chance() & 31, k, parts, general;
    uint16_t at;

    if (n >= SIDE_ROBOTS)
        return;
    n += SIDE_ROBOTS;
    me = g.robots + n;
    side = 1;
    if (me->at) {
        enemy_order();
        return;
    }
    for (k = WARBASES; k; --k, ++b)
        if (chance() & 1 && b->kind == OWNER_ENEMY)
            break;
    if (!k)
        return;
    at = cell_at(b->x, b->y);
    if ((CELL(at) | CELL(at + ROW) | CELL(at + ROW - 1) | CELL(at + ROW + 1)) & CELL_THING)
        return;
    chance();
    parts = chance();
    if (bits_in(parts & 7) != 1)
        return;
    k = parts >> 3 & 15;
    if (!k || k == 15 || bits_in(k) < ((g.enemy_robots >> 3) + 1 & 3))
        return;
    memcpy(stock, g.enemy_goods, GOODS);
    general = parts_pay(parts);
    /* it keeps half of the general goods, but may always use 11 */
    k = *stock >> 1;
    if (k < 11)
        k = 11;
    if (k < general || *stock < general)
        return;
    *stock -= general;
    memcpy(g.enemy_goods, stock, GOODS);
    me->mode = ENEMY;
    me->x = b->x;
    me->y = b->y;
    robot_place(me);
    me->dir = me->face = GO_DOWN;
    me->steps = 3;
    me->ground = 0;
    me->order = ORDER_STOP;
    me->wait = 1;
    me->strength = 100;
    me->target = NOBODY;
    me->parts = parts;
    me->high = parts_high(parts);
    robots_count();
    ask_panel();
    ask_look(n);
}

/* --- a nuclear bomb --------------------------------------------------------------------------- */

static uint8_t off(uint8_t a, uint8_t b)
{
    a -= b;
    return a & 0x80 ? -a : a;
}

void blast(robot_t *r)
{
    static const uint8_t in[10] = { 0, 2, 1, 0, 0, 0, 0, 0, 1, 2 };
    building_t *b = g.buildings;
    robot_t *hit;
    uint16_t dx, at;
    uint8_t n, k, dy, near = 7, both = 10, c, e, was;

    for (n = 0; n != BUILDINGS; ++n, ++b) {
        if (n == WARBASES) {
            near = 5;
            both = 7;
        }
        if (b->kind & IN_RUINS)
            continue;
        dy = off((n < WARBASES ? r->y + 5 : r->y + 1), b->y);
        if (dy >= near)
            continue;
        dx = far_from(r->x, b->x);
        if (dx >= near || (uint8_t)dx + dy >= both)
            continue;
        building_wreck(n);
        break;
    }
    at = r->at - 4 * ROW - 4;
    for (n = 9; n; --n, at += ROW) {
        /* Fault: the first row of the world is safe. */
        if (at < WORLD_AT + ROW || at >= WORLD_END)
            continue;
        dx = at + in[n];
        for (k = 9 - 2 * in[n]; k; --k, ++dx) {
            c = CELL(dx);
            if (c & CELL_THING) {
                hit = robot_at(dx);
                if (hit) {
                    hit->at = 0;
                    CELL(dx) &= ~CELL_THING;
                    ask_look(hit - g.robots);
                }
                c = CELL(dx);
            }
            if (!(c & CELL_PART) && (c & CELL_PIECE) >= 17 && (c & CELL_PIECE) < 21)
                rubble_put(dx);
        }
    }
    CELL(cell_at(g.ship_x, g.ship_y)) |= CELL_SHIP;
    r->at = 0;
    ask_look(r - g.robots);
    ask_blast(r->x, r->y);
    /* the original's flash takes colours by chance, and so these numbers go */
    was = 0;
    for (n = 61; n; --n) {
        do
            e = chance() & 0x38;
        while (e < 0x10 || e == was);
        was = e;
    }
    robots_count();
    counts_make();
    ask_panel();
}
