/* The rules of the game. They change the state and never draw: what must be seen
 * or heard, they ask for with the functions at the end.
 *
 * They have no hardware in them, and compile for the computer too, with HOST
 * (test/rules). The order of the calls of chance() is part of the rules.
 * docs/map.md describes them. */
#ifndef RULES_H
#define RULES_H

#include <stdint.h>

/* --- the world: 512 x 16 cells, one byte each ------------------------------- */

#define WORLD_AT    0x2000          /* where the page of the world is in play: MMU1 */
#define WORLD_END   0x4000
#ifdef HOST
extern uint8_t world_bytes[8192];
#define CELL(a)     (world_bytes[(uint16_t)((a) - WORLD_AT) & 8191])
#else
#define CELL(a)     (*(uint8_t *)(a))
#endif
#define ROW         512             /* from a row to the next */
#define WIDE        512
#define ROWS        16

#define CELL_PIECE  0x1F            /* the number of its picture. 0: open ground */
#define CELL_PART   0x20            /* a piece takes 2 x 2 cells: not its first one */
#define CELL_THING  0x40            /* a robot, a shot or a thing is here */
#define CELL_SHIP   0x80

/* a building or a mountain of n cells is a piece with its first cell at bottom left */
#define PIECE_STONES 6              /* and 7: what a blast leaves */

/* --- the state ------------------------------------------------------------------ */

#define GO_RIGHT 1                  /* directions, as bits. Also the keys */
#define GO_LEFT  2
#define GO_DOWN  4
#define GO_UP    8
#define KEY_FIRE 16
#define KEY_SAVE 32
#define KEY_ABORT 64
#define KEY_PAUSE 128

typedef struct {
    uint16_t at;                    /* its cell. 0: there is no robot */
    uint16_t x;
    uint8_t y;
    uint8_t dir;                    /* where it goes */
    int8_t steps;                   /* before it decides again */
    uint8_t parts;                  /* PART_* */
    uint8_t face;                   /* where it looks */
    uint8_t high;                   /* the sum of its parts */
    uint8_t mode;                   /* MODE_*, and ENEMY */
    uint8_t order;                  /* ORDER_* */
    int8_t strength;                /* 100 to 0. Below: it burns, up to 0 */
    uint8_t ground;                 /* the height that it stands on */
    uint8_t target;                 /* a robot or a building, or twice the miles */
    uint8_t wait;                   /* passes to its next step */
} robot_t;

#define PART_BIPOD   0x01
#define PART_TRACKS  0x02
#define PART_GRAV    0x04
#define PART_CANNON  0x08
#define PART_MISSILES 0x10
#define PART_PHASERS 0x20
#define PART_NUCLEAR 0x40
#define PART_ELECTRONICS 0x80

#define MODE_MENU    1              /* its menu is open: it stands */
#define MODE_DRIVEN  2              /* the player drives it */
#define ENEMY        0x80

enum { ORDER_STOP, ORDER_ADVANCE, ORDER_RETREAT, ORDER_ROBOTS, ORDER_FACTORIES, ORDER_WARBASES,
       ORDER_TAKE_NEUTRAL, ORDER_TAKE_FACTORIES, ORDER_TAKE_WARBASES };

#define NOBODY 0xFF                 /* a target */
#define SIDE_ROBOTS 24
#define ROBOTS      48              /* the player's, then the enemy's */

typedef struct {
    uint16_t at;                    /* 0: no shot */
    uint16_t x;
    uint8_t y;
    uint8_t dir;
    uint8_t range;
    uint8_t kind;                   /* 1 cannon, 2 missile, 3 phaser */
    uint8_t high;
} shot_t;

#define SHOTS 5                     /* the driven robot's, two for each side */

typedef struct {
    uint16_t at;                    /* 0: free */
    uint8_t kind;                   /* THING_* */
} thing_t;

#define THINGS 56
#define THING_PAD   0               /* 1 to 6: the sign of a factory */
#define THING_FLAG  7               /* 8: the enemy's */

typedef struct {
    uint16_t x;
    uint8_t y;
    uint8_t kind;                   /* 0 warbase, 1 to 6 factory, and OWNER_* */
    uint8_t hold;                   /* passes that a robot is in it */
} building_t;

#define WARBASES  4
#define BUILDINGS 28
#define OWNER_HUMAN 0x40
#define OWNER_ENEMY 0x20
#define OWNER_ANY   0xE0
#define IN_RUINS    0x80

/* resources and factories are in this order: general and warbases first */
#define GOODS 7

typedef struct {
    uint32_t seed;                  /* unused as a number: chance() has its bytes */
    uint8_t pick;
    uint16_t view_x;                /* the first column of the original's view */
    uint8_t ship_y;
    uint16_t ship_x;
    uint8_t ship_z;
    uint8_t rise;                   /* the ship goes up by itself */
    uint8_t radar;                  /* the first column of the radar / 8 */
    uint8_t minute, hour;
    uint16_t day;
    uint8_t goods[GOODS], enemy_goods[GOODS];
    uint8_t humans[GOODS], human_robots;        /* buildings of each kind */
    uint8_t enemies[GOODS], enemy_robots;
    robot_t robots[ROBOTS];
    shot_t shots[SHOTS];
    thing_t things[THINGS];
    building_t buildings[BUILDINGS];
} state_t;

#define RISE_AFTER_MENU 5
extern state_t g;
extern uint8_t keys;                /* what the player holds: GO_* and KEY_* */
extern uint8_t side;                /* 1: the rules work for the enemy */

/* A byte of the original, by its address in the original's memory. */
uint8_t orig(uint16_t address);

/* Tables of the original. tables_make() reads them from the player's file. */
extern uint8_t part_high[8];        /* from bipod up, as PART_* */
extern uint8_t piece_high[32];      /* the height of each piece of the ground */
extern uint8_t thing_high[9];       /* and of each thing, with what it is on */
extern uint8_t robot_waits[9];      /* passes for a step: by ground, then by its first part */
extern uint8_t part_cost[8], part_goods[8];     /* and what each part takes */
void tables_make(void);

/* --- in main memory: small questions that all ask ---------------------------------- */

uint8_t chance(void);
uint16_t cell_at(uint16_t x, uint8_t y);
robot_t *robot_at(uint16_t at);         /* 0 when there is none */
thing_t *thing_at(uint16_t at);
uint8_t ground_at(uint16_t x, uint8_t y);   /* the height under 2 x 2 cells */
uint8_t bits_in(uint8_t dirs);
#define ENEMY_OF(r) ((r)->mode & ENEMY)

/* --- the bank of the rules --------------------------------------------------------- */

/* A new game: the world from the original's lists, and the start of all. */
void *world_new(void);

/* A pass is SLICES calls of pass_slice, 0 first. A frame does one. */
#define SLICES 10
#define FRAMES_A_PASS 10
extern uint8_t slice;
extern uint8_t ship_held;           /* 1: a menu is open, and the ship stays */
void *pass_slice(void);
extern uint8_t clock_result;        /* after the last slice: 0, or OVER_* */
#define OVER_WON  1
#define OVER_LOST 2

/* What the ship is over, after a pass. */
#define OVER_NOTHING 0
#define OVER_ROBOT   1              /* one of the player's: `chosen` is its number */
#define OVER_PAD     2
extern uint8_t chosen;
void *ship_over(void);              /* returns OVER_* */

/* The construction screen. */
extern uint8_t new_parts;
extern uint8_t stock[GOODS];        /* the goods, less what the new robot costs */
void *build_open(void);
void *build_part(void);             /* puts part number `chosen` in or takes it out */
void *build_start(void);            /* returns 1 when the robot starts */
void *build_close(void);            /* without a robot */

/* The menus of robot `chosen`. */
extern uint8_t new_order, new_miles;
void *order_give(void);
void *menu_open(void);
void *menu_close(void);
void *drive_on(void);
void *drive_off(void);
/* 1 nuclear, 2 phasers, 3 missiles, 4 cannon: returns 1 when it fires, 2 after a blast */
extern uint8_t weapon;
void *weapon_fire(void);

void counts_make(void);
void robots_count(void);

/* --- what the rules ask for ----------------------------------------------------------- */

#define SOUND_SHOT  1
#define SOUND_MISS  2
#define SOUND_HIT   3
#define SOUND_WRECK 4
void ask_sound(uint8_t n);
void ask_panel(void);                               /* the numbers changed */
void ask_ground(uint16_t x, uint8_t y);             /* a piece or a thing changed here */
void ask_blast(uint16_t x, uint8_t y);
void ask_step(uint8_t n, uint16_t x, uint8_t y, uint8_t ground);    /* robot n goes from here, in robot.wait passes */
void ask_shot(uint8_t n, uint16_t x, uint8_t y);    /* shot n goes from here, in a pass */
void ask_look(uint8_t n);                           /* robot n is new, turned, or gone */

#endif
