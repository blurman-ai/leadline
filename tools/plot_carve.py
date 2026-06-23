#!/usr/bin/env python3
"""Гейт carving тальвегов (029): профиль глубины вдоль каналов. ТОЛЬКО рисование.
Вход stdin: блоки REAL/BARRIER из carve_gate; каждый CHAIN n + n строк "s orig target violated".
argv[1]=out.png. Глубина вниз (морская конвенция: глубже = ниже)."""
import sys
import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt


def read_block(lines, i):
    """Прочитать 'TAG count', вернуть (count, список цепочек, новый i)."""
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
            ax.scatter(vx, vy, c="red", s=40, zorder=5, label="ложный барьер")
    ax.invert_yaxis()  # глубже = ниже
    ax.set_xlabel("длина вдоль тальвега, м")
    ax.set_ylabel("глубина, м")
    ax.set_title(f"{title}\n(серое — исходная, синее — монотонная огибающая; нарушений={nviol})")
    h, labels = ax.get_legend_handles_labels()
    if labels:
        seen = dict(zip(labels, h))
        ax.legend(seen.values(), seen.keys(), loc="best")


draw(axes[0], real, "Каналы аналитического дна (carving)")
draw(axes[1], barrier, "Канал с внесённым ложным барьером (диагностика)")
draw(axes[2], st_before, "Steiner ДО: bent-канал, барьер на узле")
draw(axes[3], st_after, "Steiner ПОСЛЕ: обход s1→s2 минует узел (барьер устранён)")
fig.suptitle(
    "029 шаг2 carving: descending-chain профиль + Steiner breach-around (исходные узлы immutable)",
    fontsize=12,
)
fig.tight_layout()
fig.savefig(sys.argv[1], dpi=110)
print(f"wrote {sys.argv[1]}", file=sys.stderr)
