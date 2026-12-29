/* What all parts of the game share: the page plan, and the interfaces between the
 * banks. src/rules/rules.h has the state and the rules. */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include <arch/zxn.h>
#include "mem/mem.h"
#include "spooge.h"
#include "rules/rules.h"

/* --- pages of 8K -------------------------------------------------------------------
 *
 * 10, 11   tiles of the tilemap at 0x4000 and 0x7000, its map at 0x6000
 * 18 to 27 Layer 2, 320 x 256, the first ring
 * 28 to 31, 40 to 42 SPO/OGE, and our art in 31
 * 32 to 37 the banks rules, view and ui */
#define PAGE_ART     31
#define PAGE_WORLD   30             /* the world, 512 x 16 cells */
#define PAGE_COPPER  38             /* the list of the copper, and the sound of a frame */
#define PAGE_ORIG    48             /* 4: the original from 0x6000 on */
#define PAGE_MADE    52             /* 6: the pictures as SPO/OGE makes them, row by row */
#define PAGE_PICS    58             /* 6: the same column by column, then the enemy's robots */
#define PAGE_RING_1  18             /* 10 each: the ground, on the screen or for the next one */
#define PAGE_RING_2  64
#define PAGE_LOOKS   74             /* 4: robots before they are cut. 79 has the ship and shots */
#define PAGE_WORK    78
#define PAGE_SAND    80             /* 2: open ground, as it lies in a ring. 82 to 84: packed pictures */

/* NextRegs that z88dk has no name for. */
#define REG_DISPLAY      0x69       /* bit 7: Layer 2 is on */
#define REG_LAYER_2_MODE 0x70       /* 0x10: 320 x 256 */
#define REG_LAYER_2_X9   0x71       /* bit 0: the scroll's bit 8 */

#define BANK_RULES 16
#define BANK_VIEW  17
#define BANK_UI    18
#define FAR(f, bank) sp_far16((sp_far16_fn_t)(f), SP_BANK16(bank))

/* --- the memory of the CPU in play ----------------------------------------------------
 *
 * MMU0  a window on pictures. MMU1 the world. MMU2 and MMU3 bank 5. MMU4 and MMU5 main
 * memory. MMU6 and MMU7 a bank. Who changes MMU2 or MMU3 puts them back; nobody puts
 * MMU0 back. The interrupt uses MMU1 and puts it back. */
#define WINDOW      ((uint8_t *)0)
#define TILE_MAP    ((uint8_t *)0x6000)
#define TILES       ((uint8_t *)0x4000)
#define window(page) ZXN_NEXTREGA(REG_MMU0, page)

void play_in(void);                 /* the memory as above */
void rom_in(void);                  /* the ROM and the system variables, for file calls */

/* --- time: main.c and sys.c -------------------------------------------------------------- */

extern volatile uint8_t ticks;      /* counts frames */
extern uint8_t frame_rate;          /* 50 or 60 */
extern uint8_t pass_frames;         /* the frames of a pass: 10, or 12 at 60 Hz */
extern volatile uint8_t quiet;      /* 1: the interrupt only counts */
/* A mark for the tests: what the frame does now. */
extern volatile uint8_t stage;
#define STAGE(n) (stage = (n))
extern uint16_t late;               /* frames that no picture was ready for */
extern uint16_t lines;              /* video lines in a frame. sound_start() counts them */
uint16_t line_now(void);
uint16_t lines_left(void);          /* of this frame. 0: it is late already */
void frame(void);                   /* waits for the next frame */
void frames(uint8_t n);

/* --- controls: input.c ---------------------------------------------------------------------- */

extern uint8_t key_table[24];       /* 8 times: port, bit, character, as the original has it */
extern uint8_t controls;            /* 1 keys, 2 Kempston, 3 Interface 2 */
void keys_start(void);
void keys_read(void);               /* into `keys` */
uint8_t keys_hit(void);             /* what was not held at the last call */
void keys_off(void);                /* waits until nothing is held */
uint8_t key_any(void);              /* the character of a key that is down, or 0 */
extern uint8_t key_port, key_bit;   /* and where it is */

/* --- sound.c -------------------------------------------------------------------------------- */

void sound_start(void);
void sound_frame(void);             /* the interrupt's part */
void beep(uint8_t n);               /* a tone of the original: 256 half waves */
void sound(uint8_t n);              /* SOUND_* */
void sound_robot(void);             /* a robot starts */
void sound_blast(void);
uint8_t sound_is_blast(void);
void music(uint8_t on);
#define BEEP_MOVE   20
#define BEEP_PART   100
#define BEEP_CHOICE 120
#define BEEP_NO     250

/* --- files.c ------------------------------------------------------------------------------------ */

uint8_t game_save(void);            /* 0 when it is done */
uint8_t game_load(void);

/* --- what the rules asked for: asks.c ------------------------------------------------------------- */

#define SPOTS 32
extern uint16_t spot_x[SPOTS];      /* places where the ground changed */
extern uint8_t spot_y[SPOTS], spots;
extern uint8_t all_changed;         /* 1: draw all of the ground again */
extern uint8_t ground_new;          /* 1: a piece or a thing on it is another one */
extern uint8_t panel_changed;
extern uint8_t blast_now;

/* How a robot moves on the screen: it goes 8 steps from its last cell to its cell. */
typedef struct {
    uint8_t rest;                   /* steps to go */
    uint8_t way;                    /* GO_* */
    uint8_t sum, time;              /* a step each time `sum` goes over `time` frames */
    uint8_t from;                   /* the height of the ground that it leaves */
    uint8_t slot;                   /* its patterns. NO_SLOT: none */
    uint8_t look;                   /* 1: its picture is old */
} walk_t;
#define NO_SLOT 0xFF
extern walk_t walks[ROBOTS];

typedef struct {
    uint8_t rest, sum, time;
    int8_t dx, dy;                  /* the cells it goes in that time */
} fly_t;
extern fly_t flies[SHOTS];
extern fly_t ship_fly;
extern int8_t ship_dz, view_dx;     /* the same for the ship's height, and for the view */

#define FIRES 6
typedef struct { uint16_t x; uint8_t y, z, age; } fire_t;      /* age 0: none */
extern fire_t fires[FIRES];
void fire_add(uint16_t x, uint8_t y, uint8_t z);
void asks_clear(void);

/* --- pictures: load.c makes them, asks.c has the tables -------------------------------------------- */

/* A picture, column by column: the pixel at column c and row r is at at + c * h + r. */
typedef struct {
    uint8_t page;
    uint16_t at;
    uint8_t w, h;
} look_t;

#define LOOKS 51                    /* by the original's numbers */
#define FIRST_PART 22               /* 22 to 41: the parts of robots */
#define PARTS 20
#define LOOK_ENEMY (LOOKS - FIRST_PART)     /* more for a part of the enemy */
extern look_t looks[LOOKS + PARTS];

extern uint8_t part_look[32];       /* the look of a part, by part * 4 + the direction's number */

/* --- the bank of the view ------------------------------------------------------------------------- */

void *view_load(void);              /* once, after the pictures are there */
void *view_open(void);              /* draws all, and shows it */
void *view_close(void);             /* no Layer 2 and no sprites */
void *view_out(void);               /* right after a frame starts: what is ready goes to the hardware */
void *view_make(void);              /* then: the next picture */
void *view_pass(void);              /* the ship moved: it and the view go on */
uint8_t ship_moved(void);
void *view_flash(void);             /* the light of a blast */
extern uint8_t demo;                /* 1: the title, with no ship. The view goes along the world */
extern uint8_t view_left;          /* where the window of the world is: 8, and 48 in the title */

/* --- the bank of the panel, the menus and the title ------------------------------------------------- */

void *ui_start(void);               /* the tilemap and its letters */
void *ui_title(void);               /* returns 1 for a new game, 2 for the saved one */
void *ui_panel(void);               /* the frame and all of the panel */
void *ui_numbers(void);             /* the numbers of the panel */
void *ui_clock(void);
void *radar_make(void);             /* an eighth of the radar, by `slice` */
void *ui_robot(void);               /* the menus of robot `chosen` */
void *ui_build(void);               /* the construction screen */
void *ui_end(void);                 /* the last text, by clock_result */
void *ui_saved(void);
extern uint8_t save_bad;

/* One frame of play. The menus call it too: the world goes on. */
void play_frame(void);

#endif
