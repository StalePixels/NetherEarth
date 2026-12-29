/* What the files of the panel and the menus share. */
#ifndef UI_H
#define UI_H

#include "game.h"

/* --- tiles: 0 to 8 are ours (tools/art/own.py), then letters ------------------------------ */

#define T_PANEL    0
#define T_ALONG    1
#define T_DOWN     2
#define T_CORNERS  3                /* top left, top right, bottom left, bottom right */
#define T_RIVET_ALONG 7
#define T_RIVET_DOWN  8
#define T_CLEAR    15               /* the world shows through it */
#define T_LETTERS  16               /* codes 32 to 95, then twice as high: upper and lower halves */
#define T_BIG      336              /* 48 for larger letters */
#define T_RADAR    384              /* 128 */

/* Palettes of the tilemap. */
enum { P_WHITE, P_YELLOW, P_CYAN, P_GREEN, P_MAGENTA, P_ITEM, P_CURSOR, P_CHOSEN, P_RED, P_FRAME, P_RADAR };

void tile_put(uint8_t row, uint8_t col, uint16_t tile, uint8_t colours);
void area(uint8_t row, uint8_t col, uint8_t h, uint8_t w, uint16_t tile, uint8_t colours);
void recolour(uint8_t row, uint8_t col, uint8_t w, uint8_t colours);
void frame_put(uint8_t row, uint8_t col, uint8_t h, uint8_t w);     /* around an area, outside of it */

/* --- text.c --------------------------------------------------------------------------------- *
 *
 * All texts are the original's, by their address. A place in them is a row and a column of
 * its screen. at_row and at_col move the place; a place in the original's panel, from
 * column 22, goes to our panel. */
extern int8_t at_row, at_col;
extern uint8_t building;            /* 1: the places of the construction screen */
extern uint8_t colours;
extern uint8_t big_clear;           /* 1: the world shows between large letters */
void say(uint16_t text);
void place(uint8_t row, uint8_t col);       /* the original's */
void letter(uint8_t c);
void small(void);                   /* the plain size from now on */
void number_2(uint8_t n);           /* two digits, a space for a leading 0 */
void number_2z(uint8_t n);
void number(uint16_t n, uint8_t digits);
void big_new(void);                 /* large letters start again: nothing shows them */

/* --- robot.c: the pictures of the construction screen --- */

void build_picture(void);           /* all eight parts */
void build_robot(void);             /* the new robot, and which parts it has */

/* --- radar.c --- */

void radar_start(void);

/* --- panel.c -------------------------------------------------------------------------------------- */

extern uint8_t menu_is_open;
void panel_clear(void);
void panel_status(void);
void screen_clear(uint16_t tile);

#define PANEL_COL 30

#endif
