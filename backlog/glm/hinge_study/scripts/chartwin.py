"""Print chart features of a typed .chart inside a world-metre window: usage chartwin.py CHART x0 x1 y0 y1 [zmax]."""
import sys
chart, x0, x1, y0, y1 = sys.argv[1], *map(float, sys.argv[2:6])
scale = None
cur = None
lvl = None
hdr = None
out = {'CONTOUR': {}, 'WALL': {}, 'LAND': [], 'SND': [], 'DEPARE': []}
def inwin(x, y):
    return x0 <= x <= x1 and y0 <= y <= y1
for line in open(chart):
    t = line.split()
    if not t:
        continue
    k = t[0]
    if k == 'META':
        scale = float(t[1]); continue
    if k == 'CONTOUR':
        lvl = float(t[1]); cur = 'CONTOUR'; continue
    if k in ('WALL', 'LAND', 'DEPARE', 'SOUNDING'):
        cur = k; hdr = t; continue
    if k.startswith('#'):
        continue
    if cur == 'CONTOUR':
        a, b, c, d = (int(p) for p in t[:4])
        if inwin(a / scale, b / scale) or inwin(c / scale, d / scale):
            out['CONTOUR'][lvl] = out['CONTOUR'].get(lvl, 0) + 1
    elif cur in ('WALL', 'LAND'):
        xy = [(int(t[i]) / scale, int(t[i + 1]) / scale) for i in range(0, len(t) - 1, 2)]
        if any(inwin(x, y) for x, y in xy):
            if cur == 'WALL':
                out['WALL'][hdr[1]] = out['WALL'].get(hdr[1], 0) + 1
            else:
                out['LAND'].append((round(xy[0][0]), round(xy[0][1])))
    elif cur == 'SOUNDING':
        x, y, z = float(t[0]) / scale, float(t[1]) / scale, float(t[2])
        if inwin(x, y):
            out['SND'].append((round(x), round(y), z))
    elif cur == 'DEPARE':
        out['DEPARE'].append((float(hdr[1]), float(hdr[2])))
print('window x %.0f-%.0f, y %.0f-%.0f m' % (x0, x1, y0, y1))
print('contour segment endpoints by level:', dict(sorted(out['CONTOUR'].items())))
print('WALL segment endpoints by type:', out['WALL'])
print('LAND ring vertices in window:', len(out['LAND']))
print('DEPARE records:', len(out['DEPARE']))
print('soundings in window: %d' % len(out['SND']))
for s in sorted(out['SND'], key=lambda s: (s[1], s[0])):
    print('   snd x=%d y=%d z=%g' % s)
