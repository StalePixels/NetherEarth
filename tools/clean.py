#!/usr/bin/env python3
"""Looks for parts of the original in a file, such as the NEX.

usage: clean.py FILE ...

It takes rows of bytes from the tape, in many places, and searches for them. A row
that says nothing is left out: few different bytes, or numbers that count up.
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'map'))
import orig  # noqa: E402

LONG = 12


def main():
    bad, pieces = 0, {}
    for at in range(24, orig.OFFSET + 0xD7D3 - orig.FIRST - LONG, 5):
        piece = orig.data[at:at + LONG]
        steps = [b - a for a, b in zip(piece, piece[1:])]
        if len(set(piece)) > 4 and steps.count(1) < LONG // 2:
            pieces.setdefault(piece, at)
    for name in sys.argv[1:]:
        with open(name, 'rb') as f:
            data = f.read()
        found = [(at, data.find(piece)) for piece, at in pieces.items() if piece in data]
        print('%s: %d pieces of the tape looked for, %d found' % (name, len(pieces), len(found)))
        for at, where in found[:20]:
            print('  the tape at %d is at %d' % (at, where))
        bad += len(found)
    sys.exit(bad != 0)


if __name__ == '__main__':
    main()
