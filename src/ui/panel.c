/* The panel at the right: the clock, what both sides have, the goods of the player. */
#include "ui.h"

uint8_t menu_is_open;

#define TEXT_TOP     0xD1C5
#define TEXT_STATUS  0xD1EB
#define TEXT_NUMBERS 0xD29B
#define TEXT_WON     0xAEB7
#define TEXT_LOST    0xAE7C
#define TEXT_CLOCK   0xAD88

void screen_clear(uint16_t tile)
{
    area(0, 0, 32, 40, tile, P_FRAME);
}

void panel_clear(void)
{
    small();
    area(3, PANEL_COL, 23, 10, T_PANEL, P_FRAME);
}

static void counts_say(uint8_t col, const uint8_t *n)
{
    uint8_t k;

    colours = P_WHITE;
    for (k = 0; k != GOODS; ++k) {
        place(6 + k, col);
        letter('0' + (n[k] > 9 ? 9 : n[k]));
    }
}

void *ui_numbers(void)
{
    uint8_t k;

    if (menu_is_open)
        return 0;
    say(TEXT_NUMBERS);
    for (k = 0; k != GOODS; ++k) {
        place(17 + k, 30);
        number_2(g.goods[k]);
    }
    counts_say(22, g.enemies);
    counts_say(31, g.humans);
    place(13, 22);
    number_2z(g.enemy_robots);
    place(13, 30);
    number_2z(g.human_robots);
    return 0;
}

void panel_status(void)
{
    panel_clear();
    say(TEXT_STATUS);
    ui_numbers();
}

void *ui_clock(void)
{
    say(TEXT_CLOCK);
    place(0, 27);
    number(g.day, 5);
    place(1, 27);
    number_2z(g.hour);
    letter('.');
    number_2z(g.minute);
    return 0;
}

/* All of the screen of the game, but the world. */
void *ui_panel(void)
{
    uint8_t r, c;

    building = menu_is_open = 0;
    view_left = 8;
    screen_clear(T_PANEL);
    area(1, 1, 26, 28, T_CLEAR, P_FRAME);
    frame_put(1, 1, 26, 28);
    for (c = 4; c < 28; c += 6) {
        tile_put(0, c, T_RIVET_ALONG, P_FRAME);
        tile_put(27, c, T_RIVET_ALONG, P_FRAME);
    }
    for (r = 4; r < 27; r += 6) {
        tile_put(r, 0, T_RIVET_DOWN, P_FRAME);
        tile_put(r, 29, T_RIVET_DOWN, P_FRAME);
    }
    /* the word at the left of the radar */
    at_row = 7;
    at_col = 1;
    area(1, PANEL_COL, 2, 10, T_PANEL, P_RED);
    say(TEXT_TOP);
    for (r = 0; r != 4; ++r)
        for (c = 0; c != 32; ++c)
            tile_put(28 + r, 8 + c, T_RADAR + (r << 5) + c, P_RADAR);
    panel_status();
    ui_clock();
    return 0;
}

/* The last text, over the lower part of the world. */
void *ui_end(void)
{
    uint8_t n;

    menu_is_open = 0;
    panel_status();
    at_row = 0;
    at_col = 4;
    area(21, 3, 4, 24, T_PANEL, P_FRAME);
    frame_put(21, 3, 4, 24);
    say(clock_result == OVER_WON ? TEXT_WON : TEXT_LOST);
    for (n = 100; n; --n) {
        frame();
        FAR(view_out, BANK_VIEW);
        FAR(view_make, BANK_VIEW);
    }
    keys_off();
    while (!keys) {
        frame();
        keys_read();
    }
    return 0;
}

static void own_word(const char *s)
{
    colours = P_CHOSEN;
    while (*s)
        letter(*s++);
}

/* After a save. The place is the lower edge of the frame. */
void *ui_saved(void)
{
    at_row = 5;
    at_col = 10;
    place(22, 0);
    own_word(save_bad ? "NOT SAVED" : "  SAVED  ");
    beep(save_bad ? BEEP_NO : BEEP_CHOICE);
    frames(50);
    area(27, 1, 1, 28, T_ALONG, P_FRAME);
    keys_off();
    return 0;
}
