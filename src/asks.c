/* What the rules ask for. It is only noted here: the view and the panel do it when
 * their time comes. In main memory, because the rules run in another bank. */
#include <string.h>
#include "game.h"

uint16_t spot_x[SPOTS];
uint8_t spot_y[SPOTS], spots;
uint8_t all_changed, panel_changed, blast_now, ground_new;
walk_t walks[ROBOTS];
fly_t flies[SHOTS], ship_fly;
int8_t ship_dz, view_dx;
fire_t fires[FIRES];
look_t looks[LOOKS + PARTS];
uint8_t part_look[32];
uint8_t demo, save_bad, view_left = 8;

void asks_clear(void)
{
    uint8_t n;

    memset(walks, 0, sizeof(walks));
    memset(flies, 0, sizeof(flies));
    memset(&ship_fly, 0, sizeof(ship_fly));
    memset(fires, 0, sizeof(fires));
    for (n = 0; n != ROBOTS; ++n) {
        walks[n].slot = NO_SLOT;
        walks[n].look = 1;
    }
    spots = blast_now = 0;
    ship_dz = view_dx = 0;
    all_changed = panel_changed = 1;
    ship_moved();
    ship_dz = view_dx = 0;
    memset(&ship_fly, 0, sizeof(ship_fly));
}

void ask_sound(uint8_t n)
{
    sound(n);
}

void ask_panel(void)
{
    panel_changed = 1;
}

void ask_ground(uint16_t x, uint8_t y)
{
    /* robots that are drawn with the ground do not count */
    if (!(x & 0x8000))
        ground_new = 1;
    if (spots == SPOTS) {
        all_changed = 1;
        return;
    }
    spot_x[spots] = x;
    spot_y[spots++] = y;
}

void ask_blast(uint16_t x, uint8_t y)
{
    (void)x;
    (void)y;
    blast_now = 1;
    all_changed = 1;
}

void ask_step(uint8_t n, uint16_t x, uint8_t y, uint8_t ground)
{
    robot_t *r = g.robots + n;
    walk_t *w = walks + n;

    w->way = r->x != x ? (r->x > x ? GO_RIGHT : GO_LEFT) : r->y > y ? GO_DOWN : GO_UP;
    w->rest = 8;
    w->sum = 0;
    w->time = (uint8_t)(r->wait * pass_frames);
    w->from = ground;
}

void ask_look(uint8_t n)
{
    walks[n].look = 1;
}

void fire_add(uint16_t x, uint8_t y, uint8_t z)
{
    static uint8_t next;
    fire_t *f = fires + next;

    if (++next == FIRES)
        next = 0;
    f->x = x;
    f->y = y;
    f->z = z;
    f->age = 1;
}

void ask_shot(uint8_t n, uint16_t x, uint8_t y)
{
    shot_t *s = g.shots + n;
    fly_t *f = flies + n;

    (void)y;
    if (!x) {
        /* it ends where it is */
        fire_add(s->x, s->y, s->high);
        f->rest = 0;
        return;
    }
    f->rest = 8;
    f->sum = 0;
    f->time = pass_frames;
    f->dx = s->dir & GO_RIGHT ? 2 : s->dir & GO_LEFT ? -2 : 0;
    f->dy = s->dir & GO_DOWN ? 2 : s->dir & GO_UP ? -2 : 0;
}

static uint16_t last_x, last_view;
static uint8_t last_y, last_z;

/* Did the ship or the view move since the last call? It says from where, too. */
uint8_t ship_moved(void)
{
    if (last_x == g.ship_x && last_y == g.ship_y && last_z == g.ship_z && last_view == g.view_x)
        return 0;
    ship_fly.dx = g.ship_x - last_x;
    ship_fly.dy = g.ship_y - last_y;
    ship_dz = g.ship_z - last_z;
    view_dx = g.view_x - last_view;
    ship_fly.rest = 8;
    ship_fly.sum = 0;
    ship_fly.time = ship_held ? walks[chosen].time : pass_frames;
    last_x = g.ship_x;
    last_y = g.ship_y;
    last_z = g.ship_z;
    last_view = g.view_x;
    return 1;
}
