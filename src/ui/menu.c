/* The menus of a robot. The world goes on while they are open. */
#include "ui.h"

#define TEXT_MENU     0xA738
#define TEXT_STRENGTH 0xA820
#define TEXT_ORDERS   0xA977
#define TEXT_ADVANCE  0xAA1F
#define TEXT_RETREAT  0xAA32
#define TEXT_DISTANCE 0xAA43
#define TEXT_DESTROY  0xAAD8
#define TEXT_CAPTURE  0xAB54
#define TEXT_COMBAT   0xAC06
#define TEXT_SHORT    0xA848        /* 27 bytes for each order */

#define HERE (g.robots + chosen)

static void strength_say(void)
{
    say(TEXT_STRENGTH);
    number(HERE->strength > 0 ? HERE->strength : 0, 3);
    letter('%');
}

/* A frame of play, with the menu open. 0 when the robot or the game is gone. */
static uint8_t menu_frame(void)
{
    play_frame();
    if (!slice)
        strength_say();
    return HERE->at && !clock_result;
}

static void item_mark(uint8_t top, uint8_t n, uint8_t p)
{
    top += n * 3 + 1;
    recolour(top, PANEL_COL + 1, 8, p);
    recolour(top + 1, PANEL_COL + 1, 8, p);
}

/* The player takes one of `count` items; the first is at row `top` of the original's
 * screen, and each has 3 rows. Returns 1 to count, or 0 when the robot is gone. */
static uint8_t item_take(uint8_t top, uint8_t count, uint8_t now)
{
    uint8_t hit, wait = 0;

    keys_off();
    --now;
    item_mark(top, now, P_CURSOR);
    for (;;) {
        if (!menu_frame())
            return 0;
        hit = keys_hit();
        if (hit & KEY_FIRE)
            break;
        /* a key that stays down goes on, once in a pass */
        if (hit & (GO_UP | GO_DOWN))
            wait = 0;
        else if (++wait > 2 * FRAMES_A_PASS) {
            wait = FRAMES_A_PASS;
            hit = keys;
        }
        if (hit & GO_UP && now)
            hit = now - 1;
        else if (hit & GO_DOWN && now + 1 < count)
            hit = now + 1;
        else
            continue;
        item_mark(top, now, P_ITEM);
        now = hit;
        item_mark(top, now, P_CURSOR);
        beep(BEEP_MOVE);
    }
    item_mark(top, now, P_CHOSEN);
    beep(BEEP_PART);
    return now + 1;
}

static void menu_new(uint16_t text)
{
    panel_clear();
    say(text);
    strength_say();
}

/* The player drives the robot until fire. 0 when it is gone. */
static uint8_t drive(void)
{
    keys_off();
    FAR(drive_on, BANK_RULES);
    do
        if (!menu_frame())
            return 0;
    while (!(keys_hit() & KEY_FIRE));
    FAR(drive_off, BANK_RULES);
    beep(BEEP_CHOICE);
    return 1;
}

static uint8_t miles_take(void)
{
    uint8_t n = 0, wait = 0, hit, k;

    keys_off();
    for (;;) {
        place(13, 23);
        colours = P_YELLOW;
        number_2(n);
        if (!menu_frame())
            return 0;
        hit = keys_hit();
        if (hit & KEY_FIRE)
            break;
        if (hit)
            wait = 0;
        else if (++wait > 2 * FRAMES_A_PASS) {
            wait = FRAMES_A_PASS;
            hit = keys;
        }
        k = n;
        if (hit & GO_UP)
            k += 5;
        else if (hit & GO_DOWN)
            k -= 5;
        if (k == n || k > 50)
            continue;
        n = k;
        beep(BEEP_MOVE);
    }
    new_miles = n;
    return 1;
}

/* Returns 0 when the robot is gone. */
static uint8_t orders(void)
{
    uint8_t n;

    menu_new(TEXT_ORDERS);
    n = item_take(4 + 3, 5, 1);
    if (!n)
        return 0;
    switch (n) {
    case 1:
        new_order = ORDER_STOP;
        break;
    case 2:
    case 3:
        panel_clear();
        say(n == 2 ? TEXT_ADVANCE : TEXT_RETREAT);
        say(TEXT_DISTANCE);
        strength_say();
        new_order = n - 1;
        if (!miles_take())
            return 0;
        break;
    default:
        new_order = n == 4 ? ORDER_ROBOTS - 1 : ORDER_TAKE_NEUTRAL - 1;
        menu_new(n == 4 ? TEXT_DESTROY : TEXT_CAPTURE);
        n = item_take(9 + 3, 3, 1);
        if (!n)
            return 0;
        new_order += n;
    }
    FAR(order_give, BANK_RULES);
    beep(BEEP_CHOICE);
    return 1;
}

static uint8_t combat(void)
{
    uint8_t n = 6;

    menu_new(TEXT_COMBAT);
    for (;;) {
        n = item_take(1 + 3, 6, n);
        if (!n)
            return 0;
        if (n == 6)
            return 1;
        if (n == 5) {
            if (!drive())
                return 0;
        } else {
            weapon = n;
            switch ((uint8_t)(uint16_t)FAR(weapon_fire, BANK_RULES)) {
            case 0:
                beep(BEEP_NO);
                break;
            case 2:
                return 0;
            }
        }
        item_mark(1 + 3, n - 1, P_ITEM);
    }
}

void *ui_robot(void)
{
    uint8_t n = 4, k;

    FAR(menu_open, BANK_RULES);
    menu_is_open = 1;
    beep(BEEP_PART);
    for (;;) {
        menu_new(TEXT_MENU);
        /* what it does now */
        colours = P_CYAN;
        k = HERE->order;
        place(18, 23);
        say(TEXT_SHORT + 27 * k);
        if (k == ORDER_ADVANCE || k == ORDER_RETREAT) {
            place(19, 25);
            number_2(HERE->target >> 1);
        }
        n = item_take(1 + 3, 4, n);
        if (n == 1)
            n = drive();
        else if (n == 2)
            n = orders() ? 2 : 0;
        else if (n == 3)
            n = combat() ? 3 : 0;
        else
            break;
        if (!n)
            break;
    }
    FAR(menu_close, BANK_RULES);
    menu_is_open = 0;
    panel_status();
    keys_off();
    return 0;
}
