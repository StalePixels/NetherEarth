/* What the files of the view share. */
#ifndef VIEW_INSIDE_H
#define VIEW_INSIDE_H

#include "game.h"

/* Tables of the original. */
extern uint8_t thing_look[9], thing_up[9];
extern uint8_t faces[16];           /* the number of a direction */

/* Signs, flags and pads are on roofs only. What else is a thing on a cell moves. */
#define ON_ROOF(cell) (((cell) & CELL_PIECE) >= 15)

/* --- places on the screen --------------------------------------------------------------
 *
 * Cell (x, y) of the world is at X = 8x + 4y and Y = 2048 + 8y - 4x: the left column
 * and the bottom row of its picture. */
#define PX(x, y) ((uint16_t)(((x) << 3) + ((uint16_t)(y) << 2)))
#define PY(x, y) ((uint16_t)(2048 + ((uint16_t)(y) << 3) - ((x) << 2)))

/* The window of the screen: 224 x 208 pixels, 8 from the top. */
#define VIEW_W 224
#define VIEW_H 208
#define VIEW_AT 8
extern uint16_t cam_x, cam_y;       /* the X and Y of its top left corner */
#define CAM_X(view) (((view) << 3) + 64)
#define CAM_Y(view) (1924 - ((view) << 2))

/* --- ground.c ------------------------------------------------------------------------------ */

extern uint8_t ring, ring_shown;    /* the ring to draw in, and the one on the screen */
extern uint16_t rect_x, rect_y;     /* a part of the world, in X and Y */
extern uint8_t rect_w, rect_h;
void ground_rect(void);             /* draws it in `ring` */
void ground_all(void);              /* all of the region, and it becomes the shown one */
void ground_step(void);             /* a part of what is to do: edges, changes */
void ground_moved(void);            /* the view went by a column */
void rect_copy(void);               /* from the ring that is not shown to the shown one */
uint16_t ring_x(uint16_t x);        /* X in a ring: 0 to 319 */
void look_draw(const look_t *l, uint16_t x, uint16_t y);    /* in the rect */
#define SPOT_TALL 0x8000            /* in spot_x: a robot stood there, not only ground */
extern uint16_t flat_at[ROBOTS];    /* robots that are in the ground, for want of sprites */

/* --- movers.c --------------------------------------------------------------------------------- */

void movers_start(void);
void movers_make(void);
void movers_out(void);
void movers_off(void);
void movers_new(void);
void movers_again(void);

#endif
