#!/usr/bin/env python3
"""Compares what test/next/sound.txt heard with the original.

The music: each note's pitch, start and length, from the lists on the tape. The tone
when a menu opens: 256 half waves of 13 * 100 + 47 T-states."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools', 'map'))
from orig import memory, word  # noqa: E402

RUNS = os.path.join(os.path.dirname(HERE), 'build', 'runs')
bad = 0


def say(what, good):
    global bad
    bad += not good
    print(f'{what}: {"MATCH" if good else "DIFFERENT"}')


def notes(a, frames):
    """(first frame, period, is it on) of a channel."""
    out, t, on, back = [], 0, True, 0
    while t < frames:
        c = memory(a)[0]
        if c >= 9:
            out.append((t, c, on))
            t += memory(a + 1)[0]
            a += 2
        elif c == 1:
            a = word(a + 1)
        elif c == 2:
            back, a = a + 3, word(a + 1)
        elif c == 3:
            a += 3
        elif c == 6:
            a = back
        else:
            on, a = c == 4, a + 1
    return out


events = [tuple(map(int, line.split())) for line in open(os.path.join(RUNS, 'ay.txt'))]
regs, seen = {}, {0: [], 1: []}
for frame, reg, value in events:
    regs[reg] = value
    if reg in (1, 3):
        # a period is written low byte first
        seen[reg >> 1].append((frame, regs.get(reg - 1, 0) | value << 8))
for channel, first in ((0, 0xC678), (1, 0xC702)):
    want, got = notes(first, 4000), seen[channel]
    # the log starts in the middle: find the place
    best = max(range(len(want) - len(got)), key=lambda k: sum(
        abs(w[1] * 122 / 3.5 * 1.75 / 16 - g[1]) < 2.5 for w, g in zip(want[k:], got)))
    part = want[best:best + len(got)]
    off = [abs(w[1] * 122 / 32 - g[1]) / g[1] for w, g in zip(part, got)]
    say(f'channel {channel + 1}: {len(got)} notes, pitch at most {100 * max(off):.2f}% off', max(off) < .006)
    start = [g[0] - got[0][0] - (w[0] - part[0][0]) for w, g in zip(part, got)]
    say(f'channel {channel + 1}: notes start {min(start)} to {max(start)} frames off in {got[-1][0] - got[0][0]}', max(start) - min(start) <= 2)
tone = open(os.path.join(RUNS, 'tone.bin'), 'rb').read()
high = [v > 0xB0 for v in tone]
whole = [k for k in range(len(tone) // 312) if any(high[k * 312:k * 312 + 312])]
if whole:
    k = whole[len(whole) // 2] * 312
    turns = sum(high[k + n] != high[k + n + 1] for n in range(311))
    say(f'the tone turns {turns} times in a frame, {69888 / (13 * 100 + 47):.0f} are right, for {len(whole)} frames', abs(turns - 69888 / 1347) < 4 and 4 <= len(whole) <= 8)
else:
    say('the tone was not heard', False)
sys.exit(bad != 0)
