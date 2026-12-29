"""The colours of the game: one palette of 256 for Layer 2 and for the sprites.

0 to 127    the ground: 16 ramps of 8, from dark to light
128 to 143  the player's robots. 144 to 159: the enemy's, with the same meanings
160 to 175  the ship. 176 to 191: shots. 192 to 207: fire
227         transparent
Things on sprites have 4 bits a pixel, so index 3 of each 16 is the transparent one.
"""
TRANSPARENT = 227
COLOURS = [(0, 0, 0)] * 256
RAMPS = {}

_RAMPS = [
    ('void', '000 000 001 001 101 112 112 223'),
    ('sand', '321 431 532 542 642 643 753 764'),
    ('rock', '101 211 312 322 433 543 654 765'),
    ('steel', '001 112 223 334 445 556 667 777'),
    ('roof', '002 013 124 135 246 356 467 677'),
    ('rust', '100 210 310 421 531 642 753 765'),
    ('green', '010 021 031 142 253 364 475 677'),
    ('gold', '210 320 430 540 650 761 773 776'),
    ('red', '100 200 300 411 511 622 743 765'),
    ('cyan', '012 023 034 145 256 367 577 777'),
    ('water', '013 013 024 025 136 247 467 777'),
    ('stone', '111 211 322 332 443 554 665 776'),
    ('wall', '112 222 333 443 554 665 776 777'),
    ('plan', '001 002 013 113 224 335 446 667'),
]
for _i, (_name, _c) in enumerate(_RAMPS):
    RAMPS[_name] = 8 * _i
    for _k, _v in enumerate(_c.split()):
        COLOURS[8 * _i + _k] = tuple(int(x) for x in _v)

# outline, dark, less dark, -, body from dark to light (6), grey (3), orange, yellow, lamp
_BODY = '000 012 113 - 024 135 246 357 567 777 222 444 666 740 761 711'
_ENEMY = '000 200 301 - 401 511 611 722 743 765 222 444 666 740 571 517'
_SHIP = '000 321 212 - 333 444 555 666 777 410 520 730 751 034 156 577'
_SHOT = '000 012 034 - 056 267 577 777 222 444 666 300 610 740 761 777'
_FIRE = '100 200 300 - 410 510 620 730 740 750 761 773 776 777 333 555'
for _at, _c in ((128, _BODY), (144, _ENEMY), (160, _SHIP), (176, _SHOT), (192, _FIRE)):
    for _k, _v in enumerate(_c.split()):
        if _v != '-':
            COLOURS[_at + _k] = tuple(int(x) for x in _v)
for _at in (131, 147, 163, 179, 195, TRANSPARENT):
    COLOURS[_at] = (7, 0, 7)


def rgb(index):
    return tuple(c * 255 // 7 for c in COLOURS[index])


def png_palette():
    return [v for i in range(256) for v in rgb(i)]


def entry(colour):
    """The two bytes that the Next takes: RRRGGGBB, then the low bit of blue."""
    r, g, b = colour
    return bytes((r << 5 | g << 2 | b >> 1, b & 1))


def nxp():
    return b''.join(entry(c) for c in COLOURS)
