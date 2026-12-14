"""Read the two controlled Classic comment captures, without editing them.

Only calibrated for the pinned en-US offscreen fixture, not arbitrary documents.
The ODT oracle owns content. This check catches tiled text collapsed into one line.
"""
import argparse
import hashlib
import json
from pathlib import Path

from PIL import Image


def measure(path, dpr):
    with Image.open(path) as image:
        if image.format != 'PNG' or image.size != (1440 * dpr, 900 * dpr):
            raise ValueError('Expected the full-size controlled Writer PNG')
        rgb = image.convert('RGB')
    # Single synthetic author, fixed first annotation colour. Ignore scattered
    # matching pixels outside the note. Do not assume a page or cursor position.
    pixels = rgb.load()
    xs, ys = [0] * rgb.width, [0] * rgb.height
    for y in range(rgb.height):
        for x in range(rgb.width):
            if pixels[x, y] == (150, 255, 255):
                xs[x] += 1
                ys[y] += 1
    cols = [i for i, n in enumerate(xs) if n >= 20 * dpr]
    rows = [i for i, n in enumerate(ys) if n >= 90 * dpr]
    if not cols or not rows:
        raise ValueError('No tiled annotation in ' + path.name)
    left, right = cols[0], cols[-1]
    top, bottom = rows[0], rows[-1]
    height = bottom - top + 1
    ink = []
    for y in range(top, bottom + 1):
        # Exclude thin caret/edge strokes. A row must contain multiple glyph pixels.
        if sum(max(pixels[x, y]) < 140 for x in range(left, right + 1)) > 3 * dpr:
            ink.append(y - top)
    # Body in the upper area, metadata in the lower half with a visible gap.
    upper = [y for y in ink if y < height // 2]
    lower = [y for y in ink if y >= height // 2]
    separated = (len(upper) >= 5 * dpr and len(lower) >= 8 * dpr
                 and lower[0] - upper[-1] > 3 * dpr)
    return dict(file=path.name, sha256=hashlib.sha256(path.read_bytes()).hexdigest(),
                bounds=[left, top, right, bottom], ink=ink, separated=separated)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('design', type=Path)
    parser.add_argument('dpr', type=int, choices=[1, 2])
    args = parser.parse_args()
    records = [measure(args.design / f'classic-comment-applied-{mode}.png', args.dpr)
               for mode in ('toolbar-mouse', 'insert-menu-return')]
    print(json.dumps(records))
    if not all(row['separated'] for row in records):
        raise SystemExit('Expected separate comment body and metadata')
