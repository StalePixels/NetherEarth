#!/usr/bin/env python3
"""Decodes every item of map.json from original/, and writes it to build/map/items/.

It stops at an item outside the file, at two items over each other, at a number in
a table that leads to no item, and at a text or a tune that does not end where its
item ends. Then it lists the bytes of the file that are in no item, and those in an
item that nothing uses. Needs Pillow. The output holds parts of the original.
"""
import json
import os
import sys

from PIL import Image

import orig
from orig import OFFSET, FIRST, OUT, data, memory, word

HERE = os.path.dirname(os.path.abspath(__file__))
GROUND, BLACK, WHITE = (200, 180, 60), (0, 0, 0), (255, 255, 255)


def stop(text):
    sys.exit('check.py: ' + text)


def save(name, im):
    path = os.path.join(OUT, name + '.png')
    os.makedirs(os.path.dirname(path), exist_ok=True)
    im.save(path)


def image(rows):
    im = Image.new('RGB', (len(rows[0]), len(rows)), GROUND)
    for y, row in enumerate(rows):
        for x, v in enumerate(row):
            if v is not None:
                im.putpixel((x, y), WHITE if v else BLACK)
    return im


def tune(a, end, channel):
    """Follows one channel once round. Returns its notes and the addresses it read."""
    notes, seen, back, start = [], set(), None, a
    for _ in range(5000):
        if not 0xC665 <= a < end:
            stop(f'the music leads to {a:#06x}')
        c = memory(a)[0]
        seen.add(a)
        if c >= 9:
            seen.add(a + 1)
            notes.append((c, memory(a + 1)[0]))
            a += 2
        elif c == 1:
            seen |= {a + 1, a + 2}
            a = word(a + 1)
            if a in (start, 0xC678, 0xC702):
                return notes, seen
        elif c == 2:
            seen |= {a + 1, a + 2}
            back, a = a + 3, word(a + 1)
        elif c == 3:
            seen |= {a + 1, a + 2}
            a += 3
        elif c in (4, 5):
            a += 1
        elif c == 6:
            a = back
        else:
            stop(f'the music has the command {c}')
    stop('the music has no end')


def world(items, by_id):
    """The map: 512 x 16 cells, one of its own pictures for each cell."""
    cells = [[0] * 512 for _ in range(16)]
    shapes = [word(0xBF9C + 2 * n) for n in range(11)]
    for s in shapes:
        if s not in items or items[s]['kind'] != 'shape':
            stop(f'the shape at {s:#06x} is no item')

    def piece(x, y, t):
        for dy in (0, 1):
            for dx in (0, 1):
                cells[y - dy][x + dx] = t | (32 if dx or dy else 0)

    def shape(x, y, n):
        a = shapes[n]
        while True:
            t, dx, dy = memory(a, 3)
            if t:
                piece(x, y, t)
            if not dx and not dy:
                return
            x, y, a = x + (dx ^ 128) - 128, y + (dy ^ 128) - 128, a + 3

    for name in ('west', 'east'):
        i = by_id['map/ground_' + name]
        b, first = memory(int(i['address'], 16), i['pieces'][0]['length']), i['first']
        for t, x, y in zip(b[:-1:3], b[1::3], b[2::3]):
            shape(x + first, y, t & 127) if t & 128 else piece(x + first, y, t)
        i = by_id['map/factories_' + name]
        b, first = memory(int(i['address'], 16), i['pieces'][0]['length']), i['first']
        for t, x, y in zip(b[:-1:3], b[1::3], b[2::3]):
            shape(x + first, y, 1 if t else 0)
    im = Image.new('RGB', (8 * 512 + 160, 4 * 512 + 200), GROUND)
    pictures = [image(orig.picture(n)) for n in range(22)]
    for k in range(511, -16, -1):
        for y in range(16):
            x = y + k
            if 0 <= x < 512 and cells[y][x] and not cells[y][x] & 32:
                p = pictures[cells[y][x] & 31]
                im.paste(p, (8 * x + 4 * y, 2100 + 8 * y - 4 * x - p.height), p.convert('L').point(lambda v: 255 if v != 178 else 0))
    save('map/world', im)


def main():
    with open(os.path.join(HERE, 'map.json')) as f:
        items = json.load(f)
    used = [None] * len(data)
    for i in items:
        for p in i['pieces']:
            at, n = p['offset'], p['length']
            if at < 0 or n < 1 or at + n > len(data):
                stop(f'{i["id"]} is outside the file')
            for k in range(at, at + n):
                if used[k]:
                    stop(f'{i["id"]} and {used[k]["id"]} are over each other at {k}')
                used[k] = i
            if not i['id'].startswith('tape/') and int(i['address'], 16) - FIRST != at - OFFSET:
                stop(f'{i["id"]} has another address than its place')
    by_address = {int(i['address'], 16): i for i in items if 'address' in i}
    by_id = {i['id']: i for i in items}
    lines = []
    for i in items:
        at, n = i['pieces'][0]['offset'], i['pieces'][0]['length']
        b, kind = data[at:at + n], i['kind']
        if kind == 'bitmap':
            if n != 2 * i['width_bytes'] * i['height']:
                stop(f'{i["id"]} has the wrong size')
        elif kind == 'size':
            p = by_address.get(int(i['address'], 16) + 2)
            if not p or p['kind'] != 'bitmap' or (p['height'], p['width_bytes']) != tuple(b):
                stop(f'{i["id"]} is not the size of the picture after it')
        elif kind == 'pictures':
            for k in range(0, n, 2):
                a = b[k] | b[k + 1] << 8
                if a not in by_address or by_address[a]['kind'] != 'size':
                    stop(f'picture {k // 4} leads to {a:#06x}, which is no picture')
        elif kind == 'font':
            save(i['id'], image([[b[8 * c + y] >> 7 - k & 1 for c in range(n // 8) for k in range(8)] for y in range(8)]))
        elif kind in ('text', 'texts'):
            k = 0
            while k < n:
                t, took = orig.text(b[k:])
                lines.append(f'{i["id"]}: {t}')
                k += took
            if k != n or (kind == 'text' and took != n):
                stop(f'{i["id"]} does not end where its item ends')
        elif kind in ('pieces', 'factories'):
            if n % 3 != 1 or b[-1] != (0 if kind == 'pieces' else 255):
                stop(f'{i["id"]} does not end where its item ends')
        elif kind == 'shape':
            if n % 3 or b[-2:] != b'\0\0' or any(b[k + 1:k + 3] == b'\0\0' for k in range(0, n - 3, 3)):
                stop(f'{i["id"]} does not end where its item ends')
        elif kind == 'zero' and any(b):
            stop(f'{i["id"]} is not empty')
        elif kind == 'music':
            seen = set()
            for c, a in enumerate((0xC678, 0xC702), 1):
                notes, s = tune(a, 0xC820, c)
                seen |= s
                lines.append(f'music channel {c}: {len(notes)} notes, {sum(t for _, t in notes)} interrupts')
            lines.append(f'music: {n - len(seen)} bytes are the drums, or are not in the round')
    for n in range(51):
        for half in (0, 1):
            save('picture/%02d%s' % (n, '_half' if half else ''), image(orig.picture(n, half)))
    world(by_address, by_id)
    with open(os.path.join(OUT, 'texts.txt'), 'w') as f:
        f.write('\n'.join(lines) + '\n')
    start = None
    for k in range(len(data) + 1):
        inside = k < len(data) and used[k] is None
        if inside and start is None:
            start = k
        if not inside and start is not None:
            print(f'in no item: {start} to {k - 1}')
            start = None
    for i in items:
        if i['kind'] in ('unused', 'zero'):
            print(f'{i["kind"]}: {i["id"]}, {i["pieces"][0]["offset"]}:{i["pieces"][0]["length"]}, at {i["address"]}')
    print(f'{len(items)} items, no error')


if __name__ == '__main__':
    main()
