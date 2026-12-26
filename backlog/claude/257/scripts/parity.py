# args: BUILD CHART...: confidence of every isobath segment in `densify` against the service worker (solve, recompute).
import json, os, subprocess, sys, tempfile
B = sys.argv[1]
def iso(path, chart):
    # The header of .iso has one scale, the chart may have two.
    sy = next(float(l.split()[2]) for l in open(chart) if l.startswith('META'))
    lines = open(path).read().split('\n'); s, ox, oy = map(float, lines[0].split()[1:4]); out = []; level = 0
    for l in lines[1:]:
        v = l.split()
        if not v or v[0] == 'META': continue
        if v[0] == 'L': level = float(v[1]); continue
        a = [float(t) for t in v]
        out.append(((a[0]/s+ox, a[1]/sy+oy, a[2]/s+ox, a[3]/sy+oy, level), a[4:7]))
    return out
def scene(sc):
    out = []
    for la in sc['layers']:
        if la['name'].startswith('synthetic/'):
            for p in la['prims']:
                q = p['pts']
                for i in range(0, len(q)-1, 2):
                    out.append(((q[i][0], q[i][1], q[i+1][0], q[i+1][1], q[i][2]), [p[k][i//2] for k in ('_CONFIDENCE', '_MIN_CONFIDENCE', '_EVIDENCE')]))
    return out
def find(o):
    if isinstance(o, dict):
        if 'layers' in o: return o
        for v in o.values():
            r = find(v)
            if r: return r
for c in sys.argv[2:]:
    with tempfile.TemporaryDirectory(dir='/tmp') as d:
        subprocess.run([B+'/leadline', 'densify', c, d+'/a.iso'], check=True, capture_output=True)
        a = iso(d+'/a.iso', c)
    ask = [{'op': 'prepare', 'chart': c}, {'op': 'solve', 'session': 'p1'}, {'op': 'export', 'solve': 'r1'}, {'op': 'recompute', 'chart': c}]
    r = subprocess.run([B+'/leadline_service_worker'], input=''.join(json.dumps({'protocol': 1, 'id': str(i), **q})+'\n' for i, q in enumerate(ask)), capture_output=True, text=True).stdout.splitlines()
    for name, line in (('solve', r[2]), ('recompute', r[3])):
        o = json.loads(line); s = find(o)
        if not s: print(os.path.basename(c), name, 'NO SCENE', line[:200]); continue
        # The scene rounds coordinates and has its own order: every segment is matched by its ends, 1 cm at most.
        b = scene(s); cell = {}
        for k, x in enumerate(a): cell.setdefault((round(x[0][4], 3), int(x[0][0]//1), int(x[0][1]//1)), []).append(k)
        far = cls = 0; worst = 0.0; used = set()
        for y in b:
            near = [k for dx in (-1, 0, 1) for dy in (-1, 0, 1) for k in cell.get((round(y[0][4], 3), int(y[0][0]//1)+dx, int(y[0][1]//1)+dy), [])
                    if k not in used and max(abs(p-q) for p, q in zip(a[k][0], y[0])) < 0.01]
            if not near: far += 1; continue
            k = min(near, key=lambda k: max(abs(p-q) for p, q in zip(a[k][0]+tuple(a[k][1]), y[0]+tuple(y[1])))); used.add(k); x = a[k]
            worst = max(worst, abs(x[1][0]-y[1][0]), abs(x[1][1]-y[1][1])); cls += x[1][2] != y[1][2]
        print(os.path.basename(c), name, 'segments', len(a), len(b), 'unmatched', far, 'worst difference %.1e' % worst, 'class differs', cls)
