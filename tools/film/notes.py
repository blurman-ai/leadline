"""Draw the chart marks, measurements, and shared-scale sections before adding a card."""
import json
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont
from style import C, FONT, PLACE


def draw_notes(image, data, *, ruler=True, profile_progress=None):
    scale = image.width / 1920
    draw = ImageDraw.Draw(image)

    def font(size):
        return ImageFont.truetype(FONT.format('Bold'), round(size * scale))

    def point(x, y):
        return x * scale, y * scale

    def text(x, y, value, color, size=30, anchor='mm'):
        draw.text(point(x, y), value, font=font(size), anchor=anchor, fill=C[color],
                  stroke_width=max(1, round(2*scale)), stroke_fill=C['ink'])

    def line(points, color, width):
        draw.line([point(*p) for p in points], fill=C[color], width=max(1, round(width*scale)))

    reserved = [(x, y) for _, _, x, y, _ in data['notes']]
    if data['profiles'] and (profile_progress is None or any(profile_progress.values())):
        # Both cuts share their origin, horizontal distance and vertical scale.
        x, y, width, height = 400, 164, 744, 262
        draw.rounded_rectangle((*point(x, y), *point(x+width, y+height)),
                               radius=round(18*scale), fill=C['shade'])
        left, right, top = x+30, x+width-106, y+43
        max_depth = max(max(p['depth_ft']) for p in data['profiles'])
        line([(left, top), (right, top)], 'iso', 2)
        for profile in data['profiles']:
            depths = profile['depth_ft']
            points = [(left+(right-left)*i/(len(depths)-1), top+153*z/max_depth)
                      for i, z in enumerate(depths)]
            progress = 1 if profile_progress is None else profile_progress[profile['color']]
            count = 1 + int(progress*(len(points)-1))
            if count > 1:
                line(points[:count], profile['color'], 6)
            for distance, depth in profile['charted']:
                u = left+(right-left)*distance/data['measurements']['distance_ft']
                v = top+153*depth/max_depth
                if u <= points[count-1][0]:
                    draw.polygon([point(u-5, v), point(u, v-5), point(u+5, v), point(u, v+5)],
                                 fill=C['charted'])
            if progress == 1 and profile['sounding_ft'] is not None:
                _, v = points[-1]
                draw.ellipse((*point(right-6, v-6), *point(right+6, v+6)), fill=C['charted'])
            if progress == 1:
                text(right+13, points[-1][1], f"{depths[-1]:.0f} ft", profile['color'], 27, 'lm')
        middle = (left+right)/2
        datum = y+232
        for a, b in ((left, middle-61), (middle+61, right)):
            line([(a, datum), (b, datum)], 'text', 2)
        for u in (left, right):
            line([(u, datum-5), (u, datum+5)], 'text', 2)
        text(middle, datum, f"{data['measurements']['distance_ft']:,.0f} ft", 'text', 25)
        reserved += [(x+width/2, y+height/2)]

    for color, points in data['strokes'] if ruler else ():
        if profile_progress is not None and color in profile_progress:
            progress = profile_progress[color]
            points = points[:1+int(progress*(len(points)-1))]
            if len(points) < 2:
                continue
        if color == 'shore':
            (x, y), (u, v) = points
            for i in range(0, 10, 2):
                dash = [(x+(u-x)*t/10, y+(v-y)*t/10) for t in (i, i+1)]
                line(dash, color, 6)
            continue
        edge, core = (12, 6) if color == 'iso' else (8, 4)
        line(points, 'shade', edge)
        line(points, color, core)
        for (x, y), (u, v) in [(points[0], points[1]), (points[-1], points[-2])]:
            length = ((u-x)**2+(v-y)**2)**.5
            if length:
                dx, dy = (v-y)*11/length, (x-u)*11/length
                line([(x-dx, y-dy), (x+dx, y+dy)], 'shade', edge)
                line([(x-dx, y-dy), (x+dx, y+dy)], color, core)
    for value, color, x, y, side in data['notes'] if ruler else ():
        if profile_progress is not None and color in profile_progress:
            if profile_progress[color] == 0 or (side == 'cut-end' and profile_progress[color] < 1):
                continue
        dx, dy, anchor = {'land': (0, -40, 'mm'), 'side': (24, -24, 'lm'),
                          'left': (-24, -9, 'rm'), 'below': (28, 54, 'lm'), 'cut-end': (18, 22, 'lm')}[side]
        text(x+dx, y+dy, value, color, 36, anchor)

    gap = PLACE['lituya']['label']
    rulers = [point for _, points in data['strokes'] for point in points[::5]]
    def available(x, y):
        return (166 < y < 1030 and 68 < x < 1790
                and all(abs(x-u) > gap*1.35 or abs(y-v) > gap*.65 for u, v in reserved)
                and all(abs(x-u) > 32 or abs(y-v) > 22 for u, v in rulers))

    for x, y, depth in data['soundings']:
        draw.ellipse((*point(x-6, y-6), *point(x+6, y+6)), fill=C['charted'],
                     outline=C['ink'], width=max(1, round(2*scale)))
    labelled = set()
    for x, y, depth in data['labels']:
        level = round(depth)
        key = (level, x >= 960) if data.get('paired') else level
        if key not in labelled and available(x, y):
            text(x, y, f'{level} ft', 'charted', 23)
            labelled.add(key)
            reserved.append((x, y))
    printed = 0
    for x, y, depth in sorted(data['soundings'], key=lambda sounding: sounding[2]):
        if printed >= max(3, len(data['soundings'])//9):
            break
        if available(x+20, y):
            text(x+12, y, f'{depth:.0f}', 'label', 22, 'lm')
            reserved.append((x+20, y))
            printed += 1
    return image


def annotate(path):
    data = json.loads(path.with_suffix('.json').read_text())
    with Image.open(path) as source:
        draw_notes(source.convert('RGB'), data).save(path)


if __name__ == '__main__':
    for argument in sys.argv[1:]:
        annotate(Path(argument))
