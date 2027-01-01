"""Chosen frames with their titles on one sheet: peek.py SHOT DIR OUT.jpg COLS WIDTH [frame ...]"""
import os, sys
from PIL import Image
import titles as tt
from film_navigation import QUOTES, TITLES
shot, d, out, cols, wd = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4]), int(sys.argv[5])
n = [int(a) for a in sys.argv[6:]] or sorted(int(f[:5]) for f in os.listdir(d) if f.endswith('.jpg'))
ims = [tt.compose(f'{d}/{i:05d}.jpg', i / 30, TITLES[shot], quotes=QUOTES.get(shot, ())).resize((wd, wd * 9 // 16), Image.LANCZOS) for i in n]
h = wd * 9 // 16
s = Image.new('RGB', (cols * (wd + 6), -(-len(ims) // cols) * (h + 6)), 'black')
for k, im in enumerate(ims): s.paste(im, (k % cols * (wd + 6), k // cols * (h + 6)))
s.save(out, quality=90)
