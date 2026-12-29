/* Plays the same game twice: with the original's own code in a small Z80, and with
 * src/rules. After each pass the state must be the same.
 *
 * usage: rules ROM TAPE SEED PASSES [-v | -e]
 * -e: the player builds all the time, and has the goods for it */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../z80.h"
#include "../../src/rules/rules.h"

uint8_t world_bytes[8192];
static uint8_t tape[48361];
static int loud, eager;
static long passes;

uint8_t orig(uint16_t a) { return tape[a - 0x4000]; }
void ask_sound(uint8_t n) { }
void ask_panel(void) { }
void ask_ground(uint16_t x, uint8_t y) { }
void ask_blast(uint16_t x, uint8_t y) { }
void ask_step(uint8_t n, uint16_t x, uint8_t y, uint8_t z) { }
void ask_shot(uint8_t n, uint16_t x, uint8_t y) { }
void ask_look(uint8_t n) { }

/* the player's keys, for both programs */
static uint32_t dice = 1;
static unsigned roll(unsigned n) { dice = dice * 1103515245u + 12345u; return (dice >> 16) % n; }

static uint8_t in(uint16_t p)
{
    /* the keys of the original's table: P O A Q, symbol shift */
    uint8_t v = 0xFF;
    if (!(p & 1)) {
        if (!(p & 0x2000)) v &= ~((keys & 1 ? 1 : 0) | (keys & 2 ? 2 : 0));
        if (!(p & 0x0200)) v &= ~(keys & 4 ? 1 : 0);
        if (!(p & 0x0400)) v &= ~(keys & 8 ? 1 : 0);
        if (!(p & 0x8000)) v &= ~(keys & 16 ? 2 : 0);
    }
    return v;
}

#define W(a) (z.m[a] | z.m[(a) + 1] << 8)
static void call(uint16_t a)
{
    z.sp = 0xFFF0 - 0x3000;     /* in the picture's part of the RAM */
    if (!z80_call(a, 40000000)) { printf("the original does not come back from %04x (at %04x)\n", a, z.pc); exit(1); }
}

static int bad;
static void same(const char *what, int n, int ours, int theirs)
{
    if (ours != theirs) {
        if (bad++ < 12) printf("pass %ld: %s %d is %d, the original has %d\n", passes, what, n, ours, theirs);
    }
}

static uint16_t at_of(uint16_t a) { return a ? a - WORLD_AT + 0xDD00 : 0; }

static void compare(void)
{
    static const char *field[16] = { "at", "at", "x", "x", "y", "dir", "steps", "parts", "face", "high", "mode", "order", "strength", "ground", "target", "wait" };
    int n, k;
    for (n = 0; n < 8192; ++n)
        same("cell", n, world_bytes[n], z.m[0xDD00 + n]);
    for (n = 0; n < ROBOTS; ++n) {
        const uint8_t *o = z.m + 0xDA00 + 16 * n, *w = (const uint8_t *)(g.robots + n);
        if (!o[1]) { same("robot", n, g.robots[n].at, 0); continue; }
        same("robot's cell", n, at_of(g.robots[n].at), o[0] | o[1] << 8);
        for (k = 2; k < 16; ++k)
            if (w[k] != o[k]) {
                char t[40];
                sprintf(t, "robot's %s", field[k]);
                same(t, n, w[k], o[k]);
            }
    }
    for (n = 0; n < SHOTS; ++n) {
        const uint8_t *o = z.m + 0xD7D3 + 9 * n;
        shot_t *s = g.shots + n;
        if (!o[1]) { same("shot", n, s->at, 0); continue; }
        same("shot's cell", n, at_of(s->at), o[0] | o[1] << 8);
        same("shot's x", n, s->x, o[2] | o[3] << 8);
        same("shot's y", n, s->y, o[4]);
        same("shot's dir", n, s->dir, o[5]);
        same("shot's range", n, s->range, o[6]);
        same("shot's kind", n, s->kind, o[7]);
    }
    for (n = 0; n < THINGS; ++n) {
        const uint8_t *o = z.m + 0xFF01 + 3 * n;
        thing_t *t = g.things + n;
        if (!o[1]) { same("thing", n, t->at, 0); continue; }
        same("thing's cell", n, at_of(t->at), o[0] | o[1] << 8);
        same("thing's kind", n, t->kind, o[2]);
    }
    for (n = 0; n < BUILDINGS; ++n) {
        const uint8_t *o = z.m + 0xFD70 + 5 * n;
        building_t *b = g.buildings + n;
        same("building's x", n, b->x, o[0] | o[1] << 8);
        same("building's y", n, b->y, o[2]);
        same("building's kind", n, b->kind, o[3]);
        same("building's hold", n, b->hold, o[4]);
    }
    for (n = 0; n < 4; ++n)
        same("seed", n, ((uint8_t *)&g.seed)[n], z.m[0xFD00 + n]);
    same("ship x", 0, g.ship_x, W(0xFD0E));
    same("ship y", 0, g.ship_y, z.m[0xFD0D]);
    same("ship z", 0, g.ship_z, z.m[0xFD10]);
    same("view", 0, g.view_x, W(0xFD0A));
    same("rise", 0, g.rise, z.m[0xFD30]);
    same("radar", 0, g.radar, z.m[0xFD1B]);
    same("minute", 0, g.minute, z.m[0xFD35]);
    same("hour", 0, g.hour, z.m[0xFD36]);
    same("day", 0, g.day, W(0xFD37));
    for (n = 0; n < GOODS; ++n) {
        same("goods", n, g.goods[n], z.m[0xFD22 + n]);
        same("enemy goods", n, g.enemy_goods[n], z.m[0xFD4A + n]);
        same("humans", n, g.humans[n], z.m[0xFD3A + n]);
        same("enemies", n, g.enemies[n], z.m[0xFD42 + n]);
    }
    same("human robots", 0, g.human_robots, z.m[0xFD41]);
    same("enemy robots", 0, g.enemy_robots, z.m[0xFD49]);
}

static void patch(uint16_t a) { z.m[a] = 0xC9; }

/* The original's words for our menu calls. */
static void theirs_menu(uint16_t a, uint8_t reg)
{
    z.ix = 0xDA00 + 16 * chosen;
    z.iy = z.ix;
    z.a = reg;
    call(a);
}

static int seen[8];
int main(int n, char **v)
{
    FILE *f = fopen(v[1], "rb");
    long most = atol(v[4]);
    int hold = 0, k, driven = 0;

    fread(z.m, 1, 16384, f);
    fclose(f);
    f = fopen(v[2], "rb");
    fseek(f, 376, SEEK_SET);
    fread(tape, 1, sizeof tape, f);
    fclose(f);
    memcpy(z.m + 0x4000, tape, sizeof tape);
    memset(z.m + 0x4000 + sizeof tape, 0, 0x10000 - 0x4000 - sizeof tape);
    loud = n > 5 && !strcmp(v[5], "-v");
    eager = n > 5 && !strcmp(v[5], "-e");
    dice = atol(v[3]);
    z80_in = in;
    /* leave out what only draws, sounds or waits */
    patch(0xCCBD); patch(0xD293); patch(0xD42D); patch(0xCCAC); patch(0xD5F8); patch(0xD65A);
    patch(0xD427); patch(0xD0CA); patch(0xD1E5); patch(0xD2F6);
    z.m[0xAE1D] = 0xC9;         /* no wait for 10 frames */
    z.m[0xAF00] = 0xC9;
    /* a600 to its first call: the start of the state */
    for (k = 0; k < 4; ++k) z.m[0xFD00 + k] = "\x39\x30\x39\x30"[k];
    z.m[0xFD06] = 0; z.m[0xFD07] = 0xDD;
    z.m[0xFD0E] = 17; z.m[0xFD0D] = 10; z.m[0xFD30] = 3; z.m[0xFD22] = z.m[0xFD4A] = 20;
    /* the interrupt's vectors and its jump, which a fault of the original reads */
    memset(z.m + 0xFE00, 0xFD, 257);
    z.m[0xFDFD] = 0xC3; z.m[0xFDFE] = 0x66; z.m[0xFDFF] = 0xD5;
    call(0xBC6F);
    tables_make();
    world_new();
    /* other seeds for other games */
    for (k = 0; k < 4; ++k) ((uint8_t *)&g.seed)[k] = z.m[0xFD00 + k] = roll(256);
    compare();
    for (passes = 1; passes <= most && !bad; ++passes) {
        uint8_t over;
        if (hold-- <= 0) {
            static const uint8_t ways[12] = { 1, 1, 1, 2, 4, 8, 5, 9, 16, 17, 0, 20 };
            keys = ways[roll(12)];
            hold = roll(25);
        }
        z.m[0xFD0C] = keys;
        if (driven && (g.robots[chosen].at == 0 || roll(60) == 0)) {
            drive_off();
            if (z.m[0xDA01 + 16 * chosen]) z.m[0xDA0A + 16 * chosen] = 1;
            /* and the end of the menu */
            menu_close();
            if (z.m[0xDA01 + 16 * chosen]) { z.m[0xDA06 + 16 * chosen] = 0; z.m[0xDA0A + 16 * chosen] = 0; z.m[0xFD30] = 5; }
            driven = 0;
        }
        if (getenv("AT") && passes == atol(getenv("AT"))) {
            int r = atoi(getenv("ROBOT")), a;
            robot_t *p = g.robots + r;
            printf("robot %d x %d y %d dir %d steps %d parts %02x face %d high %d mode %02x order %d strength %d ground %d target %d wait %d\n", r, p->x, p->y, p->dir, p->steps, p->parts, p->face, p->high, p->mode, p->order, p->strength, p->ground, p->target, p->wait);
            for (a = 0; a < 5; ++a) printf("shot %d at %x kind %d\n", a, g.shots[a].at, g.shots[a].kind);
            for (a = 0; a < 16; ++a) { for (k = -10; k < 12; ++k) printf("%02x ", CELL(cell_at(p->x, a) + k)); printf("\n"); }
            printf("target %d %d %02x\n", g.buildings[4 + (p->target % 24)].x, g.buildings[4 + (p->target % 24)].y, g.buildings[4 + (p->target % 24)].kind);
        }
        for (k = 0; k < SLICES; ++k) {
            uint8_t was = keys;
            pass_slice();
            if (k < SLICES - 1) keys = was;
            keys = was;
        }
        if (!driven) call(0xAF11);
        call(0xB0CA);
        z.m[0xFD34] = 10;
        if (clock_result) {
            /* the original stays in its last screen */
            same("the end", clock_result, clock_result == OVER_WON ? z.m[0xFD42] : z.m[0xFD3A], 0);
            printf("over: %s after %ld passes\n", clock_result == OVER_WON ? "won" : "lost", passes);
            break;
        }
        call(0xAD62);
        compare();
        if (bad) break;
        /* sometimes the player lands, builds and gives orders */
        if (!driven && passes % (eager ? 9 : 40) == 0) {
            int free = -1;
            for (k = 0; k < WARBASES; ++k) if (g.buildings[k].kind == OWNER_HUMAN) free = k;
            if (free >= 0 && (eager || roll(3))) {
                /* over the pad of a warbase */
                uint16_t c = cell_at(g.ship_x, g.ship_y);
                CELL(c) &= ~CELL_SHIP; z.m[at_of(c)] &= 0x7F;
                g.ship_x = g.buildings[free].x; g.ship_y = g.buildings[free].y - 4; g.ship_z = 15;
                c = cell_at(g.ship_x, g.ship_y);
                CELL(c) |= CELL_SHIP; z.m[at_of(c)] |= 0x80;
                z.m[0xFD0E] = g.ship_x; z.m[0xFD0F] = g.ship_x >> 8; z.m[0xFD0D] = g.ship_y; z.m[0xFD10] = 15;
                over = (uint8_t)(uintptr_t)ship_over();
                if (over == OVER_PAD) {
                    if (eager || roll(4) == 0) for (k = 0; k < GOODS; ++k) g.goods[k] = z.m[0xFD22 + k] = 60;
                    if (build_open()) {
                        uint8_t chosen_parts;
                        z.iy = 0xDA00;
                        while (z.m[z.iy + 1]) z.iy += 16;
                        memcpy(z.m + 0xFD29, z.m + 0xFD22, 7);
                        z.m[0xFD21] = 0;
                        for (k = 0; k < 8; ++k) {
                            uint16_t iy = z.iy;
                            uint8_t part = roll(8), d, c, e = part;
                            chosen = part;
                            build_part();
                            /* the original's own lines for one part, from ca24 to the redraw */
                            z.m[0xFD1F] = 1 + 1; z.m[0xFD20] = part;
                            z.h = part; z.l = 1;
                            z.m[0xCA9A] = 0xC9; z.m[0xCAB7] = 0xC9; patch(0xCC1F); patch(0xCBE0);
                            z.a = part;
                            call(0xCA29);
                            z.iy = iy;
                            same("new parts", part, new_parts, z.m[0xFD21]);
                            for (d = 0; d < GOODS; ++d) same("stock", d, stock[d], z.m[0xFD29 + d]);
                            (void)c; (void)e;
                        }
                        chosen_parts = new_parts;
                        if (build_start()) {
                            uint16_t iy = z.iy;
                            uint8_t *o = z.m + iy;
                            memcpy(z.m + 0xFD22, z.m + 0xFD29, 7);
                            z.h = g.ship_x >> 8; z.l = g.ship_x; z.b = g.ship_y + 4;
                            o[10] = 0;
                            call(0xCC7C);
                            o[7] = z.m[0xFD21]; o[8] = 4; o[13] = 0;
                            { uint8_t h = 0; for (k = 0; k < 8; ++k) if (chosen_parts >> k & 1) h += tape[0xD7B4 - 0x4000 + k]; o[9] = h; }
                            o[5] = 4; o[6] = 5; o[11] = 0; o[12] = 100; o[15] = 1;
                            o[14] = g.robots[(iy - 0xDA00) >> 4].target;
                            chosen = (iy - 0xDA00) >> 4;
                            new_order = eager ? 1 + roll(8) : roll(9); new_miles = roll(51);
                            order_give();
                            /* the original's orders */
                            if (new_order == 1 || new_order == 2) {
                                o[11] = new_order; o[14] = new_miles * 2;
                                if (!new_miles) o[11] = 0;
                            } else if (new_order) {
                                o[11] = new_order;
                                if ((new_order == 4 || new_order == 5) && !(o[7] & 0x40)) o[11] = 0;
                                else {
                                    z.iy = iy; z.l = o[2]; z.h = o[3]; z.m[0xFD51] = 0; o[14] = 0xFF; z.a = new_order;
                                    call(0xB34D);
                                    o[14] = z.d;
                                    if (z.d == 0xFF) o[11] = 0;
                                }
                            }
                            seen[1]++;
                            if (roll(4) == 0) {
                                /* and the player drives it */
                                driven = 1;
                                menu_open(); drive_on();
                                o[10] = 2; o[5] = 0;
                                if (roll(2)) {
                                    /* a shot of its first weapon */
                                    for (weapon = 2; weapon < 4 && !(o[7] & 0x80 >> weapon); ++weapon) ;
                                    if (o[7] & 0x80 >> weapon && !z.m[0xD7D4]) {
                                        same("fire", 0, (int)(uintptr_t)weapon_fire(), 1);
                                        z.ix = iy; z.iy = 0xD7D3; z.a = 5 - weapon;
                                        call(0xB6D6);
                                        seen[2]++;
                                    }
                                }
                            } else if (o[7] & 0x40 && roll(eager ? 40 : 3) == 0) {
                                /* the bomb, at once */
                                if (roll(2)) {
                                    /* somewhere at a building */
                                    building_t *b = g.buildings + roll(BUILDINGS);
                                    robot_t *r = g.robots + chosen;
                                    CELL(r->at) &= ~CELL_THING; z.m[at_of(r->at)] &= ~0x40;
                                    r->x = b->x + roll(3) - 1; r->y = b->y + 1; r->at = cell_at(r->x, r->y);
                                    CELL(r->at) |= CELL_THING; z.m[at_of(r->at)] |= 0x40;
                                    o[0] = at_of(r->at); o[1] = at_of(r->at) >> 8; o[2] = r->x; o[3] = r->x >> 8; o[4] = r->y;
                                }
                                weapon = 1;
                                same("bomb", 0, (int)(uintptr_t)weapon_fire(), 2);
                                z.iy = iy;
                                call(0xB99F);
                                seen[3]++;
                            }
                        } else {
                            uint8_t *o = z.m + z.iy;
                            build_close();
                            o[5] = 4; o[6] = 5; o[11] = 0; o[12] = 100; o[15] = 1;
                        }
                        z.m[0xFD30] = 5;
                        call(0xBB40);
                    } else {
                        uint8_t *o = z.m + 0xDB80;
                        o[5] = 4; o[6] = 5; o[11] = 0; o[12] = 100; o[15] = 1;
                        seen[4]++;
                    }
                }
            }
            compare();
        }
        if (loud && passes % 500 == 0)
            printf("%ld: day %d, robots %d %d, bases %d %d\n", passes, g.day, g.human_robots, g.enemy_robots, g.humans[0], g.enemies[0]);
    }
    printf("seed %s: %ld passes, %d robots built, %d shots, %d bombs, %d times full: %s\n", v[3], passes - 1, seen[1], seen[2], seen[3], seen[4], bad ? "DIFFERENT" : "the same");
    return bad != 0;
}
