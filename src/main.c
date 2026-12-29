/* The start, and the course of a game. */
#include <stdint.h>
#include <arch/zxn.h>
#include <intrinsic.h>

#include "irq/irq.h"
#include "game.h"

static uint8_t vectors[32 + 31];

static void frame_interrupt(void)
{
    ++ticks;
    if (!quiet)
        sound_frame();
}

/* A pass has 10 slices, and at 50 Hz a frame has one. At 60 Hz two frames of 12 have
 * none, so a pass takes the same time. */
static uint8_t phase;

static void slices_do(void)
{
    static uint8_t gone;
    uint8_t n = ticks - gone;

    gone = ticks;
    /* after a long wait, such as a load, the time does not run on */
    if (n > 4)
        n = 1;
    for (; n; --n) {
        if (pass_frames == FRAMES_A_PASS || (phase != 5 && phase != 11)) {
            if (!slice)
                keys_read();
            FAR(pass_slice, BANK_RULES);
            if (ship_moved())
                FAR(view_pass, BANK_VIEW);
            if (!slice) {
                FAR(ui_clock, BANK_UI);
                if (clock_result)
                    return;
            }
        }
        if (++phase >= pass_frames)
            phase = 0;
    }
}

#define LINES_RADAR 70

void play_frame(void)
{
    frame();
    STAGE(1);
    FAR(view_out, BANK_VIEW);
    STAGE(2);
    slices_do();
    STAGE(3);
    if (blast_now) {
        blast_now = 0;
        sound_blast();
        FAR(view_flash, BANK_VIEW);
    }
    if (panel_changed) {
        panel_changed = 0;
        FAR(ui_numbers, BANK_UI);
    }
    STAGE(5);
    FAR(view_make, BANK_VIEW);
    STAGE(4);
    /* only with time that is left: the next pass makes it again */
    if (lines_left() > LINES_RADAR)
        FAR(radar_make, BANK_UI);
    STAGE(0);
}

/* Pause: it waits for another key, as the original does. */
static void pause(void)
{
    do {
        frame();
        FAR(view_out, BANK_VIEW);
        keys_read();
    } while (!keys || keys & KEY_PAUSE);
}

static void screen_back(void)
{
    asks_clear();
    FAR(ui_panel, BANK_UI);
    FAR(view_open, BANK_VIEW);
}

static void play(void)
{
    screen_back();
    for (;;) {
        if (clock_result) {
            FAR(ui_end, BANK_UI);
            return;
        }
        play_frame();
        if (slice || clock_result)
            continue;
        /* a pass is over: what is the ship on? */
        keys_read();
        if (keys & KEY_PAUSE)
            pause();
        if (keys & KEY_ABORT)
            return;
        if (keys & KEY_SAVE) {
            save_bad = game_save();
            FAR(ui_saved, BANK_UI);
        }
        /* a menu closed in this pass, and the ship has not gone up yet */
        if (g.rise == RISE_AFTER_MENU)
            continue;
        switch ((uint8_t)(uint16_t)FAR(ship_over, BANK_RULES)) {
        case OVER_ROBOT:
            FAR(ui_robot, BANK_UI);
            break;
        case OVER_PAD:
            if (FAR(build_open, BANK_RULES)) {
                FAR(view_close, BANK_VIEW);
                FAR(ui_build, BANK_UI);
                screen_back();
            }
        }
    }
}

int main(void)
{
    intrinsic_di();
    ZXN_NEXTREG(REG_TURBO_MODE, 0x03);      /* 28 MHz */
    sp_far8(boot_run, SPO_PAGE_BOOT);
    if (ZXN_READ_REG(REG_PERIPHERAL_1) & 0x04) {
        frame_rate = 60;
        pass_frames = 12;
    }
    load_group(GROUP_MAIN);
    rom_in();
    FAR(ui_start, BANK_UI);
    FAR(view_load, BANK_VIEW);
    keys_start();
    tables_make();
    sound_start();
    play_in();
    sp_irq_im2_on((void *)(((uint16_t)vectors + 31) & ~31), frame_interrupt);
    for (;;) {
        if ((uint8_t)(uint16_t)FAR(ui_title, BANK_UI) == 2) {
            if (game_load())
                continue;
            ship_held = slice = 0;
        } else
            FAR(world_new, BANK_RULES);
        clock_result = 0;
        play();
        FAR(view_close, BANK_VIEW);
        keys_off();
    }
}
