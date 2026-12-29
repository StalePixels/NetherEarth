#!/usr/bin/env python3
"""Paints the original's pictures: art/<id>.png, from original/.

usage: tools/art/paint.py, then tools/masks.py palette ... and tools/masks.py make

The original draws dark lines on light surfaces. Here a surface gets a colour by
where it looks: a block has a top, a front and a left side. The shapes and all lines
stay. SPECS says the materials of each picture, and holds no shape of the original.
"""
import os
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'map'))
import json  # noqa: E402
import orig  # noqa: E402
import palette  # noqa: E402

T = palette.TRANSPARENT
R = palette.RAMPS


def ramp(name, k):
    return R[name] + max(0, min(7, k))


class Picture:
    """The pixels, and where the block's near corner is: 8 across and 4 up is a step
    along the world, 4 across and 8 down a step over it."""

    def __init__(self, number, high):
        self.p = orig.picture(number)
        self.h, self.w = len(self.p), len(self.p[0])
        y = max(y for y in range(self.h) if any(v is not None for v in self.p[y]))
        self.corner = min(x for x in range(self.w) if self.p[y][x] is not None), y - high
        self.out = [[T] * self.w for _ in range(self.h)]

    def at(self, x, y):
        return self.p[y][x] if 0 <= x < self.w and 0 <= y < self.h else None

    def edge(self, x, y):
        return any(self.at(x + a, y + b) is None for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1)))

    def face(self, x, y):
        """0 top, 1 front, 2 left; and how far along the world and over it."""
        dx, dy = x - self.corner[0], y - self.corner[1]
        a, b = (2 * dx - dy) / 20, (dx + 2 * dy) / 20
        if a >= -.05 and b <= .1:
            return 0, a, b
        return (1 if dx >= 0 else 2), a, b

    def paint(self, colour):
        for y in range(self.h):
            for x in range(self.w):
                v = self.p[y][x]
                if v is not None:
                    self.out[y][x] = colour(x, y, v, *self.face(x, y))

    def save(self, name):
        path = os.path.join(ROOT, 'art', name + '.png')
        os.makedirs(os.path.dirname(path), exist_ok=True)
        im = Image.new('P', (self.w, self.h))
        im.putpalette(palette.png_palette())
        im.putdata([v for row in self.out for v in row])
        im.save(path)


# --- the ground ---------------------------------------------------------------------

def block(pic, top, front, left, lines=1, lamps=None):
    """top, front and left: a ramp and its step."""
    def colour(x, y, v, face, a, b):
        name, k = (top, front, left)[face]
        if v:
            if pic.edge(x, y):
                return ramp(name, 0 if face else 1)
            if lamps and face == 1 and a > .3 and y - pic.corner[1] > -.5 * (x - pic.corner[0]) + .5:
                return lamps(x, y)
            return ramp(name, k - 2 - (face == 0) * (lines - 1))
        if face == 0:
            # the far part of a roof is lighter
            return ramp(name, k + (a + -b > 1.9) - (a - b < .7))
        return ramp(name, k)
    pic.paint(colour)
    # a bright rim where the roof ends
    for y in range(pic.h):
        for x in range(pic.w):
            if pic.p[y][x] and not pic.edge(x, y) and pic.face(x, y)[0] == 0 and abs(pic.face(x, y)[2]) < .12:
                pic.out[y][x] = ramp(top[0], top[1] + 2)


def rocks(pic, name, base):
    """Light comes from the left and above."""
    def colour(x, y, v, face, a, b):
        if v:
            return ramp(name, 0 if pic.edge(x, y) else 1)
        k = base
        if pic.at(x - 1, y) or pic.at(x, y - 1) or pic.at(x, y - 1) is None:
            k += 2
        elif pic.at(x + 1, y) or pic.at(x, y + 1) or pic.at(x, y + 1) is None:
            k -= 1
        return ramp(name, k)
    pic.paint(colour)


def dots(pic, dark, light):
    """Rough ground: small stones, dark below and light above."""
    def colour(x, y, v, face, a, b):
        return light if not pic.at(x, y - 1) and pic.at(x, y + 1) or not pic.at(x, y - 1) and pic.at(x + 1, y) else dark
    pic.paint(colour)


def ground():
    out = {}
    for n, name in enumerate(('rough1', 'rough2', 'rough3', 'rough4')):
        p = out[name] = Picture(2 + n, 0)
        dots(p, ramp('sand', 0), ramp('rock', 5))
    for n, name in enumerate(('stones1', 'stones2')):
        rocks(out.setdefault(name, Picture(6 + n, 0)), 'stone', 4)
    for n in range(4):
        rocks(out.setdefault('mountain%d' % (n + 1), Picture(8 + n, 0)), 'rock', 4)
    for n in range(3):
        # a hole in the ground: the far wall shows
        p = out['pit%d' % (n + 1)] = Picture(12 + n, 0)
        p.paint(lambda x, y, v, *r, p=p: ramp('rock', 5) if not v else ramp('rock', 1) if p.at(x, y - 1) is None or p.at(x + 1, y) == 0
                or p.at(x - 1, y) == 0 or p.at(x, y - 2) is None else ramp('void', 1))

    p = out['block1'] = Picture(15, 8)
    block(p, ('roof', 4), ('wall', 5), ('wall', 3), lamps=lambda x, y: ramp('gold', 6))
    p = out['block2'] = Picture(17, 8)
    block(p, ('rust', 5), ('rust', 4), ('rust', 2))

    def gate(x, y):
        # the door is the dark part at the bottom
        return ramp('void', 3) if y > 26 and x > 12 else ramp('gold', 5)
    p = out['gate'] = Picture(16, 15)
    block(p, ('roof', 4), ('wall', 5), ('wall', 3), lamps=gate)

    def grille(x, y):
        return ramp('cyan', 2) if 12 <= x <= 20 and y > 23 else ramp('steel', 2)
    p = out['factory_front'] = Picture(18, 15)
    block(p, ('green', 5), ('steel', 4), ('steel', 2), lamps=grille)
    for y in range(p.h):
        for x in range(p.w):
            if p.p[y][x] == 0 and 12 <= x <= 19 and 24 <= y <= 32 and p.face(x, y)[0] == 1:
                p.out[y][x] = ramp('cyan', 6)

    p = out['fence'] = Picture(21, 10)

    def pylon(x, y, v, face, a, b):
        if y < 9:
            return ramp('red', 5) if y < 3 else ramp('steel', 5)
        if v:
            return ramp('steel', 0 if p.edge(x, y) else 1)
        return ramp('steel', 6 - face - (x > 9))
    p.paint(pylon)
    for name, p in out.items():
        p.save('ground/' + name)


# --- robots: indexes from 128 ------------------------------------------------------------

BLACK, DARK, DIM = 128, 129, 130
BODY = 132                      # six, from dark to light
GREY = 138                      # three
ORANGE, YELLOW, LAMP = 141, 142, 143


def machine(pic, faces, line=DARK, inside=None):
    def colour(x, y, v, face, a, b):
        if v:
            return BLACK if pic.edge(x, y) else line
        c = inside and inside(x, y, face, a, b)
        return c or faces[face]
    pic.paint(colour)
    # a light edge along the top, where the light falls
    for y in range(pic.h):
        for x in range(pic.w):
            if pic.p[y][x] == 0 and pic.at(x, y - 1) and pic.edge(x, y - 1) and pic.out[y][x] in range(BODY, BODY + 5):
                pic.out[y][x] += 1


def tracks(pic):
    def colour(x, y, v, face, a, b):
        if v:
            return BLACK if pic.edge(x, y) else GREY
        return GREY + 2 if pic.at(x, y - 1) and (pic.at(x, y - 2) in (None, 1)) else GREY + 1
    pic.paint(colour)


def robots():
    body = (BODY + 3, BODY + 2, BODY)
    grey = (GREY + 2, GREY + 1, GREY)
    out = {'tracks_right': Picture(22, 7), 'tracks_down': Picture(23, 7)}
    for p in out.values():
        tracks(p)
    for n, name in ((24, 'bipod_right'), (25, 'bipod_down')):
        p = out[name] = Picture(n, 6)
        machine(p, grey, DARK, lambda x, y, f, a, b: BODY + 3 if f == 0 and y < 14 else None)
    p = out['antigrav'] = Picture(26, 5)
    machine(p, (BODY + 4, GREY + 1, GREY), DARK, lambda x, y, f, a, b: YELLOW if 8 <= x <= 13 and 4 <= y <= 8 else None)
    for n, name in enumerate(('right', 'left', 'down', 'up')):
        p = out['cannon_' + name] = Picture(27 + n, 6)
        machine(p, body)
        p = out['phasers_' + name] = Picture(33 + n, 7)
        machine(p, (BODY + 4, BODY + 2, BODY + 1), DIM)
        p = out['electronics_' + name] = Picture(38 + n, 5)
        machine(p, (GREY + 2, BODY + 3, BODY + 1), DARK,
                lambda x, y, f, a, b: LAMP if y < 9 and x > 6 and pic_near(p, x, y) else None)
    for n, name in ((31, 'missiles_right'), (32, 'missiles_down')):
        p = out[name] = Picture(n, 6)

        def tubes(x, y, f, a, b, p=p, n=n):
            # the long rockets at both sides, and what holds them
            side = (b < -.95 or b > -.12) if n == 31 else (a < .55 or a > 1.25)
            return GREY + 2 if side else BODY + 2
        machine(p, body, DARK, tubes)
    p = out['nuclear'] = Picture(37, 7)

    def bomb(x, y, v, face, a, b):
        if p.edge(x, y):
            return BLACK
        if (x - 9.5) ** 2 / 64 + (y - 9.5) ** 2 / 64 < 1:
            return BLACK if v else YELLOW
        return DARK if v else GREY + 2 if x > 9 else GREY + 1
    p.paint(bomb)
    for name, p in out.items():
        p.save('robot/' + name)


def pic_near(p, x, y):
    """A light pixel with dark ones on two sides: the lens."""
    return sum(1 for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1)) if p.at(x + a, y + b)) >= 2


# --- the ship, signs and shots ---------------------------------------------------------------

def ship():
    p = Picture(0, 5)
    S = 160

    def colour(x, y, v, face, a, b):
        if v:
            return S if p.edge(x, y) else S + 2
        if 10 <= x <= 18 and y < 15:
            # the cabin and the mast
            if x > 13 and y > 3:
                return S + (14 if y < 9 else 13)
            return S + (8 if x < 12 else 6)
        if face == 0:
            return S + (12 if y < 13 and x < 9 or x > 18 and y < 19 else 8 if y < 20 else 7)
        return S + (11 if face == 1 else 10)
    p.paint(colour)
    p.save('ship/ship')
    p = Picture(1, 0)
    p.paint(lambda x, y, v, *r: S + 1)
    p.save('ship/shadow')


def things():
    for n, name, light, dark in ((42, 'human', ramp('cyan', 6), ramp('roof', 3)), (43, 'insignian', ramp('red', 6), ramp('red', 3))):
        p = Picture(n, 0)
        p.paint(lambda x, y, v, *r: (light if not v else dark) if x > 7 and y < 6 else ramp('steel', 1 if y > 8 else 7))
        p.save('thing/flag_' + name)
    p = Picture(44, 2)
    p.paint(lambda x, y, v, *r: (ramp('void', 2) if p.edge(x, y) else ramp('red', 4)) if v else ramp('gold', 6))
    p.save('thing/pad')


def shots():
    S = 176
    for n, name, inner, outer in ((45, 'phaser_right', 7, 5), (46, 'phaser_down', 7, 5), (47, 'missile_right', 10, 9),
                                  (48, 'missile_down', 10, 9), (49, 'cannon_shot_right', 14, 13), (50, 'cannon_shot_down', 14, 13)):
        p = Picture(n, 0)

        def colour(x, y, v, *r):
            full = p.at(x, y - 1) is None or n > 48
            if n in (47, 48) and p.at(x + 2, y - 1 if n == 47 else y + 4) is None and p.at(x + 2, y - 2 if n == 47 else y + 5) is None:
                return S + 12
            return S + (inner if full else outer)
        p.paint(colour)
        p.save('shot/' + name)


if __name__ == '__main__':
    ground()
    robots()
    ship()
    things()
    shots()
