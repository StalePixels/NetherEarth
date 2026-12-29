/* The construction screen. The world stands still behind it. */
#include "ui.h"

#define TEXT_BUILD 0xC8BE

static uint8_t at_col3, at_part;    /* 0 exit, 1 start, 2 the parts. A part: 0 bipod, 7 electronics */

static void mark(uint8_t p)
{
    if (at_col3 == 2)
        recolour(29 - (at_part << 2), 29, 11, p);
    else {
        recolour(26, 7 + at_col3 * 5, 5, p);
        recolour(27, 7 + at_col3 * 5, 5, p);
    }
}

static void goods_say(void)
{
    uint8_t n;
    uint16_t sum = 0;

    colours = P_GREEN;
    for (n = 0; n != GOODS; ++n) {
        place(n ? 10 + n : 9, 13);
        number_2(stock[n]);
        sum += stock[n];
    }
    place(18, 12);
    number(sum, 3);
}

void *ui_build(void)
{
    uint8_t hit, wait = 0, col, part;

    menu_is_open = 1;
    beep(BEEP_PART);
    build_picture();
    screen_clear(T_CLEAR);
    building = 1;
    big_new();
    big_clear = 1;
    say(TEXT_BUILD);
    goods_say();
    build_robot();
    at_col3 = 2;
    at_part = 0;
    mark(P_YELLOW);
    keys_off();
    for (;;) {
        frame();
        hit = keys_hit();
        if (hit & KEY_FIRE) {
            if (at_col3 == 2) {
                chosen = at_part;
                beep(FAR(build_part, BANK_RULES) ? BEEP_PART : BEEP_CHOICE);
                goods_say();
                build_robot();
            } else if (!at_col3) {
                FAR(build_close, BANK_RULES);
                beep(200);
                break;
            } else if (FAR(build_start, BANK_RULES)) {
                sound_robot();
                break;
            } else
                beep(BEEP_NO);
            continue;
        }
        if (hit)
            wait = 0;
        else if (++wait > 20) {
            wait = 12;
            hit = keys;
        }
        col = at_col3;
        part = at_part;
        if (hit & GO_RIGHT && col < 2)
            ++col;
        else if (hit & GO_LEFT && col)
            --col;
        else if (col == 2) {
            if (hit & GO_UP && part < 7)
                ++part;
            else if (hit & GO_DOWN && part)
                --part;
        }
        if (col == at_col3 && part == at_part)
            continue;
        mark(P_CYAN);
        at_col3 = col;
        at_part = part;
        mark(P_YELLOW);
        beep(BEEP_MOVE);
    }
    frames(12);
    building = menu_is_open = 0;
    keys_off();
    return 0;
}
