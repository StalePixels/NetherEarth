/* What a robot and a shot do in a pass. */
#include "rules.h"
#include "inside.h"

robot_t *me;
uint8_t ways;

/* The terrain that stops a robot: this piece and those after it. */
static uint8_t passable;
static uint8_t in_way;              /* the bits of a cell that stop it */

static uint8_t cell_free(uint16_t at)
{
    uint8_t c = CELL(at);

    return (c & CELL_PIECE) < passable && !(c & in_way);
}

#define CLEAR(a) (!(CELL(a) & in_way))

/* The ways that are free for a robot at `at`. The ship is in the way when it is
 * lower than the robot. */
static uint8_t ways_free(uint16_t at)
{
    uint16_t a;
    uint8_t free = 0;

    in_way = ((uint8_t)(g.ship_z - me->high - me->ground) & 0x80) | CELL_THING;
    passable = me->parts & PART_BIPOD ? 8 : me->parts & PART_TRACKS ? 12 : 15;
    a = at + 2;
    if (cell_free(a - ROW) && cell_free(a) && (a + ROW >= WORLD_END || CLEAR(a + ROW)))
        free |= GO_RIGHT;
    a = at - 1;
    if (cell_free(a - ROW) && CLEAR(a - ROW - 1) && CLEAR(a - 1) && cell_free(a)
            && (a - 1 + ROW >= WORLD_END || CLEAR(a - 1 + ROW)))
        free |= GO_LEFT;
    a = at + ROW;
    if (a < WORLD_END && cell_free(a) && cell_free(a + 1)) {
        a += ROW;
        if (a + 1 >= WORLD_END || (CLEAR(a + 1) && CLEAR(a) && CLEAR(a - 1)))
            free |= GO_DOWN;
    }
    a = at - 2 * ROW;
    if (a >= WORLD_AT && CLEAR(a - 1) && cell_free(a) && cell_free(a + 1))
        free |= GO_UP;
    return free;
}

/* --- shots ------------------------------------------------------------------------- */

/* A line of cells: 1 when it comes to an enemy with nothing before it. */
static uint8_t ray(uint16_t at, int16_t step, uint8_t range)
{
    robot_t *r;

    do {
        at += step;
        if (at < WORLD_AT || at >= WORLD_END)
            return 0;
        if (CELL(at) & CELL_THING) {
            r = robot_at(at);
            return r && (r->mode ^ me->mode) & ENEMY && r->strength > 0;
        }
    } while (--range);
    return 0;
}

/* The directions with an enemy in range. A robot looks at 3 lines in front of it. */
static uint8_t enemies_seen(void)
{
    static const int16_t steps[4] = { -ROW, ROW, -1, 1 };
    uint8_t seen = 0, range, way = GO_UP, n;
    uint16_t at = me->at;
    int16_t step, beside;

    for (n = 0; n != 4; ++n, way >>= 1) {
        step = steps[n];
        range = 8;
        if (me->face == way) {
            range = me->parts & PART_ELECTRONICS ? 12 : 10;
            beside = way & (GO_LEFT | GO_RIGHT) ? ROW : 1;
            if (ray(at - beside, step, range) || ray(at + beside, step, range))
                seen |= way;
        }
        if (ray(at, step, range))
            seen |= way;
    }
    return seen;
}

/* The first free shot of a side, from its place in g.shots. 0: none. */
uint8_t shot_free(uint8_t n)
{
    if (!g.shots[n].at)
        return n;
    ++n;
    return g.shots[n].at ? 0 : n;
}

static void shot_end(uint8_t n, uint8_t sound)
{
    g.shots[n].at = 0;
    ask_shot(n, 0, 0);
    ask_sound(sound);
}

/* The shot is at a thing: a robot loses strength. */
static void shot_hit(uint8_t n, uint16_t at)
{
    robot_t *r = robot_at(at);
    uint8_t d, sound = SOUND_MISS;

    if (r && r->strength > 0) {
        d = (uint8_t)(60 - r->high - r->ground) >> 2;
        r->strength -= d * (g.shots[n].kind + 1);
        sound = SOUND_HIT;
        if (r->strength <= 0) {
            r->strength = -4;
            sound = SOUND_WRECK;
        }
    }
    shot_end(n, sound);
}

static void shot_move(uint8_t n)
{
    shot_t *s = g.shots + n;
    uint16_t at, x = s->x;
    uint8_t dy, dx, y = s->y;

    if (s->dir & GO_RIGHT)
        x += 2;
    else if (s->dir & GO_LEFT)
        x -= 2;
    else if (s->dir & GO_DOWN)
        y += 2;
    else if (s->dir & GO_UP)
        y -= 2;
    if (y >= ROWS || ground_at(x, y) >= s->high) {
        shot_end(n, SOUND_MISS);
        return;
    }
    ask_shot(n, s->x, s->y);
    s->x = x;
    s->y = y;
    s->at = at = cell_at(x, y);
    at -= ROW + 1;
    for (dy = 3; dy; --dy, at += ROW) {
        if (at < WORLD_AT)
            continue;
        if (at >= WORLD_END)
            break;
        for (dx = 0; dx != 3; ++dx)
            if (CELL(at + dx) & CELL_THING) {
                shot_hit(n, at + dx);
                return;
            }
    }
    CELL(s->at) |= CELL_THING;
}

void shot_fire(uint8_t n, robot_t *r, uint8_t kind)
{
    shot_t *s = g.shots + n;

    s->kind = kind;
    s->range = kind == 2 ? 7 : 5;
    if (r->parts & PART_ELECTRONICS)
        ++s->range;
    s->dir = r->face;
    s->high = 10;
    s->x = r->x;
    s->y = r->y;
    s->at = r->at;
    shot_move(n);
    if (s->at)
        ask_sound(SOUND_SHOT);
}

void shot_step(uint8_t n)
{
    shot_t *s = g.shots + n;

    if (!s->at)
        return;
    CELL(s->at) &= ~CELL_THING;
    if (!--s->range)
        shot_end(n, SOUND_MISS);
    else
        shot_move(n);
}

/* --- robots ------------------------------------------------------------------------ */

void robot_place(robot_t *r)
{
    r->at = cell_at(r->x, r->y);
    CELL(r->at) |= CELL_THING;
}

/* It is wrecked. On open ground it leaves stones. */
static void robot_end(uint8_t n)
{
    uint16_t at = me->at;

    CELL(at) &= ~CELL_THING;
    if (!((CELL(at) | CELL(at + 1) | CELL(at - ROW) | CELL(at - ROW + 1)) & (CELL_PIECE | CELL_PART)))
        rubble_put(at);
    me->at = 0;
    robots_count();
    ask_panel();
    ask_look(n);
}

/* Counts the miles of an order. */
static void mile(uint8_t on)
{
    if (me->mode == MODE_DRIVEN)
        return;
    if (!on) {
        if (++me->target >= 100)
            me->target = 99;
    } else if (!--me->target) {
        me->order = ORDER_STOP;
        me->steps = 0;
    }
}

/* One step in a direction, or a turn to it. A robot turns by a quarter. */
static void robot_go(uint8_t n, uint8_t way)
{
    uint8_t face, y;
    uint16_t x;

    if (!way)
        return;
    if (way != me->face) {
        face = way | me->face;
        if (face == (GO_LEFT | GO_RIGHT))
            way = way << 2;
        else if (face == (GO_UP | GO_DOWN))
            way = way >> 2;
        me->face = way;
        ++me->steps;
        ask_look(n);
        return;
    }
    x = me->x;
    y = me->y;
    face = me->ground;
    if (way & (GO_RIGHT | GO_LEFT)) {
        me->x += way & GO_RIGHT ? 1 : -1;
        if (me->order == ORDER_ADVANCE)
            mile(way & GO_RIGHT);
        else if (me->order == ORDER_RETREAT)
            mile(way & GO_LEFT);
    } else if (way & GO_DOWN)
        ++me->y;
    else if (way & GO_UP)
        --me->y;
    me->ground = ground_at(me->x, me->y);
    ask_step(n, x, y, face);
    if (me->mode == MODE_DRIVEN) {
        /* the ship goes with it */
        ship_step();
        g.ship_z = me->high + me->ground;
    }
}

/* The passes to its next step: by the height of the ground and what it goes on. */
static uint8_t robot_wait(void)
{
    uint8_t n = me->parts & PART_BIPOD ? 0 : me->parts & PART_TRACKS ? 1 : 2;

    if (me->ground)
        n += me->ground < 4 ? 3 : 6;
    return robot_waits[n];
}

/* The player drives it. */
static void robot_drive(void)
{
    uint8_t way = keys;

    if (way == me->face)
        way &= ways;
    if (bits_in(way) != 1)
        way = me->dir & ways;
    me->dir = way;
    keys = way;
}

/* It sees an enemy: it turns to it, or fires. Returns 0 when it saw none. */
static uint8_t robot_fight(void)
{
    uint8_t seen = enemies_seen(), n, kind;

    if (!seen)
        return 0;
    if (!(seen & me->face)) {
        me->dir = bits_in(seen) == 1 ? seen : way_random(seen);
        me->steps = 2;
        return 1;
    }
    me->dir = seen & me->face & ways;
    n = shot_free(ENEMY_OF(me) ? 3 : 1);
    if (n) {
        kind = chance() & (PART_CANNON | PART_MISSILES | PART_PHASERS) & me->parts;
        if (kind) {
            shot_fire(n, me, kind & PART_PHASERS ? 3 : kind & PART_MISSILES ? 2 : 1);
            me->dir = 0;
        }
    }
    me->steps = 1;
    return 1;
}

void robot_step(uint8_t n)
{
    int8_t s;

    me = g.robots + n;
    if (!me->at)
        return;
    s = me->strength;
    if (!s) {
        robot_end(n);
        return;
    }
    if (s < 0) {
        /* it burns: it is there on every second pass */
        ++me->strength;
        if (s & 1)
            CELL(me->at) |= CELL_THING;
        else
            CELL(me->at) &= ~CELL_THING;
        return;
    }
    if (me->mode == MODE_MENU)
        return;
    side = me->mode >> 7;
    if (--me->wait)
        return;
    CELL(me->at) &= ~CELL_THING;
    ways = ways_free(me->at);
    if (me->mode == MODE_DRIVEN)
        robot_drive();
    else if (!robot_fight()) {
        if (--me->steps < 0 || !(me->dir & ways)) {
            me->steps = (chance() & 3) + 3;
            s = bits_in(ways) ? way_decide() : ways;
            if (!me->at) {
                /* it was a nuclear bomb */
                ask_look(n);
                return;
            }
            me->dir = s;
        }
    }
    me->wait = robot_wait();    /* for ask_step; it counts from the new place */
    robot_go(n, me->dir);
    me->wait = robot_wait();
    robot_place(me);
}
