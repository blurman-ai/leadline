"""Join the centers of two locked-camera renders and preserve their chart marks."""
import json
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont
from style import C, FONT

left, right, output = map(Path, sys.argv[1:])
combined = dict(mark={}, labels=[], soundings=[], notes=[], profiles=[], strokes=[], measurements={}, paired=True)
for index, (path, label) in enumerate(zip((left, right), ('Without the rule', 'With the rule'), strict=True)):
    with Image.open(path) as source_image:
        image = source_image.convert('RGB')
    width, height = image.size
    if index == 0:
        pair = Image.new('RGB', image.size, C['shade'])
    crop_left, crop_right = width//4, 3*width//4
    pair.paste(image.crop((crop_left, 0, crop_right, height)), (index*width//2, 0))
    source = json.loads(path.with_suffix('.json').read_text())
    for field in ('soundings', 'labels'):
        combined[field].extend([x-480+index*960, y, depth]
                               for x, y, depth in source[field] if 480 < x < 1440)
    draw = ImageDraw.Draw(pair)
    scale = height/1080
    draw.text(((70+index*960)*scale, 103*scale), label, fill=C['text'],
              font=ImageFont.truetype(FONT.format('Bold'), round(46*scale)),
              stroke_width=max(1, round(3*scale)), stroke_fill=C['shade'])
draw.line((width//2, 0, width//2, height), fill=C['shade'], width=max(1, round(5*scale)))
pair.save(output)
output.with_suffix('.json').write_text(json.dumps(combined))
