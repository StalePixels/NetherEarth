#!/usr/bin/env python3
"""Writes gfx/pictures.json from map.json: every picture of the original, unmoved."""
import json
import os
import sys

from orig import ROOT, OFFSET, FIRST

REGION, END, PAGE = 0x6000, 0xD7D3, 48
SETS = [('ground', 0, 128), ('robot', 128, 16), ('ship', 160, 16), ('shot', 176, 16)]
USES = {'ship': ['ship'], 'ground': ['ground'], 'robot': ['robot'], 'thing': ['ground'], 'shot': ['shot']}

with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'map.json')) as f:
    items = json.load(f)
pictures, pixels = [], 0
for i in sorted((i for i in items if i['kind'] == 'bitmap' and not i['id'].endswith('_half')), key=lambda i: i['number']):
    at, a = i['pieces'][0]['offset'], int(i['address'], 16)
    if at != OFFSET + a - FIRST or not REGION <= a < END:
        sys.exit(f'{i["id"]} is not where the region has it')
    pictures.append({'id': i['id'], 'region': 'main', 'address': i['address'], 'kind': 'bitmap', 'width_bytes': i['width_bytes'],
                     'height': i['height'], 'masked': True, 'rows': 'bottom-up', 'sets': USES[i['id'].split('/')[0]]})
    pixels += 8 * i['width_bytes'] * i['height']
out = {'regions': [{'name': 'main', 'page': PAGE, 'first': f'0x{REGION:04X}',
                    'pieces': [{'file': 1, 'offset': OFFSET + REGION - FIRST, 'length': END - REGION}]}],
       'groups': [{'name': 'main', 'region': 'main', 'page': PAGE + 4, 'pages': 6, 'pictures': list(USES)}],
       'sets': [{'name': n, 'first': a, 'count': c} for n, a, c in SETS], 'pictures': pictures, 'data': []}


def rows(v):
    return '[\n  ' + ',\n  '.join(json.dumps(x) for x in v) + '\n ]' if v else '[]'


with open(os.path.join(ROOT, 'gfx', 'pictures.json'), 'w') as f:
    f.write('{\n ' + ',\n '.join(f'"{k}": {rows(v)}' for k, v in out.items()) + '\n}\n')
print(f'{len(pictures)} pictures, {pixels} pixels')
