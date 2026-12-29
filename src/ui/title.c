/* The title: the name and its menu, over the world, which goes by. The enemy builds
 * robots there already. And the choice of keys. */
#include <string.h>
#include "ui.h"

#define TEXT_NAME     0xC1E6
#define TEXT_START    0xC109
#define TEXT_KEYS     0xC128
#define TEXT_KEMPSTON 0xC13F
#define TEXT_REST     0xC159
#define TEXT_DEFINE   0xC350
#define TEXT_ASK      0xC40F
#define TEXT_YELLOW   0xC42B
#define TEXT_SYMBOL   0xC472
#define TEXT_ENTER    0xC481
#define TEXT_CAPS     0xC48F
#define TEXT_SPACE    0xC4A0

static void menu_say(void)
{
    say(TEXT_START);
    colours = controls == 1 ? P_CYAN : P_YELLOW;
    say(TEXT_KEYS);
    colours = controls == 2 ? P_CYAN : P_YELLOW;
    say(TEXT_KEMPSTON);
    colours = controls == 3 ? P_CYAN : P_YELLOW;
    say(TEXT_REST);
}

static void title_draw(void)
{
    building = 0;
    screen_clear(T_PANEL);
    area(1, 6, 26, 28, T_CLEAR, P_FRAME);
    frame_put(1, 6, 26, 28);
    area(12, 10, 14, 20, T_PANEL, P_FRAME);
    frame_put(12, 10, 14, 20);
    at_row = 1;
    at_col = 4;
    big_new();
    big_clear = 1;
    say(TEXT_NAME);
    at_row = 2;
    at_col = 3;
    menu_say();
}

/* A frame of the world that goes by. */
static uint8_t step, defining;

static void demo_frame(void)
{
    frame();
    FAR(view_out, BANK_VIEW);
    if (++step == pass_frames) {
        step = 0;
        if (++g.view_x == 470) {
            FAR(world_new, BANK_RULES);
            ship_held = 1;
            asks_clear();
        }
        if (ship_moved())
            FAR(view_pass, BANK_VIEW);
        /* the start blinks */
        if (!defining) {
            recolour(13, 11, 13, g.view_x & 3 ? P_YELLOW : P_WHITE);
            recolour(14, 11, 13, g.view_x & 3 ? P_YELLOW : P_WHITE);
        }
    }
    FAR(pass_slice, BANK_RULES);
    clock_result = 0;
    FAR(view_make, BANK_VIEW);
}

/* The original asks for the keys in this order. The numbers are places in its table. */
static const uint16_t ask_text[8] = { 0xC382, 0xC391, 0xC3A0, 0xC3AF, 0xC3BE, 0xC3D0, 0xC3DF, 0xC3EE };
static const uint8_t ask_key[8] = { 4, 5, 6, 7, 3, 0, 1, 2 };

static void define(void)
{
    uint8_t n, k, c;
    uint8_t *to;

    /* the longest line fills the window */
    defining = 1;
    area(1, 6, 26, 28, T_PANEL, P_FRAME);
    at_row = 1;
    at_col = 3;
    say(TEXT_DEFINE);
    memset(key_table, 0, 24);
    while (key_any())
        demo_frame();
    for (n = 0; n != 8; ++n) {
        say(TEXT_ASK);
        say(ask_text[n]);
        say(TEXT_YELLOW);
        for (;;) {
            demo_frame();
            c = key_any();
            for (k = 0; k != 24 && c; k += 3)
                if (key_table[k + 2] == c)
                    c = 0;
            if (c)
                break;
        }
        to = key_table + ask_key[n] * 3;
        to[0] = key_port;
        to[1] = key_bit;
        to[2] = c;
        beep(BEEP_MOVE);
        colours = P_YELLOW;
        if (c == 0x0E)
            say(TEXT_SYMBOL);
        else if (c == 0x0D)
            say(TEXT_ENTER);
        else if (c == 0xE3)
            say(TEXT_CAPS);
        else if (c == ' ')
            say(TEXT_SPACE);
        else
            letter(c);
        while (key_any())
            demo_frame();
    }
    for (n = 40; n; --n)
        demo_frame();
    defining = 0;
}

void *ui_title(void)
{
    uint8_t c, r = 0;

    FAR(world_new, BANK_RULES);
    ship_held = 1;
    demo = 1;
    step = 0;
    view_left = 48;
    asks_clear();
    title_draw();
    FAR(view_open, BANK_VIEW);
    music(1);
    while (key_any())
        demo_frame();
    while (!r) {
        demo_frame();
        c = key_any();
        switch (c) {
        case '0':
            r = 1;
            break;
        case '1':
        case '2':
        case '3':
            if (controls != c - '0') {
                controls = c - '0';
                menu_say();
                beep(BEEP_MOVE);
            }
            break;
        case '4':
            define();
            title_draw();
            break;
        case '5':
            r = 2;
        }
    }
    music(0);
    FAR(view_close, BANK_VIEW);
    demo = ship_held = 0;
    view_left = 8;
    keys_off();
    return (void *)(uint16_t)r;
}
