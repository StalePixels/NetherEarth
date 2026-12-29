/* The controls: eight keys of the player's choice, and a joystick beside them. */
#include <stdint.h>
#include <string.h>
#include <z80.h>
#include "game.h"

/* In the order of the original's table: pause, abort, save, fire, up, down, left,
 * right. That is bit 7 to bit 0 of `keys`. */
uint8_t key_table[24];
uint8_t controls = 1;
uint8_t key_port, key_bit;

static uint8_t held;

/* The original's own keys, from its table. */
void keys_start(void)
{
    uint8_t n;

    for (n = 0; n != 24; ++n)
        key_table[n] = orig(0xD3CC + n);
}

static uint8_t half_row(uint8_t port)
{
    return ~z80_inp((uint16_t)port << 8 | 0xFE) & 31;
}

void keys_read(void)
{
    const uint8_t *k = key_table;
    uint8_t n, v = 0, a;

    for (n = 8; n; --n, k += 3) {
        v <<= 1;
        if (half_row(k[0]) & k[1])
            v |= 1;
    }
    if (controls == 2)
        v |= z80_inp(0x001F) & 31;          /* right, left, down, up, fire */
    else if (controls == 3) {
        a = half_row(0xEF);                 /* 6 left, 7 right, 8 down, 9 up, 0 fire */
        if (a & 1)
            v |= KEY_FIRE;
        if (a & 2)
            v |= GO_UP;
        if (a & 4)
            v |= GO_DOWN;
        if (a & 8)
            v |= GO_RIGHT;
        if (a & 16)
            v |= GO_LEFT;
    }
    keys = v;
}

uint8_t keys_hit(void)
{
    uint8_t v;

    keys_read();
    v = keys & ~held;
    held = keys;
    return v;
}

void keys_off(void)
{
    do {
        frame();
        keys_read();
    } while (keys);
    held = 0;
}

/* Characters as the ROM names them: 0xE3 caps shift, 0x0E symbol shift, 0x0D enter. */
uint8_t key_any(void)
{
    static const char rows[41] = "\xE3ZXCV" "ASDFG" "QWERT" "12345" "09876" "POIUY" "\x0DLKJH" " \x0EMNB";
    uint8_t row, bit, a, port = 0xFE;

    for (row = 0; row != 8; ++row, port = port << 1 | 1) {
        a = half_row(port);
        for (bit = 0; bit != 5; ++bit)
            if (a & (uint8_t)(1 << bit)) {
                key_port = port;
                key_bit = 1 << bit;
                return rows[row * 5 + bit];
            }
    }
    return 0;
}
