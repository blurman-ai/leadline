import sys, numpy as np, re
sys.path[:0] = [sys.argv[4], sys.argv[4] + "/demo"]
src = open(sys.argv[5]).read(); src = src[src.index("def extrema"):src.index('for name in ("naive"')]
from chartio import parse_chart
from prep import read_export, edges_of
from scipy.spatial import cKDTree
exec(src)
c = parse_chart(sys.argv[1]); S, _ = read_export(sys.argv[2]); d = np.load(sys.argv[3])
X, Y, s, on, nv = d["X"], d["Y"], d["s"], d["on"], d["naive"]; GX, GY = np.meshgrid(X, Y)
k = np.array([c["scaleX"], c["scaleY"]]); snd = np.array(c["soundings"], float); snd[:, :2] /= k; T = cKDTree(snd[:, :2])
P = {}
for n in ("naive", "on"):
    v, f, _ = S[n]; x = extrema(v, f[f[:, 3] == 0][:, :3], 1, .5)
    P[n] = [(q, p) for q, p in x if T.query(v[q, :2])[0] < 5]
    h = np.array([p for _, p in P[n]]); print(n, "pits on soundings", len(h), "over 2 m", (h > 2).sum(), "over 5 m", (h > 5).sum(), "median %.1f" % np.median(h))
v = S["on"][0]; old = {tuple(S["naive"][0][q, :2].round()) for q, _ in P["naive"]}
new = [(p, *v[q]) for q, p in P["on"] if tuple(v[q, :2].round()) not in old]; new.sort(reverse=True)
print("largest new", [tuple(round(float(a), 1) for a in x) for x in new[:8]])
R = []
for p, x, y, z in new:
    r = np.hypot(GX - x, GY - y); m = (r > 40) & (r < 90) & ~np.isnan(s) & ~np.isnan(on); a = (r < 10) & ~np.isnan(s)
    if m.sum() > 20 and a.any(): R.append((p, np.median(z - s[a]), np.median(on[m] - s[m]), np.median(nv[m] - s[m])))
if R: R = np.array(R); print(len(R), "new pits under the survey: height %.1f; at the sounding %+.1f; ring 40-90 m: product %+.1f, plain %+.1f (surface minus survey)" % tuple(np.median(R, 0)))
