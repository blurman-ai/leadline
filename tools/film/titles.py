"""Title bar, numbers and captions over the frames of world.py. One type, one bar, for every shot of the film.

titles.py SHOT FRAMES_DIR OUT.mp4|OUT_DIR [frame ...]: the titles of each shot are in TITLES of film_navigation.py.
"""
import functools
import json
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

import numpy as np
from PIL import Image, ImageDraw, ImageFont

from style import FONT, WORLD

W, H, FPS, BAR = 1920, 1080, 30, 112
SS = 1


@functools.lru_cache(None)
def font(size, face='Bold'):
    return ImageFont.truetype(FONT.format(face), size)


def rgb(h, a=1.):
    h = WORLD.get(h, h)
    return tuple(int(h[i:i + 2], 16) for i in (1, 3, 5)) + (int(255 * a),)


def ease(t, a, b):
    t = min(1, max(0, (t - a) / (b - a)))
    return t * t * (3 - 2 * t)


@functools.lru_cache(4000)
def sprite(text, style):
    """A word as a small picture, placed between pixels so that it glides with the camera."""
    size, ink, halo, face = {'num': (25, 'ink', 4, 'Bold'), 'big': (46, 'ink', 6, 'Black'), 'small': (20, 'ink', 3, 'Bold'),
                             'callout': (38, 'ink', 6, 'Black'), 'naive': (30, 'naive', 5, 'Black'), 'open': (30, 'open', 5, 'Black'),
                             'name': (32, 'ink', 5, 'Black'), 'depth': (20, 'ink', 3, 'Bold'), 'quarter': (38, 'ink', 5, 'Bold'), 'white': (24, 'bar', 0, 'Black')}[style]
    f = font(size, face)
    b = f.getbbox(text, stroke_width=halo)
    im = Image.new('RGBA', (b[2] - b[0] + 4, b[3] - b[1] + 4), rgb('bar', 0))
    ImageDraw.Draw(im).text((2 - b[0], 2 - b[1]), text, font=f, fill=rgb(ink), stroke_width=halo, stroke_fill=rgb('bar'))
    return im


def paste(im, sp, x, y, a, anchor='mm'):
    w, h = sp.size
    x0, y0 = (x - w / 2 if anchor == 'mm' else x), y - h / 2
    ix, iy = int(np.floor(x0)), int(np.floor(y0))
    fx, fy = x0 - ix, y0 - iy
    q = Image.new('RGBA', (w + 2, h + 2), rgb('bar', 0))
    q.paste(sp, (1, 1))
    q = q.transform(q.size, Image.AFFINE, (1, 0, -fx, 0, 1, -fy), Image.BILINEAR)
    if a < 1:
        q.putalpha(q.getchannel('A').point(lambda v: int(v * a)))
    im.alpha_composite(q, (max(ix, 0), max(iy, 0)), (max(-ix, 0), max(-iy, 0))) if ix < W and iy < H and ix + w > 0 and iy + h > 0 else None


def pill(im, x, y, text, col, a=1., anchor='l'):
    f = font(30)
    w = f.getlength(text) + 48
    x = x - w if anchor == 'r' else x - w / 2 if anchor == 'm' else x
    o = Image.new('RGBA', (int(w) + 4, 60), (0, 0, 0, 0))
    d = ImageDraw.Draw(o)
    d.rounded_rectangle((1, 1, w, 55), 27, fill=rgb('bar', a), outline=rgb(col, a), width=3)
    d.text((24, 9), text, font=f, fill=rgb(col, a))
    im.alpha_composite(o, (int(x), int(y)))


def header(im, t, titles):
    o = Image.new('RGBA', (W, BAR + 2), rgb('bar', .96))
    d = ImageDraw.Draw(o)
    d.line((0, BAR, W, BAR), fill=rgb('coast', .5), width=2)
    for i, (t0, t1, title, sub, chip) in enumerate(titles):
        a = ease(t, t0, t0 + .35) * (1 - ease(t, t1 - .35, t1))
        if i == 0 and t0 <= 0:
            a = 1 - ease(t, t1 - .35, t1)
        if i == len(titles) - 1:
            a = ease(t, t0, t0 + .35) if t0 > 0 else 1
        if a <= 0:
            continue
        l = Image.new('RGBA', o.size, rgb('bar', 0))
        q = ImageDraw.Draw(l)
        q.text((52, 12), title, font=font(42), fill=rgb('ink', a))
        q.text((53, 66), sub, font=font(26, 'Regular'), fill=rgb('soft', a))
        if chip:
            f = font(21, 'Semibold')
            w = f.getlength(chip) + 36
            q.rounded_rectangle((W - 48 - w, 34, W - 48, 78), 22, outline=rgb('contour', a), width=2)
            q.text((W - 48 - w + 18, 42), chip, font=f, fill=rgb('ink', a))
        o.alpha_composite(l)
    im.alpha_composite(o)


def quote(im, t, quotes):
    for t0, t1, text, who in quotes:
        a = ease(t, t0, t0 + .4) * (1 - ease(t, t1 - .35, t1))
        if a <= 0:
            continue
        f, lines = font(34, 'Semibold'), ['']
        for word in ('“' + text + '”').split():
            if f.getlength(lines[-1] + ' ' + word) > 620:
                lines.append('')
            lines[-1] = (lines[-1] + ' ' + word).strip()
        h = 44 * len(lines) + 74
        o = Image.new('RGBA', (700, h), (0, 0, 0, 0))
        d = ImageDraw.Draw(o)
        d.rounded_rectangle((0, 0, 699, h - 1), 14, fill=rgb('bar', .95 * a))
        d.rectangle((0, 14, 7, h - 15), fill=rgb('track', a))
        for i, l in enumerate(lines):
            d.text((34, 14 + 44 * i), l, font=f, fill=rgb('ink', a))
        d.text((34, h - 48), who, font=font(25, 'Regular'), fill=rgb('soft', a))
        im.alpha_composite(o, (52, H - 48 - h))


NUM = ('num', 'small', 'depth')


def steady(d):
    """Charted numbers of a whole scene: each one is followed from frame to frame, keeps its place once shown, and fades instead of jumping."""
    n = sorted(int(f[:5]) for f in os.listdir(d) if f.endswith('.json'))
    J = [json.load(open(f'{d}/{i:05d}.json')) for i in n]
    tracks, live = [], {}
    for k, L in enumerate(J):
        for text, x, y, st, a in L:
            if st not in NUM:
                continue
            best, bd = None, 70.
            for tr in live.get(text, ()):
                j = tr['k'][-1]
                e = abs(tr['x'][-1] - x) + abs(tr['y'][-1] - y)
                if j < k and k - j <= 12 and e < bd + 6 * (k - j):
                    best, bd = tr, e
            if best is None:
                best = dict(text=text, st=st, k=[], x=[], y=[], a=[])
                tracks.append(best)
                live.setdefault(text, []).append(best)
            best['k'].append(k), best['x'].append(x), best['y'].append(y), best['a'].append(a)
        if k % 15 == 0:
            live = {t: [r for r in v if k - r['k'][-1] <= 12] for t, v in live.items()}
    N = len(n)
    at = [[] for _ in range(N)]
    for tr in tracks:
        q = np.arange(tr['k'][0], tr['k'][-1] + 1)
        tr['q'] = q
        tr['px'], tr['py'], tr['pa'] = (np.interp(q, tr['k'], tr[c]) for c in 'xya')
        if tr['st'] == 'depth':      # thinning by scale leaves no number standing half faded: shown or not, with a short fade between
            on, v = tr['pa'][0] > .5, np.empty(len(q))
            for i, a in enumerate(tr['pa']):
                on = a > .3 if on else a > .7
                v[i] = on
            tr['pa'] = np.convolve(np.r_[[v[0]] * 7, v, [v[-1]] * 7], np.hanning(17)[1:-1] / np.hanning(17).sum(), 'valid')
        tr['on'] = np.zeros(len(q), bool)
        tr['w'] = sprite(tr['text'], tr['st']).size[0]
        for k in q:
            at[k].append(tr)
    for k in range(N):           # a number already on screen has the right of way
        used = []
        for tr in sorted(at[k], key=lambda r: (not (k > r['q'][0] and r['on'][k - r['q'][0] - 1]), -len(r['q']), r['text'])):
            i = k - tr['q'][0]
            x, y = tr['px'][i], tr['py'][i]
            pad = 0 if i and tr['on'][i - 1] else 16
            if tr['st'] != 'depth' and any(abs(x - u) < (tr['w'] + w) / 2 + 2 + pad and abs(y - v) < 28 + pad / 2 for u, v, w in used):
                continue
            tr['on'][i] = True
            used.append((x, y, tr['w']))
    out = {i: [l for l in L if l[3] not in NUM] for i, L in zip(n, J)}
    ker = np.hanning(17)[1:-1]
    ker /= ker.sum()
    for tr in tracks:
        v = tr['on'].astype(float)
        edge = np.flatnonzero(np.diff(np.r_[0, v, 0]))
        for a, b in zip(edge[::2], edge[1::2]):      # too short to be read
            if b - a < 24 and N > 60:
                v[a:b] = 0
        pad = [v[0] if tr['q'][0] == 0 else 0] * 7, [v[-1] if tr['q'][-1] == N - 1 else 0] * 7
        v = np.minimum(1, 1.02 * np.convolve(np.r_[pad[0], v, pad[1]], ker, 'valid'))
        i = np.arange(len(v))
        if tr['q'][0] > 0:
            v = np.minimum(v, (i + 1) / 9)
        if tr['q'][-1] < N - 1:
            v = np.minimum(v, (len(v) - i) / 9)
        for k, x, y, a, o in zip(tr['q'], tr['px'], tr['py'], tr['pa'], v):
            if a * o > .02:
                out[n[k]].append([tr['text'], x, y, tr['st'], a * o])
    return out


def compose(src, t, titles=None, extra=None, quotes=(), L=None):
    im = Image.open(src).convert('RGBA')
    if im.size != (W, H):
        im = im.resize((W, H), Image.LANCZOS)
    free = L is not None       # steady() has already settled who stands where
    if L is None:
        L = json.load(open(src[:-4] + '.json')) if os.path.exists(src[:-4] + '.json') else []
    used = []
    for text, x, y, style, a in sorted(L, key=lambda l: (l[3] in ('num', 'small'), -l[2])):
        if style == 'bar':
            ImageDraw.Draw(im).line((x, 0, x, H), fill=rgb('bar'), width=5)
        elif style in ('left', 'right'):
            pill(im, x, y - 40, text, 'naive' if style == 'left' else 'open', a, 'r' if style == 'left' else 'l')
        elif style.startswith('pill'):
            pill(im, x, y, text, style[5:], a, 'm')
        else:
            sp = sprite(text, style)
            if style in ('num', 'small') and not free:
                if any(abs(x - u) < (sp.size[0] + k) / 2 + 2 and abs(y - v) < 30 for u, v, k in used):
                    continue
            used.append((x, y, sp.size[0]))
            paste(im, sp, x, y, a, 'lm' if style == 'callout' else 'mm')
    if extra:
        extra(im, t)
    quote(im, t, quotes)
    if titles:
        header(im, t, titles)
    return im.convert('RGB')


def encoder(out, fps=FPS):
    return subprocess.Popen(['ffmpeg', '-y', '-v', 'error', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', f'{W}x{H}', '-r', str(fps), '-i', '-',
                             '-c:v', 'libx264', '-preset', 'medium', '-crf', '15', '-pix_fmt', 'yuv420p', '-an', out], stdin=subprocess.PIPE)


def film(frames, out, titles, extra=None, hold=0., quotes=()):
    """Frames 00000.jpg… with their labels, as a clip; the last picture stays for hold seconds."""
    n = sorted(int(f[:5]) for f in os.listdir(frames) if f.endswith('.jpg'))
    assert n == list(range(n[0], n[-1] + 1)), 'frames are missing'
    p, L = encoder(out), steady(frames)
    job = lambda i: compose(f'{frames}/{i:05d}.jpg', i / FPS, titles, extra, quotes, L[i]).tobytes()
    with ThreadPoolExecutor(8) as ex:
        for s in range(0, len(n), 64):
            for b in ex.map(job, n[s:s + 64]):
                p.stdin.write(b)
    for _ in range(int(hold * FPS)):
        p.stdin.write(b)
    p.stdin.close()
    assert p.wait() == 0
    print(out, len(n) / FPS + hold, 's')
