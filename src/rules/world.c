/* The world: how it starts, who has the buildings, what a blast leaves. */
#include <string.h>
#include "rules.h"
#include "inside.h"

/* Puts a piece on 2 x 2 cells. */
void piece_put(uint16_t at, uint8_t piece)
{
    CELL(at) = piece;
    piece |= CELL_PART;
    CELL(at + 1) = piece;
    CELL(at - ROW) = piece;
    CELL(at - ROW + 1) = piece;
}

static void place_of(uint16_t at)
{
    at -= WORLD_AT;
    ask_ground(at & (WIDE - 1), (uint8_t)(at >> 8) >> 1);
}

void rubble_put(uint16_t at)
{
    piece_put(at, PIECE_STONES + (chance() & 1));
    place_of(at);
}

static uint16_t step_by(uint16_t at, uint8_t dx, uint8_t dy)
{
    return at + (int8_t)dx + (int8_t)dy * ROW;
}

/* A shape is a list of a piece and the step to the next one, up to a step of 0. */
static uint16_t shape_at(uint8_t n)
{
    return orig(0xBF9C + 2 * n) | (uint16_t)orig(0xBF9D + 2 * n) << 8;
}

static void shape_put(uint16_t at, uint8_t n)
{
    uint16_t p = shape_at(n);
    uint8_t t, dx, dy;

    for (;;) {
        t = orig(p++);
        if (t)
            piece_put(at, t);
        dx = orig(p++);
        dy = orig(p++);
        if (!dx && !dy)
            return;
        at = step_by(at, dx, dy);
    }
}

static void shape_wreck(uint16_t at, uint8_t n)
{
    uint16_t p = shape_at(n);
    uint8_t dx, dy;

    for (;;) {
        if (orig(p++))
            rubble_put(at);
        dx = orig(p++);
        dy = orig(p++);
        if (!dx && !dy)
            return;
        at = step_by(at, dx, dy);
    }
}

static void thing_add(uint16_t at, uint8_t kind)
{
    thing_t *t = g.things;
    uint8_t n;

    for (n = THINGS; n; --n, ++t)
        if (!t->at) {
            t->at = at;
            t->kind = kind;
            CELL(at) |= CELL_THING;
            place_of(at);
            return;
        }
}

static void thing_remove(uint16_t at)
{
    thing_t *t = thing_at(at);

    if (t) {
        t->at = 0;
        CELL(at) &= ~CELL_THING;
        place_of(at);
    }
}

/* Gives a building to a side: 0 the player, 1 the enemy. */
static void building_give(uint8_t n, uint8_t to)
{
    building_t *b = g.buildings + n;
    uint16_t at = cell_at(b->x, b->y);

    b->kind = (b->kind & 0x1F) | (to ? OWNER_ENEMY : OWNER_HUMAN);
    if (n < WARBASES) {
        at -= 4 * ROW;
        thing_remove(at);
        thing_remove(at - 4);
        thing_remove(at + 4);
        if (to)
            thing_add(at + 4, THING_FLAG + 1);
        else {
            thing_add(at, THING_PAD);
            thing_add(at - 4, THING_FLAG);
        }
        return;
    }
    at -= 2 * ROW;
    thing_remove(at + 2);
    thing_remove(at - 2);
    thing_add(to ? at + 2 : at - 2, THING_FLAG + to);
}

void building_wreck(uint8_t n)
{
    building_t *b = g.buildings + n;
    uint16_t top, at = cell_at(b->x, b->y);

    b->kind = IN_RUINS;
    if (n < WARBASES) {
        top = at - 4 * ROW;
        thing_remove(top);
        thing_remove(top - 4);
        thing_remove(top + 4);
        shape_wreck(at, 0);
        return;
    }
    top = at - 2 * ROW;
    thing_remove(top + 2);
    thing_remove(top);
    thing_remove(top - 2);
    shape_wreck(at, 1);
}

/* How many buildings of each kind the two sides have. */
void counts_make(void)
{
    building_t *b = g.buildings;
    uint8_t n;

    memset(g.humans, 0, GOODS);
    memset(g.enemies, 0, GOODS);
    for (n = BUILDINGS; n; --n, ++b) {
        if (b->kind & IN_RUINS)
            continue;
        if (b->kind & OWNER_HUMAN)
            ++g.humans[b->kind & 7];
        else if (b->kind & OWNER_ENEMY)
            ++g.enemies[b->kind & 7];
    }
}

void robots_count(void)
{
    robot_t *r = g.robots;
    uint8_t n;

    g.human_robots = g.enemy_robots = 0;
    for (n = 0; n != ROBOTS; ++n, ++r)
        if (r->at) {
            if (n < SIDE_ROBOTS)
                ++g.human_robots;
            else
                ++g.enemy_robots;
        }
}

/* The last slice of a pass: the clock, the goods of a new day, and robots that hold
 * a building until it is theirs. */
#define HOLD 144

static void day_goods(uint8_t *goods, const uint8_t *has)
{
    uint8_t n, more = *has * 5;

    for (n = GOODS; n; --n) {
        more += *goods;
        *goods++ = more > 99 ? 99 : more;
        more = *++has * 2;
    }
}

void clock_step(void)
{
    building_t *b = g.buildings;
    uint8_t n, more = 0;
    uint16_t at;
    robot_t *r;

    chance();
    clock_result = 0;
    g.minute += 5;
    if (g.minute == 60) {
        g.minute = 0;
        if (++g.hour == 24) {
            g.hour = 0;
            ++g.day;
            day_goods(g.goods, g.humans);
            day_goods(g.enemy_goods, g.enemies);
            ask_panel();
        }
    }
    if (!g.enemies[0])
        clock_result = OVER_WON;
    else if (!g.humans[0])
        clock_result = OVER_LOST;
    if (clock_result)
        return;
    for (n = 0; n != BUILDINGS; ++n, ++b) {
        at = cell_at(b->x, b->y);
        if (!(CELL(at) & CELL_THING)) {
            b->hold = 0;
            continue;
        }
        if (++b->hold < HOLD)
            continue;
        b->hold = 0;
        r = robot_at(at);
        if (r) {
            ++more;
            building_give(n, r->mode >> 7);
        }
    }
    if (more) {
        counts_make();
        ask_panel();
    }
}

/* --- a new game ------------------------------------------------------------------ */

static void ground_make(uint16_t p, uint16_t first)
{
    uint16_t at;
    uint8_t t;

    for (;;) {
        t = orig(p++);
        if (!t)
            return;
        at = cell_at(first + orig(p), orig(p + 1));
        p += 2;
        if (t & 0x80)
            shape_put(at, t & 0x7F);
        else
            piece_put(at, t);
    }
}

static uint8_t warbase, factory;

static void buildings_make(uint16_t p, uint16_t first)
{
    building_t *b;
    uint16_t at;
    uint8_t kind;

    for (;;) {
        kind = orig(p++);
        if (kind & 0x80)
            return;
        b = g.buildings + (kind ? factory++ : warbase++);
        b->x = first + orig(p++);
        b->y = orig(p++);
        b->kind = kind;
        b->hold = 0;
        at = cell_at(b->x, b->y);
        shape_put(at, kind ? 1 : 0);
        if (kind)
            thing_add(at - 2 * ROW, kind);
    }
}

void *world_new(void)
{
    static const uint8_t start[4] = { 0x39, 0x30, 0x39, 0x30 };
    uint8_t pick = g.pick;

    memset(&g, 0, sizeof(g));
    memcpy(&g.seed, start, 4);
    g.pick = pick;
    memset(&CELL(WORLD_AT), 0, WORLD_END - WORLD_AT);
    g.ship_x = 17;
    g.ship_y = 10;
    g.rise = 3;
    g.goods[0] = g.enemy_goods[0] = 20;
    ship_held = slice = side = 0;
    ground_make(0xBDA9, 0);
    ground_make(0xBE79, 256);
    warbase = 0;
    factory = WARBASES;
    buildings_make(0xBF46, 0);
    buildings_make(0xBF6E, 256);
    building_give(0, 0);
    building_give(1, 1);
    building_give(2, 1);
    building_give(3, 1);
    counts_make();
    CELL(cell_at(g.ship_x, g.ship_y)) |= CELL_SHIP;
    return 0;
}
