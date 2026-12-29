#!/usr/bin/env python3
"""Makes the pictures that are wholly ours, in data/:

palette.bin   256 colours for Layer 2 and the sprites
tilepal.bin   16 x 16 colours for the tilemap
ground.bin    open ground, 64 x 64 pixels, column by column, 8 bits
tiles.bin     the frame and the panel, 8 x 8 pixels, 4 bits (tile numbers: src/ui/ui.h)
fire.bin      8 pictures of an explosion, 16 x 16 pixels, 4 bits
"""
import math
import os
import random

import palette

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def write(name, data):
    os.makedirs(os.path.join(ROOT, 'data'), exist_ok=True)
    with open(os.path.join(ROOT, 'data', name), 'wb') as f:
        f.write(bytes(data))


def mix(a, b, t):
    return tuple(int(x + (y - x) * t + .5) for x, y in zip(a, b))


# --- the tilemap's colours: 0 is the paper, 1 to 8 the rows of a letter, 9 its shadow --------

PANEL, BLUE, RED = (0, 0, 1), (0, 1, 3), (3, 0, 0)
TEXT = [((7, 7, 7), (3, 4, 6), PANEL), ((7, 7, 4), (7, 4, 0), PANEL), ((5, 7, 7), (0, 4, 6), PANEL), ((5, 7, 3), (1, 4, 1), PANEL),
        ((7, 6, 7), (6, 2, 4), PANEL), ((5, 7, 7), (1, 5, 6), BLUE), ((7, 7, 5), (7, 5, 0), BLUE), ((7, 7, 7), (5, 6, 7), BLUE),
        ((7, 7, 7), (7, 5, 4), RED)]
FRAME = [(0, 0, 0), (0, 0, 1), (1, 1, 2), (1, 2, 3), (2, 3, 4), (3, 4, 5), (4, 5, 6), (6, 6, 7), (7, 7, 7), (0, 0, 1), (7, 5, 0), (5, 2, 0),
         (0, 5, 6), (0, 2, 3), (6, 1, 1), (1, 1, 1)]
# open ground, rough, mountains and pits, blocks, human things, enemy things, the ship, robots
RADAR = [(0, 1, 2), (0, 2, 3), (2, 2, 2), (4, 5, 5), (0, 5, 7), (7, 2, 1), (7, 7, 7), (3, 7, 7), (7, 6, 1), (0, 0, 1), (0, 1, 1)] + [(0, 0, 0)] * 5


def tile_palette():
    out = []
    for light, dark, paper in TEXT:
        out += [paper] + [mix(light, dark, k / 7) for k in range(8)] + [tuple(v // 2 for v in paper)] + [paper] * 6
    out += FRAME + RADAR
    out += [(0, 0, 0)] * (256 - len(out))
    return b''.join(palette.entry(c) for c in out)


# --- open ground ------------------------------------------------------------------------------

def ground():
    sand = palette.RAMPS['sand']
    p = [[sand + 3] * 64 for _ in range(64)]                # p[x][y]
    r = random.Random(7)
    for n in range(46):
        # a small dune: light above, dark below, along the world
        x, y, long = r.randrange(64), r.randrange(64), r.choice((3, 4, 5, 7, 9))
        for k in range(long):
            a, b = (x + k) % 64, (y - k // 2) % 64
            p[a][b] = sand + 4
            if 0 < k < long - 1:
                p[a][(b + 1) % 64] = sand + 2
    for n in range(16):
        x, y = r.randrange(64), r.randrange(64)
        p[x][y] = sand + 1
        p[x][(y - 1) % 64] = sand + 5
    return [v for column in p for v in column]


# --- the frame ----------------------------------------------------------------------------------

def tiles():
    """Each tile is 8 rows of 8 digits, in the colours of FRAME."""
    out = []

    def tile(f):
        for y in range(8):
            for x in range(0, 8, 2):
                out.append(f(x, y) << 4 | f(x + 1, y))

    bar = [2, 7, 6, 5, 4, 3, 2, 1]
    tile(lambda x, y: 1)                                                    # 0 the panel
    tile(lambda x, y: bar[y])                                               # 1 along
    tile(lambda x, y: bar[x])                                               # 2 down
    tile(lambda x, y: bar[min(x, y)] if x > 0 and y > 0 else 2)             # 3 top left
    tile(lambda x, y: bar[y] if x + y < 8 else bar[7 - x] if 7 - x > y else bar[x])         # 4 top right
    tile(lambda x, y: bar[x] if x + y < 8 else bar[y])                      # 5 bottom left
    tile(lambda x, y: bar[max(x, y)])                                       # 6 bottom right
    tile(lambda x, y: 8 if (x, y) in ((3, 3), (2, 3), (3, 2)) else 4 if 2 <= x <= 5 and 2 <= y <= 5 else bar[y])    # 7 a rivet along
    tile(lambda x, y: 8 if (x, y) in ((3, 3), (2, 3), (3, 2)) else 4 if 2 <= x <= 5 and 2 <= y <= 5 else bar[x])    # 8 a rivet down
    return out


# --- fire ------------------------------------------------------------------------------------------

def fire():
    out = []
    r = random.Random(3)
    spots = [(r.uniform(0, 2 * math.pi), r.uniform(.5, 1), r.uniform(.4, 1)) for _ in range(14)]
    for n in range(8):
        t, p = n / 7, [[3] * 16 for _ in range(16)]
        for y in range(16):
            for x in range(16):
                heat = 0
                for angle, far, size in spots:
                    cx = 7.5 + math.cos(angle) * far * (1.5 + 5 * t)
                    cy = 8 + math.sin(angle) * far * (1 + 4 * t) - 2 * t
                    radius = size * (1.6 + 3 * math.sin(math.pi * min(1, t * 1.15 + .15)))
                    heat = max(heat, 1 - math.hypot(x - cx, y - cy) / max(.4, radius))
                heat *= 1.25 - t
                if heat > .1:
                    level = int(heat * 13 * (1 - .35 * t))
                    colour = (0, 1, 2, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13)[max(0, min(12, level + 1))]
                    p[y][x] = 14 if t > .75 and level < 2 else colour
        for y in range(16):
            for x in range(0, 16, 2):
                out.append(p[y][x] << 4 | p[y][x + 1])
    return out


if __name__ == '__main__':
    write('palette.bin', palette.nxp())
    write('tilepal.bin', tile_palette())
    write('ground.bin', ground())
    write('tiles.bin', tiles())
    write('fire.bin', fire())
