"""The tape of the original, for the tools."""
import os

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, 'build', 'map', 'items')
FIRST, OFFSET, LENGTH = 0x4000, 376, 48361      # the game's block: address, place in the file

with open(os.path.join(ROOT, 'original', 'NETHEREA.TAP'), 'rb') as _f:
    data = _f.read()


def memory(a, n=1):
    if not FIRST <= a or a + n > FIRST + LENGTH:
        raise SystemExit(f'address {a:#06x} is not on the tape')
    return data[OFFSET + a - FIRST:OFFSET + a - FIRST + n]


def word(a):
    return int.from_bytes(memory(a, 2), 'little')


def picture(n, half=0):
    """Rows from the top: 0 black, 1 white, None what is behind."""
    a = word(0xD6E8 + 4 * n + 2 * half)
    h, w = memory(a, 2)
    b, rows = memory(a + 2, 2 * h * w), []
    for y in range(h):
        row = []
        for x in range(w):
            keep, ink = b[2 * (y * w + x):2 * (y * w + x) + 2]
            row += [1 if ink >> k & 1 else None if keep >> k & 1 else 0 for k in range(7, -1, -1)]
        rows.append(row)
    return rows[::-1]


def text(b):
    """Decodes one text. Returns it and the bytes that it took."""
    out, at = '', 0
    while True:
        c = b[at]
        at += 1
        if c == 0:
            return out, at
        if c == 1:
            out += f'<at {b[at]},{b[at + 1]}>'
            at += 2
        elif c == 2:
            out += f'<colour {b[at]:02x}>'
            at += 1
        elif c == 3:
            out += '/'
        elif c == 4:
            out += f'<size {b[at] >> 4}x{b[at] & 15}>'
            at += 1
        elif 32 <= c < 96:
            out += chr(c)
        else:
            raise SystemExit(f'a text has the code {c:#04x}')
