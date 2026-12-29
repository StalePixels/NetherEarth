/* What the files of the bank share. */
#ifndef RULES_INSIDE_H
#define RULES_INSIDE_H

/* world.c */
void piece_put(uint16_t at, uint8_t piece);
void rubble_put(uint16_t at);
void building_wreck(uint8_t n);
void clock_step(void);

/* ship.c */
void ship_step(void);

/* robot.c */
void robot_step(uint8_t n);
void robot_place(robot_t *r);
uint8_t shot_free(uint8_t n);
void shot_fire(uint8_t n, robot_t *r, uint8_t kind);
void shot_step(uint8_t n);

/* order.c: where a robot goes. All work on `me` */
extern robot_t *me;
extern uint8_t ways;                /* the free ones */
uint8_t way_decide(void);
uint8_t way_random(uint8_t from);
uint8_t building_find(uint8_t order);
void enemy_think(void);
void blast(robot_t *r);
uint8_t parts_high(uint8_t parts);

#endif
