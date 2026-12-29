#!/usr/bin/env python3
"""Draws the pictures of a group beside the original, large, to build/art/<group>.png.

usage: tools/art/sheet.py GROUP ..."""
import json
import os
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'map'))
sys.path.insert(0, HERE)
import orig  # noqa: E402
import palette  # noqa: E402

S, SAND = 6, palette.rgb(palette.RAMPS['sand'] + 3)
with open(os.path.join(ROOT, 'tools', 'map', 'map.json')) as f:
    items = [i for i in json.load(f) if i['kind'] == 'bitmap' and not i['id'].endswith('_half')]
for group in sys.argv[1:]:
    some = [i for i in items if i['id'].startswith(group + '/')]
    cols = 6
    sheet = Image.new('RGB', (cols * 68, (len(some) + cols - 1) // cols * 42), SAND)
    for n, i in enumerate(some):
        x, y = n % cols * 68, n // cols * 42
        for r, row in enumerate(orig.picture(i['number'])):
            for c, v in enumerate(row):
                if v is not None:
                    sheet.putpixel((x + c, y + r), (0, 0, 0) if v else (255, 255, 120))
        im = Image.open(os.path.join(ROOT, 'art', i['id'] + '.png'))
        for r in range(im.height):
            for c in range(im.width):
                v = im.getpixel((c, r))
                if v != palette.TRANSPARENT:
                    sheet.putpixel((x + 34 + c, y + r), palette.rgb(v))
    os.makedirs(os.path.join(ROOT, 'build', 'art'), exist_ok=True)
    sheet.resize((sheet.width * S, sheet.height * S), 0).save(os.path.join(ROOT, 'build', 'art', group + '.png'))
