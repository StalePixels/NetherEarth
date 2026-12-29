/* Memory and time, for all banks. */
#include <stdint.h>
#include <arch/zxn.h>
#include <intrinsic.h>

#include "game.h"

volatile uint8_t ticks, stage, quiet = 1;
uint8_t frame_rate = 50, pass_frames = FRAMES_A_PASS;
uint16_t late;

void play_in(void)
{
    ZXN_NEXTREG(REG_MMU1, PAGE_WORLD);
    ZXN_NEXTREG(REG_MMU2, 10);
    ZXN_NEXTREG(REG_MMU3, 11);
    quiet = 0;
}

void rom_in(void)
{
    quiet = 1;
    ZXN_NEXTREG(REG_MMU0, 255);
    ZXN_NEXTREG(REG_MMU1, 255);
    ZXN_NEXTREG(REG_MMU2, 10);
    ZXN_NEXTREG(REG_MMU3, 11);
}

uint8_t orig(uint16_t address)
{
    address -= 0x6000;
    window(PAGE_ORIG + (uint8_t)(address >> 8 >> 5));
    return WINDOW[address & 0x1FFF];
}

/* --- time --------------------------------------------------------------------------- */

uint16_t lines = 312;
static uint16_t begin;              /* the line in which the frame of the program began */
static uint8_t begun;

uint16_t line_now(void)
{
    uint8_t high, low;

    /* the two bytes can change between two reads */
    do {
        high = ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_H);
        low = ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_L);
    } while (high != ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_H));
    return (uint16_t)(high & 1) << 8 | low;
}

/* The lines that are left of this frame. */
uint16_t lines_left(void)
{
    uint16_t n;

    if (ticks != begun)
        return 0;
    n = line_now() - begin;
    if ((int16_t)n < 0)
        n += lines;
    return n > lines ? 0 : lines - n;
}

void frame(void)
{
    static uint8_t last;
    uint8_t n = ticks;

    if (n != last)
        ++late;
    while (n == ticks)
        intrinsic_halt();
    last = begun = ticks;
    begin = line_now();
}

void frames(uint8_t n)
{
    while (n--)
        frame();
}
