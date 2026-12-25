import sys, numpy as np
sys.path[:0] = [sys.argv[3], sys.argv[3] + "/demo"]
from chartio import parse_chart
from prep import read_export
c = parse_chart(sys.argv[1]); S, _ = read_export(sys.argv[2]); k = np.array([c["scaleX"], c["scaleY"]])
snd = np.array(c["soundings"], float); snd[:, :2] /= k
print("levels", [l for l, _ in c["contours"]], "areas", sorted({(a, b) for a, b, _ in c["depare"]}))
x, y = map(float, sys.argv[4:6])
d = np.hypot(*(snd[:, :2] - [x, y]).T); i = np.argsort(d)[:7]; print("soundings", [(int(d[j]), snd[j, 2]) for j in i])
for n in ("naive", "off", "on"):
    v = S[n][0]; d = np.hypot(*(v[:, :2] - [x, y]).T); i = np.argsort(d)[:14]; print(n, [(int(d[j]), round(float(v[j, 2]), 1)) for j in i])
