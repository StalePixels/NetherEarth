/* The beeper of the original, on the DAC, and its music on the AY.
 *
 * The original stops for most sounds. Here the interrupt works out when the speaker
 * changes and makes a level of that for each video line. The copper writes one level
 * to the DAC on each line, so the game and its pictures go on.
 *
 * All times are T-states of a 48K Spectrum. */
#include <stdint.h>
#include <arch/zxn.h>
#include <z80.h>

#include "copper/copper.h"
#include "irq/irq.h"
#include "game.h"

#define DAC_REG    0x2D         /* DACs A and D */
#define LINE_T     224          /* T-states in a line */
#define LINES_MAX  320
#define AHEAD      8            /* lines from the beam to the first new level */
#define REST       0x7FFF       /* a long time with no change */

/* --- what plays ------------------------------------------------------------------- */

enum { IDLE, TONES, SHOT, CRACKLE, BLAST };
static volatile uint8_t kind;
static uint16_t half;           /* a half wave of a tone */
static uint8_t halves;          /* how many are left: 0 is 256 */
static uint8_t tone, last_tone; /* SOUND of a robot that starts: down to last_tone by 5 */
static uint8_t age;             /* a shot: 1 to 127. A crackle: frames to go. A blast: its round */
static uint8_t burst;           /* noise: bits to go in this frame, or in this round */
static uint16_t at;             /* and the place in the noise */
static uint16_t bit_time;

#define NOISE_BITS 400
static uint8_t noise[NOISE_BITS / 8];       /* bit 4 of the first bytes of the ROM */

static uint8_t volts;           /* 1: the speaker is on */
static uint16_t edge;           /* T-states to the next change */
static uint8_t silent = 2;      /* frames of silence that the copper has: 2 is enough */

/* The copper's list: for each line a wait, and a move to the DAC with the
 * level in the last of its 4 bytes. It is in PAGE_COPPER, in MMU1. */
#define LIST ((uint8_t *)0x2000)
#define made ((uint8_t *)0x3000)    /* the levels of a frame, behind it */
static uint8_t whole = 0x80;    /* the level of a line in which nothing changes */

/* --- the AY ------------------------------------------------------------------------- */

static void ay(uint8_t reg, uint8_t v)
{
    z80_outp(0xFFFD, reg);
    z80_outp(0xBFFD, v);
}

/* The music: two channels and a drum. docs/map.md has the format. */
typedef struct {
    uint16_t at, back;          /* addresses of the original */
    uint8_t wait, on, loud;
} channel_t;

static channel_t channels[2];
static uint16_t drum_at;
static uint8_t drum_wait, drum_left, drum_pitch;
static volatile uint8_t playing;

static uint16_t orig_word(uint16_t a)
{
    return orig(a) | (uint16_t)orig(a + 1) << 8;
}

static void drum_next(void)
{
    uint8_t c;

    for (;;) {
        c = orig(drum_at++);
        if (c != 1)
            break;
        drum_at = orig_word(drum_at);
    }
    drum_wait = c;
    c = orig(drum_at++);
    drum_pitch = 0;
    if (c == 2) {
        drum_pitch = orig(drum_at++);
        drum_left = 4;
    } else
        drum_left = c ? 3 : 1;
}

static void channel_step(uint8_t n)
{
    channel_t *c = channels + n;
    uint16_t period;
    uint8_t v;

    if (--c->wait) {
        if (c->loud > 9)
            --c->loud;
        ay(8 + n, c->on ? c->loud : 0);
        return;
    }
    for (;;) {
        v = orig(c->at);
        if (v >= 9)
            break;
        ++c->at;
        switch (v) {
        case 1:
            c->at = orig_word(c->at);
            break;
        case 2:
            c->back = c->at + 2;
            c->at = orig_word(c->at);
            break;
        case 3:
            drum_at = orig_word(c->at);
            c->at += 2;
            break;
        case 4:
            c->on = 1;
            break;
        case 5:
            c->on = 0;
            break;
        case 6:
            c->at = c->back;
        }
    }
    /* a period of 122 T-states for each 1: 3.8125 steps of the AY */
    period = (uint16_t)v * 61 >> 4;
    c->wait = orig(c->at + 1);
    c->at += 2;
    c->loud = 14;
    ay(n << 1, (uint8_t)period);
    ay((n << 1) + 1, period >> 8);
    ay(8 + n, c->on ? c->loud : 0);
}

static void music_frame(void)
{
    static uint8_t skip;
    uint8_t page = ZXN_READ_REG(REG_MMU0);

    /* 50 times a second, at 60 Hz too */
    if (frame_rate == 60 && ++skip == 6) {
        skip = 0;
        return;
    }
    if (!--drum_wait)
        drum_next();
    if (drum_left) {
        --drum_left;
        ay(6, drum_pitch ? 20 : 4);
        ay(4, (uint8_t)(drum_pitch << 3));
        ay(5, (drum_pitch >> 5) + 4 - drum_left);
        ay(7, drum_pitch ? 0x38 : 0x1C);
        ay(10, 10 + drum_left);
    } else
        ay(10, 0);
    channel_step(0);
    channel_step(1);
    ZXN_NEXTREGA(REG_MMU0, page);
}

void music(uint8_t on)
{
    uint8_t n;

    playing = 0;
    for (n = 8; n != 11; ++n)
        ay(n, 0);
    ay(7, 0x3F);
    if (!on)
        return;
    channels[0].at = 0xC678;
    channels[1].at = 0xC702;
    for (n = 0; n != 2; ++n) {
        channels[n].wait = 1;
        channels[n].on = 1;
    }
    drum_at = 0xC665;
    drum_wait = 1;
    drum_left = 0;
    ay(7, 0x3C);
    playing = 1;
}

/* --- the interrupt ------------------------------------------------------------------- */

static void rest(void)
{
    volts = 0;
    edge = REST;
}

static void next_bit(void)
{
    volts = noise[at >> 3] >> ((uint8_t)at & 7) & 1;
    ++at;
    edge = bit_time;
}

/* A round of a blast: fewer bits than in the last one, and each of them longer. */
static void next_round(void)
{
    if (age == 61) {
        kind = IDLE;
        rest();
        return;
    }
    burst = 244 - (age << 2);
    bit_time = 74 + 72 * age;
    at = 0x90;
    ++age;
}

static void next_edge(void)
{
    switch (kind) {
    case TONES:
        if (!--halves) {
            if (tone <= last_tone) {
                kind = IDLE;
                break;
            }
            tone -= 5;
            half = 13 * tone + 47;
        }
        volts ^= 1;
        edge = half;
        return;
    case SHOT:
        if (!burst)
            break;
        --burst;
        next_bit();
        return;
    case CRACKLE:
        if (!burst)
            break;
        --burst;
        at = (at * 5 + 77) % NOISE_BITS;
        next_bit();
        return;
    case BLAST:
        if (!burst)
            next_round();
        if (kind == BLAST) {
            --burst;
            next_bit();
        }
        return;
    }
    rest();
}

static uint8_t *make_to;
static uint16_t make_count;

/* A line in which the speaker changes. */
static uint8_t line_split(void)
{
    uint8_t room = LINE_T, on = 0;

    while (edge <= room) {
        if (volts)
            on += (uint8_t)edge;
        room -= (uint8_t)edge;
        next_edge();
    }
    edge -= room;
    if (volts)
        on += room;
    whole = volts ? 0x80 + LINE_T / 2 : 0x80;
    return 0x80 + (on >> 1);    /* 0x80 is silence */
}

/* The levels of make_count lines, to make_to. */
static void levels_make(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld bc,(_make_count)
    ld de,(_make_to)
    ld hl,(_edge)
levels_line:
    ld a,LINE_T
    inc h
    dec h
    jr nz,levels_whole
    cp l
    jr nc,levels_split
levels_whole:
    neg
    add a,l
    ld l,a
    jr c,levels_store
    dec h
levels_store:
    ld a,(_whole)
levels_next:
    ld (de),a
    inc de
    dec bc
    ld a,b
    or c
    jr nz,levels_line
    ld (_edge),hl
    ld (_make_to),de
    ret
levels_split:
    ld (_edge),hl
    push bc
    push de
    call _line_split
    ld a,l
    pop de
    pop bc
    ld hl,(_edge)
    jr levels_next
__endasm;
}
/* The same in C:
static void levels_make(void)
{
    for (; make_count; --make_count, ++make_to)
        if (edge > LINE_T) {
            edge -= LINE_T;
            *make_to = whole;
        } else
            *make_to = line_split();
}
 */

static uint8_t *send_to;
static uint16_t send_count;

/* Puts send_count levels from `from` in the list at send_to, and sends these
 * lines of it to the copper, from the place that is set. */
static void levels_send(const uint8_t *from) __naked __z88dk_fastcall __preserves_regs(iyl,iyh)
{
    (void)from;
__asm
    ld bc,0x243B
    ld a,0x60                 ; the copper data, with a step after each byte
    out (c),a
    inc b
    ld de,(_send_count)
    ld a,d
    or e
    ret z
    push de
    ld de,(_send_to)
    ex (sp),hl                ; hl: the count, then the source on the stack
    ex de,hl                  ; de: the count, hl: the list
levels_out:
    ex (sp),hl
    ld a,(hl)
    inc hl
    ex (sp),hl
    outinb
    outinb
    outinb
    ld (hl),a
    outinb
    dec de
    ld a,d
    or e
    jr nz,levels_out
    pop hl
    ret
__endasm;
}
/* The same in C:
static void levels_send(const uint8_t *from)
{
    uint16_t n;
    uint8_t i;

    for (n = send_count; n; --n) {
        send_to[3] = *from++;
        for (i = 4; i; --i)
            ZXN_NEXTREGA(REG_COPPER_DATA, *send_to++);
    }
}
 */

static void send_from(uint16_t line, uint16_t n, const uint8_t *from)
{
    uint16_t at = line << 2;

    ZXN_NEXTREGA(REG_COPPER_CONTROL_H, 0xC0 | (uint8_t)(at >> 8));
    ZXN_NEXTREGA(REG_COPPER_CONTROL_L, (uint8_t)at);
    send_to = LIST + at;
    send_count = n;
    levels_send(from);
}

/* The noises start again in each frame, as the original's interrupt made them. */
static void burst_start(void)
{
    if (kind == SHOT) {
        burst = 500 / (age + 2) + 1;
        bit_time = 13 * (age + 2) + 50;
        at = 0;
        if (++age == 128)
            kind = IDLE;
    } else {
        if (!age--) {
            kind = IDLE;
            return;
        }
        burst = 30;
        bit_time = 260;
        at += ticks;
    }
    edge = 1;
}

/* The noises of a frame are short, and silence is in the list already. So they start at
 * the same line in each frame, and only their lines go to the copper. */
static uint16_t start_line, last_count;

void sound_frame(void)
{
    uint16_t line, count;
    uint8_t slot1, was = kind;

    if (playing)
        music_frame();
    if (kind == SHOT || kind == CRACKLE)
        burst_start();
    if (kind == IDLE) {
        if (silent == 2)
            return;
        ++silent;
        rest();
        whole = 0x80;
    } else
        silent = 0;
    slot1 = ZXN_READ_REG(REG_MMU1);
    ZXN_NEXTREG(REG_MMU1, PAGE_COPPER);
    line = line_now();
    count = lines;
    if (was == SHOT || was == CRACKLE) {
        if ((uint16_t)(start_line - line - 2) < 30) {
            count = (uint16_t)((uint32_t)burst * bit_time / LINE_T) + 4;
            if (count < last_count) {
                /* over the end of the longer one before */
                line = count;
                count = last_count;
                last_count = line;
            } else
                last_count = count;
            line = start_line;
        } else {
            line += 12;
            start_line = line;
            last_count = lines;
        }
    } else {
        line += AHEAD;
        last_count = lines;
    }
    if (count > lines)
        count = lines;
    make_to = made;
    make_count = count;
    levels_make();
    if (line >= lines)
        line = 0;
    if (line + count > lines) {
        send_from(line, lines - line, made);
        send_from(0, count - (lines - line), made + (lines - line));
    } else
        send_from(line, count, made);
    ZXN_NEXTREGA(REG_MMU1, slot1);
}

void sound_start(void)
{
    uint16_t *pair = (uint16_t *)LIST;
    uint16_t n, last = 0;
    uint8_t bit;

    sp_scanline_wait(1);
    for (;;) {
        n = line_now();
        if (n < last)
            break;
        last = n;
    }
    lines = last + 1;
    if (lines > LINES_MAX)
        lines = LINES_MAX;
    ZXN_WRITE_REG(REG_PERIPHERAL_3, ZXN_READ_REG(REG_PERIPHERAL_3) | 0x08);
    sp_copper_mode(SP_COPPER_STOP);
    ZXN_NEXTREG(REG_MMU1, PAGE_COPPER);
    for (n = 0; n != lines; ++n, pair += 2) {
        pair[0] = SP_COPPER_WAIT(n, 0);
        pair[1] = SP_COPPER_MOVE(DAC_REG, 0x80);
    }
    sp_copper_load(0, (uint16_t *)LIST, lines << 1);
    n = SP_COPPER_HALT;
    sp_copper_load(lines << 1, &n, 1);
    ZXN_NEXTREG(REG_MMU1, PAGE_WORLD);
    /* the noise of the original is the ROM itself */
    ZXN_NEXTREG(REG_MMU0, 255);
    for (n = 0; n != NOISE_BITS; ++n) {
        bit = 1 << ((uint8_t)n & 7);
        if (*(volatile uint8_t *)n & 0x10)
            noise[n >> 3] |= bit;
    }
    edge = 0x7FFF;
    ay(7, 0x3F);
    sp_copper_mode(SP_COPPER_FRAME);
}

/* --- the sounds ------------------------------------------------------------------------ */

static void tones(uint8_t from, uint8_t to)
{
    kind = IDLE;
    tone = from;
    last_tone = to;
    half = 13 * from + 47;
    halves = 0;
    edge = 1;
    kind = TONES;
}

void beep(uint8_t n)
{
    tones(n, n);
}

void sound_robot(void)
{
    tones(80, 20);
}

void sound(uint8_t n)
{
    static const uint8_t long_[5] = { 0, 1, 4, 6, 56 };

    if (kind == BLAST)
        return;
    kind = IDLE;
    age = long_[n];
    kind = n == SOUND_SHOT ? SHOT : CRACKLE;
}

void sound_blast(void)
{
    kind = IDLE;
    age = burst = 0;
    edge = 1;
    kind = BLAST;
}

uint8_t sound_is_blast(void)
{
    return kind == BLAST;
}
