/* The saved game: a head, the state, and the world. */
#include <errno.h>
#include <string.h>
#include <arch/zxn.h>
#include <arch/zxn/esxdos.h>

#include "game.h"

static const char save_name[] = "NetherEarth.sav";

typedef struct {
    char mark[4];
    uint16_t size, sum;
} save_t;

static save_t head;

static uint16_t sum_of(const uint8_t *p, uint16_t n, uint16_t sum)
{
    for (; n; --n)
        sum = (sum << 1 | sum >> 15) + *p++;
    return sum;
}

/* The world is in MMU1, where the ROM must be for a call: it goes through MMU0's
 * neighbour in main memory, 256 bytes at a time. */
static uint8_t part[256];

static void world_part(uint8_t n, uint8_t out)
{
    uint8_t *w = (uint8_t *)WORLD_AT + ((uint16_t)n << 8);

    ZXN_NEXTREG(REG_MMU1, PAGE_WORLD);
    if (out)
        memcpy(part, w, 256);
    else
        memcpy(w, part, 256);
    ZXN_NEXTREG(REG_MMU1, 255);
}

static uint16_t sum_all(void)
{
    uint16_t sum;

    ZXN_NEXTREG(REG_MMU1, PAGE_WORLD);
    sum = sum_of((const uint8_t *)WORLD_AT, 8192, sum_of((const uint8_t *)&g, sizeof(g), 1));
    ZXN_NEXTREG(REG_MMU1, 255);
    return sum;
}

uint8_t game_save(void)
{
    uint8_t f, n = 0, bad = 1;

    rom_in();
    memcpy(head.mark, "NES1", 4);
    head.size = sizeof(g);
    head.sum = sum_all();
    errno = 0;
    f = esx_f_open(save_name, ESX_MODE_W | ESX_MODE_OPEN_CREAT_TRUNC);
    if (f != 0xFF && !errno) {
        bad = esx_f_write(f, &head, sizeof(head)) != sizeof(head) || esx_f_write(f, &g, sizeof(g)) != sizeof(g);
        for (; n != 32 && !bad; ++n) {
            world_part(n, 1);
            bad = esx_f_write(f, part, 256) != 256;
        }
        esx_f_close(f);
    }
    play_in();
    return bad;
}

uint8_t game_load(void)
{
    uint8_t f, n = 0, bad = 1;

    rom_in();
    errno = 0;
    f = esx_f_open(save_name, ESX_MODE_R | ESX_MODE_OPEN_EXIST);
    if (f != 0xFF && !errno) {
        bad = esx_f_read(f, &head, sizeof(head)) != sizeof(head) || memcmp(head.mark, "NES1", 4)
            || head.size != sizeof(g) || esx_f_read(f, &g, sizeof(g)) != sizeof(g);
        for (; n != 32 && !bad; ++n) {
            bad = esx_f_read(f, part, 256) != 256;
            world_part(n, 0);
        }
        esx_f_close(f);
        if (!bad)
            bad = sum_all() != head.sum;
    }
    play_in();
    return bad;
}
