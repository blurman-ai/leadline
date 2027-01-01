"""Two passes of one camera into one: the whole ground and the ground with its front part taken away.

dissolve.py WHOLE CUT OUT FPS_FRAMES: in0,in1,out0,out1 [...]   seconds; outside them the whole pass is taken as it is.
Example: dissolve.py bay_w bay_c bay3 14.2,15,17.5,18.3 27,27.8,29.7,30.5 33.8,34.6,36.3,37.1
"""
import glob
import json
import os
import shutil
import sys
from concurrent.futures import ThreadPoolExecutor

from PIL import Image

from titles import FPS, ease

whole, cut, out = sys.argv[1:4]
spans = [tuple(map(float, a.split(','))) for a in sys.argv[4:]]
os.makedirs(out, exist_ok=True)


def one(f):
    n = os.path.basename(f)[:5]
    t = int(n) / FPS
    k = max(ease(t, a, b) - ease(t, c, d) for a, b, c, d in spans)
    if k <= 0 or k >= 1:
        for e in ('.jpg', '.json'):
            shutil.copyfile(f'{cut if k >= 1 else whole}/{n}{e}', f'{out}/{n}{e}')
        return
    Image.blend(*(Image.open(f'{d}/{n}.jpg').convert('RGB') for d in (whole, cut)), k).save(f'{out}/{n}.jpg', quality=96)
    a, b = ({(l[0], l[3], round(l[1]), round(l[2])): l for l in json.load(open(f'{d}/{n}.json'))} for d in (whole, cut))
    L = []
    for q in {**a, **b}:
        va, vb = (d[q][4] if q in d else 0. for d in (a, b))
        L.append([*(a.get(q) or b[q])[:4], round(va * (1 - k) + vb * k, 3)])
    json.dump(L, open(f'{out}/{n}.json', 'w'))


with ThreadPoolExecutor(8) as ex:
    print(len(list(ex.map(one, sorted(glob.glob(whole + '/*.jpg'))))), 'frames')
