#!/usr/bin/env python3
"""Vertical seabed profile with NORMALS (#123): depth along a cut (x at fixed y, or y at fixed x —
see case1_profile --axis). Shows why each method picks the height it does. Lines: truth (green),
naive/TIN (gray), mls (red), tangent (orange), clough-tocher (purple). Short slope ticks at TIN
vertices = the along-cut gradient the estimators read (the visible "normals/gradient field").
Vertical dashed line = where a probe point is inserted. Background band = Case1 route (s=slope
b=bank p=pit x=bridge f=flat). Depth axis inverted. Plotting only. Input stdin: data rows
`t truth naive mls tan ct route`, `V t z dzdt`, `INS t truth..ct`; argv[1]=out.png, argv[2]=title."""
import sys
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

data, verts, ins = [], [], None
for ln in sys.stdin:
    s = ln.split()
    if not s or ln.startswith("#"):
        continue
    if s[0] == "V":
        verts.append((float(s[1]), float(s[2]), float(s[3])))
    elif s[0] == "INS":
        ins = [float(v) for v in s[1:]]
    else:
        data.append(s)

x = [float(r[0]) for r in data]
truth = [float(r[1]) for r in data]
naive = [float(r[2]) for r in data]
mls = [float(r[3]) for r in data]
tan = [float(r[4]) for r in data]
ct = [float(r[5]) for r in data]
route = [r[6] for r in data]

BAND = {"s": "#eef6ff", "b": "#fff0f0", "p": "#f0fff0", "x": "#fbeaff", "f": "#f5f5f5", "w": "#eeeeee"}
fig, ax = plt.subplots(figsize=(11, 5.2))
for i in range(len(x) - 1):
    ax.axvspan(x[i], x[i + 1], color=BAND.get(route[i], "#ffffff"), lw=0)

# Vertex slope ticks = the gradient (tangent) the estimators read at each TIN node near the cut.
TICK = 20.0  # m half-length of each slope tick
for (vx, vz, g) in verts:
    ax.plot([vx - TICK, vx + TICK], [vz - g * TICK, vz + g * TICK], color="#111111", lw=1.1, zorder=7)
    ax.plot([vx], [vz], "o", ms=5, color="#111111", zorder=8)
if verts:  # one legend proxy for all ticks
    ax.plot([], [], color="#111111", lw=1.1, marker="o", ms=5, label="TIN node + dz/dx (normal)")

ax.plot(x, truth, color="#2fbf4f", lw=2.6, label="truth", zorder=5)
ax.plot(x, naive, color="0.45", lw=1.5, label="naive (TIN)", zorder=4)
ax.plot(x, mls, color="#d43b3b", lw=1.5, label="mls (production geo)", zorder=4)
ax.plot(x, tan, color="#e8871e", lw=1.6, label="tangent-blend", zorder=4)
ax.plot(x, ct, color="#8e44ad", lw=1.6, label="clough-tocher", zorder=4)

if ins:
    xi = ins[0]
    ax.axvline(xi, color="#333333", ls=(0, (4, 3)), lw=1.2, zorder=9)
    ax.annotate("insert", xy=(xi, min(truth)), fontsize=8, ha="center", va="bottom", color="#333333")

ax.invert_yaxis()  # depth: deeper is down
ax.set_xlabel("along cut (m)")
ax.set_ylabel("depth (m, down)")
ax.grid(True, alpha=0.25)
ax.legend(loc="best", fontsize=8, framealpha=0.9)
ax.set_title(sys.argv[2] if len(sys.argv) > 2 else "seabed profile", fontsize=10)
fig.tight_layout()
fig.savefig(sys.argv[1], dpi=120)
print(f"wrote {sys.argv[1]}: {len(x)} samples, {len(verts)} vertex normals, routes={''.join(sorted(set(route)))}")
