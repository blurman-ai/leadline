"""Generate 11 storyboard panels (1280x720) and a contact sheet for demo #259.

All geometry and metrics come directly from real repository outputs:
- US5AK1NB.000 (NOAA S-57 chart, Lituya Bay)
- scene.npz / forms.npz / forms.txt (engine export, branch t/259-demo)
- d_US5AK1NB_three.txt vs d_US5AK1NB_i.txt (before/after #301/#302)
- log.txt (git commit history)

No vendor, model, company, or person names are drawn on any panel.
"""

from __future__ import annotations

import collections
import datetime as dt
import os
import sys
import warnings

warnings.filterwarnings("ignore")

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection
from matplotlib.colors import LinearSegmentedColormap
from matplotlib.patches import FancyBboxPatch
from matplotlib.tri import LinearTriInterpolator, Triangulation
import numpy as np
import pyogrio
from PIL import Image

# Paths (run from data/demo259/board or pass output dir as argv[1])
BOARD_DIR = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else ".")
DEMO_DIR = os.path.abspath(os.path.join(BOARD_DIR, ".."))
REPO_ROOT = os.path.abspath(os.path.join(DEMO_DIR, "..", ".."))

SCENE_PATH = os.path.join(DEMO_DIR, "film4", "scene.npz")
FORMS_PATH = os.path.join(DEMO_DIR, "film4", "forms.npz")
CHART_PATH = os.path.join(DEMO_DIR, "sites", "lituya", "source", "US5AK1NB.000")
INFL_DIR = os.path.join(REPO_ROOT, "scratch", "view3d", "infl")
LOG_PATH = os.path.join(BOARD_DIR, "log.txt")

# Palette
BG = "#0b141c"
PANEL = "#101e29"
INK = "#e8eef2"
MUTED = "#98acb8"
SND = "#e7c379"
ISO = "#eb588a"
GOOD = "#4fb3d9"
BAD = "#ff6a3d"
ACCENT = "#ff9a3c"
GREEN = "#4e9f67"
YELLOW = "#d9b44a"
RED = "#c8543a"

plt.rcParams.update(
    {
        "font.family": ["DejaVu Sans", "Lato"],
        "text.color": INK,
        "axes.labelcolor": INK,
        "xtick.color": MUTED,
        "ytick.color": MUTED,
        "axes.edgecolor": "#354754",
    }
)


def new_fig(bg: str = BG, full_axes: bool = True):
    fig = plt.figure(figsize=(12.8, 7.2), dpi=100, facecolor=bg)
    ax = None
    if full_axes:
        ax = fig.add_axes([0, 0, 1, 1], facecolor=bg)
        ax.set_xticks([])
        ax.set_yticks([])
        for s in ax.spines.values():
            s.set_visible(False)
    return fig, ax


def save(fig, idx: int) -> str:
    out = os.path.join(BOARD_DIR, f"p{idx:02d}.png")
    fig.savefig(out, dpi=100, facecolor=fig.get_facecolor())
    plt.close(fig)
    print(f"wrote {out}")
    return out


def title_block(fig, title: str, subtitle: str = "", badge: str = "", color: str = INK, bg_box: str | None = None):
    kw = dict(bbox=dict(fc=bg_box, ec="none", alpha=0.88, pad=4)) if bg_box else {}
    fig.text(0.032, 0.935, title, fontsize=24, weight="bold", color=color, va="top", **kw)
    if subtitle:
        fig.text(0.032, 0.868, subtitle, fontsize=13.5, color=color, alpha=0.86, va="top", linespacing=1.35, **kw)
    if badge:
        fig.text(
            0.968,
            0.935,
            badge,
            fontsize=10.5,
            color=MUTED if bg_box is None else color,
            ha="right",
            va="top",
            bbox=dict(fc=PANEL if bg_box is None else bg_box, ec="#354754", lw=1, boxstyle="round,pad=0.35", alpha=0.9),
        )


def footer(fig, text: str, color: str = MUTED, bg_box: str | None = None):
    kw = dict(bbox=dict(fc=bg_box, ec="none", alpha=0.86, pad=3)) if bg_box else {}
    fig.text(0.032, 0.035, text, fontsize=10.2, color=color, va="bottom", **kw)


def frame(ax, cx: float, cy: float, half_h: float):
    ax.set_xlim(cx - half_h * 16 / 9, cx + half_h * 16 / 9)
    ax.set_ylim(cy - half_h, cy + half_h)
    ax.set_aspect("equal")


def load_enc(layer: str, mx: float, my: float, lo: float, la: float):
    g = pyogrio.read_dataframe(CHART_PATH, layer=layer)
    if len(g):
        g["geometry"] = g.geometry.affine_transform([mx, 0, 0, my, -lo * mx, -la * my])
    return g


def build_cotan_graph(pts: np.ndarray, tris: np.ndarray):
    """Build undirected edge list with symmetric cotangent weights (clamped >= 0)."""
    edge_w: dict[tuple[int, int], float] = {}
    for a, b, c in tris:
        pa, pb, pc = pts[a], pts[b], pts[c]
        for u, v, opp in ((a, b, c), (b, c, a), (c, a, b)):
            d1 = pts[u] - pts[opp]
            d2 = pts[v] - pts[opp]
            cross = abs(d1[0] * d2[1] - d1[1] * d2[0])
            if cross < 1e-12:
                cot = 0.0
            else:
                cot = 0.5 * (d1[0] * d2[0] + d1[1] * d2[1]) / cross
            if cot < 0.0:
                cot = 0.0
            key = (int(u), int(v)) if u < v else (int(v), int(u))
            edge_w[key] = edge_w.get(key, 0.0) + max(cot, 1e-4)
    edges = np.array(list(edge_w.keys()), dtype=np.int64)
    weights = np.array(list(edge_w.values()), dtype=np.float64)
    return edges, weights


def compute_orientation_field(pts: np.ndarray, tris: np.ndarray, iso_segs: np.ndarray, iters: int = 40):
    """Exact mirror of initContourOrientation + diffuseOrientation in tension_surface.cpp.

    Initializes double-angle tangent (cos 2theta, sin 2theta) on vertices touching charted contour
    segments and diffuses for 40 Jacobi iterations over the TIN cotangent graph.
    """
    from scipy.spatial import cKDTree

    n = len(pts)
    c2 = np.zeros(n, dtype=np.float64)
    s2 = np.zeros(n, dtype=np.float64)
    pinned = np.zeros(n, dtype=bool)

    tree = cKDTree(pts)
    p0 = iso_segs[:, 0, :]
    p1 = iso_segs[:, 1, :]
    d0, i0 = tree.query(p0, distance_upper_bound=1.0)
    d1, i1 = tree.query(p1, distance_upper_bound=1.0)

    dx = p1[:, 0] - p0[:, 0]
    dy = p1[:, 1] - p0[:, 1]
    d2 = dx * dx + dy * dy
    ok = np.isfinite(d0) & np.isfinite(d1) & (d2 > 1e-12)
    ux = (dx[ok] * dx[ok] - dy[ok] * dy[ok]) / d2[ok]
    uy = (2.0 * dx[ok] * dy[ok]) / d2[ok]
    np.add.at(c2, i0[ok], ux)
    np.add.at(s2, i0[ok], uy)
    np.add.at(c2, i1[ok], ux)
    np.add.at(s2, i1[ok], uy)
    pinned[i0[ok]] = True
    pinned[i1[ok]] = True

    r = np.hypot(c2, s2)
    nz = pinned & (r > 1e-12)
    c2[nz] /= r[nz]
    s2[nz] /= r[nz]

    edges, w = build_cotan_graph(pts, tris)
    u, v = edges[:, 0], edges[:, 1]
    wsum = np.zeros(n, dtype=np.float64)
    np.add.at(wsum, u, w)
    np.add.at(wsum, v, w)
    free = (~pinned) & (wsum > 1e-12)

    for _ in range(iters):
        nc = np.zeros(n, dtype=np.float64)
        ns = np.zeros(n, dtype=np.float64)
        np.add.at(nc, u, w * c2[v])
        np.add.at(ns, u, w * s2[v])
        np.add.at(nc, v, w * c2[u])
        np.add.at(ns, v, w * s2[u])
        c2[free] = nc[free] / wsum[free]
        s2[free] = ns[free] / wsum[free]

    return c2, s2, pinned


def dump_mesh(path: str):
    with open(path, "r", encoding="utf-8") as fh:
        def read_block():
            n, m = map(int, fh.readline().split())
            verts = np.array([fh.readline().split() for _ in range(n)], dtype=float)
            faces = np.array([fh.readline().split() for _ in range(m)], dtype=int)
            return verts, faces

        return read_block(), read_block()


def main():
    D = np.load(SCENE_PATH)
    F = np.load(FORMS_PATH)
    V, T = D["v_on"], D["f_on"]
    N, NT = D["v_naive"], D["f_naive"]
    tri = Triangulation(V[:, 0], V[:, 1], T)
    nt = Triangulation(N[:, 0], N[:, 1], NT)
    mx, my, lo, la = 57978.06128275465, 111320.0, -137.7, 58.575

    saved: list[str] = []

    # ── P01: Real nautical chart (drawn by us from S-57) ───────────────────────
    paper = "#f4f1e6"
    ink_dark = "#1c2a33"
    fig, ax = new_fig(bg=paper)
    dep = load_enc("DEPARE", mx, my, lo, la)
    dep_col = lambda d: "#b9d79a" if d < 0 else "#8fc3e8" if d < 5.4 else "#b5d8f0" if d < 9.1 else "#d6e9f6" if d < 18.2 else "#ffffff"
    dep.plot(ax=ax, color=[dep_col(d) for d in dep.DRVAL1], aspect="equal", zorder=1)
    lnd = load_enc("LNDARE", mx, my, lo, la)
    lnd_poly = lnd[lnd.geom_type.str.contains("Polygon")]
    if len(lnd_poly):
        lnd_poly.plot(ax=ax, color="#f0dda6", aspect="equal", zorder=2)
    load_enc("DEPCNT", mx, my, lo, la).plot(ax=ax, color="#52789c", lw=0.85, aspect="equal", zorder=3)
    load_enc("COALNE", mx, my, lo, la).plot(ax=ax, color="#222222", lw=1.1, aspect="equal", zorder=4)
    nav = load_enc("NAVLNE", mx, my, lo, la)
    if len(nav):
        nav.plot(ax=ax, color="#8a2be2", lw=1.6, ls="--", aspect="equal", zorder=5)
    rocks = load_enc("UWTROC", mx, my, lo, la)
    ax.plot(rocks.geometry.x, rocks.geometry.y, "+", color="#3d3d3d", ms=3.8, mew=0.65, zorder=5)
    obstr = load_enc("OBSTRN", mx, my, lo, la)
    op = obstr[obstr.geom_type == "Point"]
    if len(op):
        ax.plot(op.geometry.x, op.geometry.y, "x", color="#7a4c1d", ms=3.6, mew=0.65, zorder=5)
    for x, y, z in D["snd"]:
        lbl = f"{int(z)}" if z >= 31 else f"{z:.1f}"
        ax.text(x, y, lbl, fontsize=5.8, color="#1f2930", ha="center", va="center", zorder=6, clip_on=True)
    sbd = load_enc("SBDARE", mx, my, lo, la)
    natsur_lbl = {1: "M", 2: "Cy", 3: "Si", 4: "S", 5: "St", 6: "G", 7: "P", 8: "Cb", 9: "R", 14: "Co", 17: "Sh"}
    sbd_pts = sbd[sbd.geom_type == "Point"]
    for _, row in sbd_pts.iterrows():
        raw = row.get("NATSUR", None)
        if raw is None:
            continue
        vals = list(raw) if isinstance(raw, (list, tuple, np.ndarray)) else [raw]
        tag = "".join(natsur_lbl.get(int(v), "") for v in vals if v is not None and str(v).isdigit())
        if tag:
            ax.text(row.geometry.x, row.geometry.y - 45, tag, fontsize=5.2, color="#5a4f38", ha="center", zorder=6, clip_on=True)
    lights = load_enc("LIGHTS", mx, my, lo, la)
    ax.plot(lights.geometry.x, lights.geometry.y, "*", color="#b0208f", ms=12, zorder=7)
    for lyr in ("LNDRGN", "SEAARE"):
        g = load_enc(lyr, mx, my, lo, la)
        for _, row in g.iterrows():
            nm = row.get("OBJNAM", "")
            if nm:
                c = row.geometry.representative_point()
                ax.text(c.x, c.y, nm, fontsize=10.5, style="italic", ha="center", color="#2d3b44", zorder=8, clip_on=True)
    frame(ax, 4150, 4650, 4400)
    title_block(
        fig,
        "S-57 chart US5AK1NB — Lituya Bay",
        "114 LNDARE · 51 DEPARE · 82 DEPCNT · 340 UWTROC · 110 OBSTRN · 4 LIGHTS · 1 NAVLNE · 692 soundings",
        badge="MAIN · 01",
        color=ink_dark,
        bg_box=paper,
    )
    footer(fig, "Drawn directly from public NOAA S-57 data by our script. Advisory only — never for navigation.", color=ink_dark, bg_box=paper)
    saved.append(save(fig, 1))

    # ── P02: Stripped chart input ──────────────────────────────────────────────
    fig, ax = new_fig()
    ax.fill(*D["whole"].T, color="#12303f", zorder=1)
    ax.add_collection(LineCollection(D["iso"], colors=ISO, lw=1.45, zorder=2))
    ax.add_collection(LineCollection(D["shore"], colors="#9aa39b", lw=1.0, zorder=3))
    ax.scatter(*D["snd"][:, :2].T, s=13, color=SND, zorder=4)
    frame(ax, 4150, 4650, 4400)
    title_block(
        fig,
        "What the engine actually receives",
        "692 exact soundings · 7 contour levels (pink) · shoreline.\nBetween them, the chart gives zero heights.",
        badge="MAIN · 02",
    )
    footer(fig, "Original chart vertices and depths stay exact and pinned throughout the pipeline.")
    saved.append(save(fig, 2))

    # ── P03: Plain triangulation + 92 dams ─────────────────────────────────────
    dams = D["dams"]
    seg = N[dams]
    L = np.hypot(*(seg[:, 1, :2] - seg[:, 0, :2]).T)
    fig, ax = new_fig()
    ax.tripcolor(nt, N[:, 2], cmap="Blues", vmin=-60, vmax=150, shading="gouraud")
    ax.triplot(nt, color="#e3eef4", lw=0.35, alpha=0.5)
    ax.add_collection(LineCollection(seg[:, :, :2], colors=BAD, lw=2.3, zorder=4))
    ax.add_collection(LineCollection(D["shore"], colors="#cfc6ae", lw=1.25, zorder=5))
    frame(ax, 4800, 6100, 2650)
    title_block(
        fig,
        "Plain triangulation fails across the channel",
        f"{len(dams)} edges run bank-to-bank (coral red). Each one is a false dam.\nLongest dam edge: {L.max():.0f} m · median: {np.median(L):.0f} m.",
        badge="MAIN · 03",
        bg_box=BG,
    )
    footer(fig, "Source: v_naive / f_naive and dams array in data/demo259/film4/scene.npz.", color=INK, bg_box=BG)
    saved.append(save(fig, 3))

    # ── P04: Cross section across the deepest dam ──────────────────────────────
    itn = LinearTriInterpolator(nt, N[:, 2])
    ito = LinearTriInterpolator(tri, V[:, 2])
    best = None
    for i in range(len(seg)):
        t = np.linspace(0, 1, 250)[:, None]
        q = seg[i, 0, :2] * (1 - t) + seg[i, 1, :2] * t
        o = ito(*q.T).filled(np.nan)
        n_ = itn(*q.T).filled(np.nan)
        if np.isfinite(o).mean() > 0.95:
            gap = float(np.nanmax(o - n_))
            if best is None or gap > best[0]:
                best = (gap, i)
    gap, idx = best
    A, B = seg[idx, 0, :2], seg[idx, 1, :2]
    u = (B - A) / np.hypot(*(B - A))
    A2, B2 = A - u * 250, B + u * 250
    s = np.linspace(0, np.hypot(*(B2 - A2)), 700)
    q = A2 + np.outer(s, u)
    zn = itn(*q.T).filled(np.nan)
    zo = ito(*q.T).filled(np.nan)

    fig, _ = new_fig(full_axes=False)
    ax = fig.add_axes([0.075, 0.14, 0.60, 0.62], facecolor=PANEL)
    ax.fill_between(s, zo, np.nanmax(zo) * 1.12, color="#193d50", alpha=0.9)
    ax.plot(s, zo, color=GOOD, lw=3.0, label="This engine")
    ax.plot(s, zn, color=BAD, lw=2.4, ls="--", label="Plain triangulation")
    ax.set_ylim(np.nanmax(zo) * 1.12, -5)
    ax.set_xlabel("Distance along cross-section (m)", fontsize=12)
    ax.set_ylabel("Depth (m)", fontsize=12)
    ax.spines["top"].set_visible(False)
    ax.spines["right"].set_visible(False)
    k = int(np.nanargmax(zo))
    ax.annotate(f"channel cut: +{gap:.1f} m deeper than dam", (s[k], zo[k]), xytext=(-125, 22), textcoords="offset points", ha="center", color=GOOD, fontsize=11.0, weight="bold", arrowprops=dict(arrowstyle="->", color=GOOD, lw=1.2))
    ax.legend(frameon=False, fontsize=11.5, loc="lower right")

    mm = fig.add_axes([0.71, 0.21, 0.255, 0.49], facecolor=BG)
    mm.tripcolor(tri, V[:, 2], cmap="Blues", vmin=-60, vmax=150, shading="gouraud")
    mm.plot([A2[0], B2[0]], [A2[1], B2[1]], color="#ffffff", lw=2.8)
    mm.add_collection(LineCollection(D["shore"], colors="#cfc6ae", lw=0.8))
    c = 0.5 * (A2 + B2)
    mm.set_xlim(c[0] - 1500, c[0] + 1500)
    mm.set_ylim(c[1] - 1500, c[1] + 1500)
    mm.set_aspect("equal")
    mm.set_xticks([])
    mm.set_yticks([])
    mm.set_title("Section location", fontsize=11, color=MUTED, pad=6)

    title_block(
        fig,
        "Cross-section across a channel dam",
        f"Dam edge length {L[idx]:.0f} m · maximum depth difference {gap:.1f} m.",
        badge="MAIN · 04",
    )
    footer(fig, "Real profile sampled from v_naive/f_naive vs v_on/f_on along the dam with largest vertical gap.")
    saved.append(save(fig, 4))

    # ── P05: Real anisotropic orientation field (Merwade 2006) ─────────────────
    c2, s2, pinned = compute_orientation_field(N[:, :2], NT, D["iso"], iters=40)
    theta = 0.5 * np.arctan2(s2, c2)
    coh = np.hypot(c2, s2)
    fig, ax = new_fig()
    X, Y, H = 4850, 6500, 1250
    ax.tripcolor(nt, N[:, 2], cmap="Blues", vmin=-40, vmax=150, shading="gouraud", alpha=0.85)
    ax.add_collection(LineCollection(D["iso"], colors=ISO, lw=1.6, alpha=0.9, zorder=3))
    ax.add_collection(LineCollection(D["shore"], colors="#cfc6ae", lw=1.0, zorder=3))
    mask = (np.abs(N[:, 0] - X) < H * 16 / 9) & (np.abs(N[:, 1] - Y) < H) & (coh > 0.08)
    idx_free = np.where(mask & ~pinned)[0]
    idx_pin = np.where(mask & pinned)[0]

    def make_sticks(idxs, half_len):
        dx = np.cos(theta[idxs]) * half_len
        dy = np.sin(theta[idxs]) * half_len
        return np.stack([np.c_[N[idxs, 0] - dx, N[idxs, 1] - dy], np.c_[N[idxs, 0] + dx, N[idxs, 1] + dy]], axis=1)

    if len(idx_free):
        ax.add_collection(LineCollection(make_sticks(idx_free, 42.0), colors="#ffe08a", lw=1.25, alpha=0.9, zorder=4))
    if len(idx_pin):
        ax.add_collection(LineCollection(make_sticks(idx_pin, 26.0), colors="#ffffff", lw=1.0, alpha=0.65, zorder=5))
    frame(ax, X, Y, H)
    title_block(
        fig,
        "Anisotropic orientation field (Merwade et al. 2006)",
        "Double-angle tangent (cos 2θ, sin 2θ) seeded on charted contours (white)\nand diffused 40 steps over the TIN cotangent graph (gold).",
        badge="MAIN · 05",
        bg_box=BG,
    )
    footer(fig, "Exact Python replay of initContourOrientation + diffuseOrientation in src/interpolate/tension_surface.cpp (lines 1201–1255, 1380–1385).", color=INK, bg_box=BG)
    saved.append(save(fig, 5))

    # ── P06: Classifier & its evidence ─────────────────────────────────────────
    fig, ax = new_fig()
    cx, cy, hh = 2130, 5190, 240
    ax.tripcolor(nt, N[:, 2], cmap="Blues", vmin=-3, vmax=28, shading="gouraud")
    ax.add_collection(LineCollection(D["iso"], colors=ISO, lw=2.0, zorder=2))
    near_snd = D["snd"][np.hypot(D["snd"][:, 0] - cx, D["snd"][:, 1] - cy) < 600]
    for x, y, z in near_snd:
        ax.plot(x, y, "o", color=SND, ms=6.5, zorder=4)
        ax.text(x + 6, y + 6, f"{z:g}", color=SND, fontsize=11, weight="bold", zorder=5, clip_on=True)
    for sp_idx in range(len(F["spots"])):
        ow = F["ring"][F["owner"] == sp_idx]
        if len(ow):
            is_cand = bool(F["spots"][sp_idx, 4])
            ax.add_collection(
                LineCollection(
                    ow[:, :, :2],
                    colors=ACCENT,
                    lw=3.8,
                    linestyles="--" if is_cand else "-",
                    zorder=5,
                )
            )
    ax.text(2056, 5266, "OBJ 3", color="#ffffff", fontsize=9.5, ha="center", weight="bold", bbox=dict(fc=BG, ec=ACCENT, alpha=0.85, pad=2))
    ax.text(2128, 5212, "OBJ 4 (?)", color="#ffffff", fontsize=9.5, ha="center", weight="bold", bbox=dict(fc=BG, ec=ACCENT, ls="--", alpha=0.85, pad=2))
    ax.text(2238, 5176, "OBJ 5", color="#ffffff", fontsize=9.5, ha="center", weight="bold", bbox=dict(fc=BG, ec=ACCENT, alpha=0.85, pad=2))
    frame(ax, cx + 115, cy, hh)

    # Evidence cards directly from forms.txt
    card1 = (
        "OBJECT 3 / 5  (solid ring)\n"
        "kind = Bank   state = Anchored\n"
        "evidence = SourceExtremum\n"
        "conf = 0.85   level = 9.1 m\n"
        "sounding = 133 / 160 (7.3 m)\n"
        "ring = 24 / 30 edges"
    )
    card2 = (
        "OBJECT 4  (dashed ring)\n"
        "kind = Bank   state = Candidate\n"
        "evidence = ClosedContourContainment\n"
        "conf = 0.50   level = 9.1 m\n"
        "sounding = -1 (none inside)\n"
        "ring = 28 edges"
    )
    fig.text(0.675, 0.59, card1, fontsize=11.3, family="monospace", linespacing=1.55, va="center", bbox=dict(boxstyle="round,pad=0.65", fc=PANEL, ec=ACCENT, lw=1.8, alpha=0.95))
    fig.text(0.675, 0.29, card2, fontsize=11.3, family="monospace", linespacing=1.55, va="center", bbox=dict(boxstyle="round,pad=0.65", fc=PANEL, ec=ACCENT, ls="--", lw=1.8, alpha=0.95))
    title_block(
        fig,
        "Landform classifier shows its evidence",
        "Same closed 9.1 m contour: anchored when a sounding confirms it,\ncandidate only when no sounding sits inside.",
        badge="MAIN · 06",
        bg_box=BG,
    )
    footer(fig, "Fields verbatim from OBJECT lines in data/demo259/film4/forms.txt and rings in forms.npz.", color=INK, bg_box=BG)
    saved.append(save(fig, 6))

    # ── P07: Before / After fixes (#301 / #302) ────────────────────────────────
    old_m = dump_mesh(os.path.join(INFL_DIR, "d_US5AK1NB_three.txt"))
    new_m = dump_mesh(os.path.join(INFL_DIR, "d_US5AK1NB_i.txt"))
    fig, _ = new_fig(full_axes=False)
    cases = (
        (3362, 6606, 44, 1, "Contour end\n(3362, 6606)\n#302 line-end fix"),
        (6444, 6609, 98, 5, "Teeth beside a\nlong side\n(6444, 6609)"),
    )
    for r, (x, y, h, lv, desc) in enumerate(cases):
        for c, (label, (W, U)) in enumerate((("before (#301/#302)", old_m[1]), ("after (now)", new_m[1]))):
            ax = fig.add_axes([0.275 + c * 0.355, 0.455 - r * 0.38, 0.335, 0.335], facecolor="#12303f")
            cent = W[U[:, :3]][:, :, :2].mean(1)
            sub = U[(np.abs(cent[:, 0] - x) < h * 2.2) & (np.abs(cent[:, 1] - y) < h * 1.4) & (U[:, 3] == 0)][:, :3]
            t2 = Triangulation(W[:, 0], W[:, 1], sub)
            ax.tripcolor(t2, W[:, 2], cmap="Blues", shading="gouraud")
            ax.tricontour(t2, W[:, 2], levels=np.arange(0, 150, lv), colors="#08263a", linewidths=1.65)
            ax.add_collection(LineCollection(D["iso"], colors=ISO, lw=2.2))
            ax.set_xlim(x - h * 1.35, x + h * 1.35)
            ax.set_ylim(y - h, y + h)
            ax.set_xticks([])
            ax.set_yticks([])
            ax.text(0.03, 0.93, label, transform=ax.transAxes, fontsize=11.5, color="#08263a", weight="bold", va="top", bbox=dict(fc="w", ec="none", alpha=0.82, pad=2.5))
        fig.text(0.035, 0.62 - r * 0.38, desc, fontsize=13.5, linespacing=1.45, va="center", color=INK)
    title_block(
        fig,
        "Defects fixed — before & after on Lituya Bay",
        "Real output comparison: d_US5AK1NB_three.txt vs d_US5AK1NB_i.txt.\nOpen item: sharp kink near end of 5.4 m charted contour (close to 9.1 m).",
        badge="MAIN · 07",
    )
    footer(fig, "Pink: charted S-57 contours (immutable). Dark blue: computed intermediate isobaths.")
    saved.append(save(fig, 7))

    # ── P08: Confidence on a small patch only ──────────────────────────────────
    fig, ax = new_fig()
    X, Y, H = 2150, 4500, 420
    cm = LinearSegmentedColormap.from_list("conf", [RED, YELLOW, GREEN])
    ax.tripcolor(tri, F["conf"], cmap=cm, vmin=0, vmax=1, shading="gouraud")
    ax.add_collection(LineCollection(D["iso"], colors="#ffffff", lw=2.0, alpha=0.95, zorder=3))
    q = D["snd"][(np.abs(D["snd"][:, 0] - X) < 820) & (np.abs(D["snd"][:, 1] - Y) < 460)]
    for x, y, z in q:
        ax.plot(x, y, "o", color="#10202b", ms=6.2, zorder=4)
        ax.text(x + 9, y + 9, f"{z:g}", fontsize=11.5, color="#10202b", weight="bold", zorder=5, clip_on=True)
    frame(ax, X, Y, H)
    title_block(
        fig,
        "Confidence on a small patch (not full bay)",
        "Every depth-bearing output carries an explicit trust value.\nFull-bay stats: measured 4% · bounded 48% · assumed 49%.",
        badge="MAIN · 08",
        bg_box=BG,
    )
    footer(fig, "Green: near a charted sounding · Yellow: held between charted contours · Red: wide gap / assumption.", color=INK, bg_box=BG)
    saved.append(save(fig, 8))

    # ── P09: Honest accuracy guard (Part B — Closing) ──────────────────────────
    fig, _ = new_fig(full_axes=False)
    ax = fig.add_axes([0.11, 0.25, 0.42, 0.44], facecolor=PANEL)
    labels = ["Plain\ntriangulation", "This engine\n(geomorphology)"]
    vals = [1.93, 1.92]
    bars = ax.bar(labels, vals, color=[MUTED, GOOD], width=0.52)
    ax.set_ylim(0, 2.55)
    ax.set_ylabel("Median depth error (m)", fontsize=12)
    ax.spines["top"].set_visible(False)
    ax.spines["right"].set_visible(False)
    for b, v in zip(bars, vals):
        ax.text(b.get_x() + b.get_width() / 2, v + 0.06, f"{v:.2f} m", ha="center", fontsize=14, weight="bold", color=INK)

    notes = (
        "What we DO claim:\n"
        "• Zero chart vertex / depth modification\n"
        "• 92 bank-to-bank channel dams removed\n"
        "• Smooth intermediate isobaths with\n"
        "  explicit evidence & confidence\n\n"
        "What we DO NOT claim:\n"
        "• Higher depth accuracy than plain TIN\n"
        "• Navigational authority (advisory only)\n"
        "• B-Rep, NURBS, or general booleans"
    )
    fig.text(0.585, 0.47, notes, fontsize=13.5, linespacing=1.6, va="center", bbox=dict(boxstyle="round,pad=0.8", fc=PANEL, ec="#354754", lw=1.5))
    title_block(
        fig,
        "Honest accuracy guard on Lituya Bay",
        "Median error against held-out survey is essentially unchanged (1.92 m vs 1.93 m).\nDepth error is a guard, not the headline.",
        badge="PART B · 09",
    )
    footer(fig, "Advisory illustration only. Sparse charts constrain shape and bounds, not hidden sub-grid relief.")
    saved.append(save(fig, 9))

    # ── P10: Verified public-method references (Part B — Closing) ──────────────
    fig, _ = new_fig(full_axes=False)
    refs_left = [
        ("Exact predicates", "Shewchuk (1997) — Adaptive precision\nfloating-point arithmetic & robust predicates"),
        ("Triangulation & flips", "Lawson (1977) — Software for C¹ surface\ninterpolation (local edge legalization)"),
        ("Steiner refinement", "Ruppert (1995); Shewchuk (2002) —\nDelaunay refinement for mesh quality"),
        ("Discrete Laplacian", "Pinkall & Polthier (1993) — Cotangent weights;\nWardetzky et al. (2007) — Linear precision"),
        ("Anisotropic smoothing", "Merwade et al. (2006) — Along-strike\nanisotropic river/channel interpolation"),
    ]
    refs_right = [
        ("Terrain morphometry", "Wood (1996); Evans (1979); Zevenbergen &\nThorne (1987) — Curvature & landform classes"),
        ("Flow on terrain", "Tarboton (1997) — D-infinity / per-facet\nflow direction adapted to TIN"),
        ("Drainage enforcement", "Hutchinson (1989) — ANUDEM concept\n(streamlines + spot heights)"),
        ("Contour profiles", "Hormann, Spinello & Schröder (2003) —\nC¹ contour profiles (strip prior)"),
        ("Confidence / uncertainty", "Heuvelink & Pebesma (2002);\nAmante & Eakins (2016)"),
    ]
    for col_idx, group in enumerate((refs_left, refs_right)):
        x0 = 0.045 + col_idx * 0.475
        for i, (tag, body) in enumerate(group):
            y0 = 0.72 - i * 0.135
            box = FancyBboxPatch((x0, y0 - 0.045), 0.44, 0.105, boxstyle="round,pad=0.012", fc=PANEL, ec="#2c4150", lw=1.1, transform=fig.transFigure)
            fig.patches.append(box)
            fig.text(x0 + 0.015, y0 + 0.032, tag, fontsize=11.5, weight="bold", color=GOOD, va="center")
            fig.text(x0 + 0.015, y0 - 0.010, body, fontsize=10.3, color=INK, va="center", linespacing=1.32)

    title_block(
        fig,
        "Clean-room public-method foundation",
        "Every entry below is verified in DECISIONS.md and docs/refs/*_DIGEST.md. Permissive licenses only (no CGAL).",
        badge="PART B · 10",
    )
    footer(fig, "Only published, citable methods and public hydrographic data (NOAA S-57).")
    saved.append(save(fig, 10))

    # ── P11: Development timeline by phase (NO vendor/model/person names) ──────
    rows = [r.split("|", 2) for r in open(LOG_PATH, encoding="utf-8").read().split("\x01")[1:]]
    day_counts = collections.Counter(d for d, _, _ in rows)
    days = sorted(day_counts)
    gap_idx = days.index("2026-11-30")

    def phase_of(day: str) -> str:
        if day <= "2026-06-27":
            return "Triangulation & exact predicates"
        if day <= "2026-07-21":
            return "Early landforms & sparse tests"
        if day <= "2026-12-06":
            return "Point insertion & local repair"
        if day <= "2026-12-14":
            return "Spline surface & anisotropy"
        if day <= "2026-12-21":
            return "Landform classifier"
        return "Channels, confidence & smooth contours"

    phase_colors = {
        "Triangulation & exact predicates": "#4fb3d9",
        "Early landforms & sparse tests": "#6c8ea4",
        "Point insertion & local repair": "#d9a25f",
        "Spline surface & anisotropy": "#7cb88b",
        "Landform classifier": "#a98be0",
        "Channels, confidence & smooth contours": "#eb588a",
    }

    fig, _ = new_fig(full_axes=False)
    ax = fig.add_axes([0.055, 0.21, 0.90, 0.46], facecolor=BG)
    xs = np.arange(len(days))
    for i, d in enumerate(days):
        ph = phase_of(d)
        ax.bar(i, day_counts[d], color=phase_colors[ph], width=0.82)
    ax.axvline(gap_idx - 0.5, color="#9ab0bd", ls=":", lw=1.6)
    ax.text(gap_idx - 0.5, max(day_counts.values()) * 0.94, "  132-day pause\n  (Jul 21 → Nov 30)", fontsize=10, color=MUTED, va="top", ha="left")
    ax.set_xlim(-0.6, len(days) - 0.4)
    ax.set_xticks([0, gap_idx, len(days) - 1])
    ax.set_xticklabels(["19 Jun 2026", "30 Nov 2026", "27 Dec 2026"], fontsize=12)
    ax.set_ylabel("Commits / day", fontsize=11.5)
    ax.spines["top"].set_visible(False)
    ax.spines["right"].set_visible(False)

    # Legend by phase only (no agent/model/company names)
    handles = [plt.Rectangle((0, 0), 1, 1, color=c) for c in phase_colors.values()]
    ax.legend(handles, list(phase_colors.keys()), ncol=3, frameon=False, fontsize=10.4, loc="upper left", bbox_to_anchor=(0.0, 1.19))

    title_block(
        fig,
        f"{len(days)} working days · {len(rows)} commits · 211 completed tickets",
        "Built solo with AI agents (~200 sessions; partial token logs only — labeled 'at least').\nGrouped by engineering phase.",
        badge="PART B · 11",
    )
    footer(fig, "Source: git log snapshot in data/demo259/board/log.txt (no names of people, models, or companies).")
    saved.append(save(fig, 11))

    # ── Contact sheet ──────────────────────────────────────────────────────────
    cols, rows_n = 3, 4
    tw, th, pad = 640, 360, 12
    sheet = Image.new("RGB", (cols * tw + (cols + 1) * pad, rows_n * th + (rows_n + 1) * pad), (11, 20, 28))
    for i, path in enumerate(saved):
        im = Image.open(path).convert("RGB").resize((tw, th), Image.Resampling.LANCZOS)
        cx_i = i % cols
        cy_i = i // cols
        sheet.paste(im, (pad + cx_i * (tw + pad), pad + cy_i * (th + pad)))
    sheet_path = os.path.join(BOARD_DIR, "sheet.jpg")
    sheet.save(sheet_path, quality=90)
    print(f"wrote {sheet_path}")


if __name__ == "__main__":
    main()
