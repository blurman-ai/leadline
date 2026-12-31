"""Draw the chart marks, measurements, and shared-scale sections before adding a card."""
import json
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont
from style import C, FONT, PLACE


def annotate(path):
    data = json.loads(path.with_suffix('.json').read_text())
    with Image.open(path) as source:
        image = source.convert('RGB')
    scale = image.width / 1920
    draw = ImageDraw.Draw(image)

    def font(size):
        return ImageFont.truetype(FONT.format('Bold'), round(size * scale))

    def point(x, y):
        return x * scale, y * scale

    def text(x, y, value, color, size=30, anchor='mm'):
        draw.text(point(x, y), value, font=font(size), anchor=anchor, fill=C[color],
                  stroke_width=max(1, round(2*scale)), stroke_fill=C['ink'])

    reserved = [(x, y) for _, _, x, y, _ in data['notes']]
    for value, color, x, y, side in data['notes']:
        dx, dy, anchor = {'land': (0, -40, 'mm'), 'side': (24, 0, 'lm'),
                          'right': (22, -22, 'lm'), 'below': (0, 32, 'mm')}[side]
        text(x+dx, y+dy, value, color, 36, anchor)

    gap = PLACE['lituya']['label']
    def available(x, y):
        return 166 < y < 1030 and 68 < x < 1790 and all(
            abs(x-u) > gap*1.35 or abs(y-v) > gap*.65 for u, v in reserved)

    for x, y, depth in data['soundings']:
        draw.ellipse((*point(x-6, y-6), *point(x+6, y+6)), fill=C['charted'],
                     outline=C['ink'], width=max(1, round(2*scale)))
    for x, y, depth in sorted(data['soundings'], key=lambda sounding: sounding[2]):
        if available(x+20, y):
            text(x+12, y, f'{depth:.0f}', 'label', 22, 'lm')
            reserved.append((x+20, y))
    image.save(path)


for argument in sys.argv[1:]:
    annotate(Path(argument))
