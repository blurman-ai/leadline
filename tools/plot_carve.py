#!/usr/bin/env python3
"""Gate thalweg carving (029): depth profile along channels. PLOT only.
Input stdin: REAL/BARRIER blocks from carve_gate; each CHAIN n + n lines "s orig target violated".
argv[1]=out.png. Depth down (sea convention: deeper = lower)."""
import sys
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt


def read_block(lines, i):
    """Read 'TAG count', return (count, chain list, new i)."""
    count = int(lines[i].split()[1])
    i += 1
    chains = []
    for _ in range(count):
        n = int(lines[i].split()[1])
        i += 1
        s, orig, target, viol = [], [], [], []
        for _ in range(n):
            t = lines[i].split()
            s.append(float(t[0]))
            orig.append(float(t[1]))
            target.append(float(t[2]))
            viol.append(int(t[3]))
            i += 1
        chains.append((s, orig, target, viol))
    return chains, i


lines = [ln for ln in sys.stdin.read().splitlines() if ln.strip()]
i = 0
real, i = read_block(lines, i)
barrier, i = read_block(lines, i)
st_before, i = read_block(lines, i)
st_after, i = read_block(lines, i)

fig, axes = plt.subplots(2, 2, figsize=(13, 10))
axes = axes.ravel()


def draw(ax, chains, title):
    nviol = 0
    for (s, orig, target, viol) in chains:
        ax.plot(s, orig, "-", color="0.5", lw=1.0, alpha=0.7)
        ax.plot(s, target, "-", color="deepskyblue", lw=1.8, alpha=0.9)
        vx = [s[k] for k in range(len(s)) if viol[k]]
        vy = [orig[k] for k in range(len(s)) if viol[k]]
        nviol += len(vx)
        if vx:
            ax.scatter(vx, vy, c="red", s=40, zorder=5, label="false barrier")
    ax.invert_yaxis()  # deeper = lower
    ax.set_xlabel("distance along thalweg, m")
    ax.set_ylabel("depth, m")
    ax.set_title(f"{title}\n(gray — original, blue — monotone envelope; violations={nviol})")
    h, labels = ax.get_legend_handles_labels()
    if labels:
        seen = dict(zip(labels, h))
        ax.legend(seen.values(), seen.keys(), loc="best")


draw(axes[0], real, "Channels on analytic seabed (carving)")
draw(axes[1], barrier, "Channel with injected false barrier (diagnostic)")
draw(axes[2], st_before, "Steiner BEFORE: bent-channel, barrier on node")
draw(axes[3], st_after, "Steiner AFTER: bypass s1→s2 avoids node (barrier removed)")
fig.suptitle(
    "029 step2 carving: descending-chain profile + Steiner breach-around (source nodes immutable)",
    fontsize=12,
)
fig.tight_layout()
fig.savefig(sys.argv[1], dpi=110)
print(f"wrote {sys.argv[1]}", file=sys.stderr)
