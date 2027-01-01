"""Flat S-52 Day nautical chart renderer for the navigation film (#259).

Every colour and font path is imported from tools/film/style.py so shot scripts
hold no colour literals and no font paths of their own. Zero drop shadows under
chart fills, masks or contours; continuous coastline extracted from the boundary
edges of the water mesh plus charted zero-level segments.
"""
from __future__ import annotations

import csv
import json
import math
import os
import sys
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.patheffects as pe
import matplotlib.pyplot as plt
import matplotlib.tri as mtri
from matplotlib.collections import LineCollection, PolyCollection
from matplotlib.colors import LinearSegmentedColormap
from matplotlib.patches import Circle
from matplotlib import font_manager
import numpy as np
from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from style import CONF, FONT, FT, PLACE, S52

W, H = 1920, 1080
DPI = 100

FONT_REG = FONT.format("Regular")
FONT_BOLD = FONT.format("Bold")
FONT_SEMI = FONT.format("Semibold")

for _fp in (FONT_REG, FONT_BOLD, FONT_SEMI):
    if os.path.exists(_fp):
        font_manager.fontManager.addfont(_fp)


def font(path: str, size: int) -> ImageFont.FreeTypeFont:
    return ImageFont.truetype(path, size)


def rgba(hex_color: str, alpha: int = 255) -> tuple[int, int, int, int]:
    h = hex_color.lstrip("#")
    return (int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16), alpha)


def clean_ax(ax, xlim, ylim, facecolor: str) -> None:
    ax.set_facecolor(facecolor)
    ax.set_xlim(*xlim)
    ax.set_ylim(*ylim)
    ax.set_aspect("equal")
    ax.set_xticks([])
    ax.set_yticks([])
    for sp in ax.spines.values():
        sp.set_visible(False)


def clip_tris_above(tri_xy: np.ndarray, tri_z: np.ndarray, level: float) -> list[np.ndarray]:
    """Exact Sutherland-Hodgman clip of triangles against tri_z >= level.
    Returns polygons (triangles or quads) matching the exact smooth contour line
    with zero sawtooth corners — and runs in milliseconds even on 1M+ meshes.
    """
    above = tri_z >= level
    n_above = above.sum(axis=1)
    # Fully inside: draw as-is
    polys: list[np.ndarray] = list(tri_xy[n_above == 3])
    # Straddling triangles only (usually < 1% of the mesh)
    cross_idx = np.flatnonzero((n_above == 1) | (n_above == 2))
    for i in cross_idx:
        p = tri_xy[i]
        z = tri_z[i]
        out: list[np.ndarray] = []
        for a, b in ((0, 1), (1, 2), (2, 0)):
            za, zb = z[a], z[b]
            ia, ib = za >= level, zb >= level
            if ia:
                out.append(p[a])
            if ia != ib:
                t = (level - za) / (zb - za)
                out.append(p[a] + t * (p[b] - p[a]))
        if len(out) >= 3:
            polys.append(np.asarray(out))
    return polys


def boundary_edges_from_tris(v_xy: np.ndarray, faces: np.ndarray) -> np.ndarray:
    """Every edge appearing in exactly one water triangle (continuous shoreline)."""
    edges = np.vstack([faces[:, [0, 1]], faces[:, [1, 2]], faces[:, [2, 0]]])
    edges_sorted = np.sort(edges, axis=1)
    n = int(edges_sorted.max()) + 1
    keys = edges_sorted[:, 0].astype(np.int64) * n + edges_sorted[:, 1].astype(np.int64)
    _, idx, counts = np.unique(keys, return_index=True, return_counts=True)
    b_edges = edges_sorted[idx[counts == 1]]
    return np.stack([v_xy[b_edges[:, 0]], v_xy[b_edges[:, 1]]], axis=1)


def boundary_edges_from_polys(polys_xy: np.ndarray) -> np.ndarray:
    """Same boundary extractor for an unindexed triangle soup."""
    pts = polys_xy.reshape(-1, 2)
    q = np.round(pts, 2)
    _, inv = np.unique(q, axis=0, return_inverse=True)
    faces = inv.reshape(-1, 3)
    u_pts = np.zeros((faces.max() + 1, 2), dtype=np.float64)
    u_pts[faces.ravel()] = pts
    return boundary_edges_from_tris(u_pts, faces)


def rotate_pts(xy: np.ndarray, cx: float, cy: float, angle_deg: float) -> np.ndarray:
    a = math.radians(angle_deg)
    ca, sa = math.cos(a), math.sin(a)
    dx = xy[..., 0] - cx
    dy = xy[..., 1] - cy
    return np.stack([dx * ca - dy * sa, dx * sa + dy * ca], axis=-1)


def draw_compass_and_scale(ax, xlim, ylim, north_deg: float = 0.0, bar_nm: float = 0.5) -> None:
    """Draw a minimal, authentic nautical north arrow and scale bar in data coordinates."""
    x0, x1 = xlim
    y0, y1 = ylim
    dx = x1 - x0
    dy = y1 - y0
    # Scale bar bottom-right (above pills)
    bar_m = bar_nm * 1852.0
    bx1 = x1 - dx * 0.035
    bx0 = bx1 - bar_m
    by = y0 + dy * 0.115
    ax.plot([bx0, bx1], [by, by], color=S52["coast"], linewidth=2.6, zorder=18, solid_capstyle="butt")
    ax.plot([bx0, bx0], [by - dy * 0.009, by + dy * 0.009], color=S52["coast"], linewidth=2.0, zorder=18)
    ax.plot([bx1, bx1], [by - dy * 0.009, by + dy * 0.009], color=S52["coast"], linewidth=2.0, zorder=18)
    ax.text((bx0 + bx1) / 2, by + dy * 0.015, f"{bar_nm:g} NM", color=S52["coast"],
            fontsize=9.2, fontfamily="Lato", fontweight="bold", ha="center", va="bottom",
            path_effects=[pe.withStroke(linewidth=2.4, foreground=S52["ui_bg"], alpha=0.85)], zorder=18)
    # Compact north arrow top-right inside map (clear of the 96 px header bar)
    nx = x1 - dx * 0.038
    ny = y1 - dy * 0.165
    rad = math.radians(north_deg)
    ln = dy * 0.042
    vx, vy = -math.sin(rad) * ln, math.cos(rad) * ln
    ax.annotate("", xy=(nx + vx, ny + vy), xytext=(nx - vx * 0.4, ny - vy * 0.4),
                arrowprops=dict(arrowstyle="-|>", color=S52["coast"], lw=1.8, mutation_scale=12), zorder=18)
    ax.text(nx + vx * 1.38, ny + vy * 1.38, "N", color=S52["coast"],
            fontsize=9.0, fontfamily="Lato", fontweight="bold", ha="center", va="center",
            path_effects=[pe.withStroke(linewidth=2.2, foreground=S52["ui_bg"], alpha=0.85)], zorder=18)


def place_soundings(ax, soundings: np.ndarray, xlim, ylim, min_px: float = 64,
                    size: float = 9.6, color: str | None = None, halo: str | None = None) -> None:
    color = color or S52["sounding"]
    x0, x1 = xlim
    y0, y1 = ylim
    mask = (soundings[:, 0] >= x0) & (soundings[:, 0] <= x1) & (soundings[:, 1] >= y0) & (soundings[:, 1] <= y1)
    pts = soundings[mask]
    pts = pts[np.argsort(pts[:, 2])]
    placed: list[tuple[float, float]] = []
    sx = W / (x1 - x0)
    sy = H / (y1 - y0)
    for x, y, z in pts:
        px, py = (x - x0) * sx, (y - y0) * sy
        if any(math.hypot(px - qx, py - qy) < min_px for qx, qy in placed):
            continue
        placed.append((px, py))
        txt = ax.text(
            x, y, f"{round(z / FT)}",
            color=color, fontsize=size,
            fontfamily="Lato", fontweight="normal",
            ha="center", va="center", zorder=12,
        )
        if halo:
            txt.set_path_effects([pe.withStroke(linewidth=2.2, foreground=halo, alpha=0.72)])


def label_contours(ax, contours: np.ndarray, levels, xlim, ylim,
                   color: str | None = None, size: float = 8.5, halo: str | None = None) -> None:
    color = color or S52["safety"]
    halo = halo or S52["depdw"]
    x0, x1 = xlim
    y0, y1 = ylim
    used: list[tuple[float, float]] = []
    for lv in levels:
        c = contours[np.isclose(contours[:, 4], lv)]
        if len(c) == 0:
            continue
        mids = 0.5 * (c[:, :2] + c[:, 2:4])
        ok = (mids[:, 0] > x0 + 70) & (mids[:, 0] < x1 - 70) & (mids[:, 1] > y0 + 70) & (mids[:, 1] < y1 - 70)
        c, mids = c[ok], mids[ok]
        if len(c) == 0:
            continue
        lens = np.hypot(c[:, 2] - c[:, 0], c[:, 3] - c[:, 1])
        shown = 0
        for idx in np.argsort(-lens):
            mx, my = mids[idx]
            if any(math.hypot(mx - ux, my - uy) < 420 for ux, uy in used):
                continue
            dx, dy = c[idx, 2] - c[idx, 0], c[idx, 3] - c[idx, 1]
            ang = math.degrees(math.atan2(dy, dx))
            if ang > 90:
                ang -= 180
            elif ang < -90:
                ang += 180
            t = ax.text(
                mx, my, f"{round(lv / FT)}",
                color=color, fontsize=size,
                fontfamily="Lato", fontweight="bold",
                ha="center", va="center", rotation=ang,
                rotation_mode="anchor", zorder=13,
            )
            t.set_path_effects([pe.withStroke(linewidth=2.8, foreground=halo, alpha=0.86)])
            used.append((mx, my))
            shown += 1
            if shown >= 2:
                break


def draw_header(im: Image.Image, title: str, subtitle: str, chip: str | None = None) -> Image.Image:
    im_rgba = im.convert("RGBA")
    bar = Image.new("RGBA", (W, 96), rgba(S52["ui_bg"], 244))
    im_rgba.alpha_composite(bar, (0, 0))
    d = ImageDraw.Draw(im_rgba)
    d.line([(0, 96), (W, 96)], fill=rgba(S52["coast"], 55), width=2)
    d.text((48, 14), title, font=font(FONT_BOLD, 34), fill=S52["ui_ink"])
    d.text((48, 56), subtitle, font=font(FONT_REG, 20), fill=S52["ui_soft"])
    if chip:
        cf = font(FONT_SEMI, 17)
        tw = d.textlength(chip, font=cf)
        x1 = W - 48
        x0 = x1 - tw - 28
        d.rounded_rectangle((x0, 29, x1, 67), radius=19, fill=S52["track_casing"], outline=S52["ui_border"], width=1)
        d.text((x0 + 14, 37), chip, font=cf, fill=S52["ui_ink"])
    return im_rgba.convert("RGB")


def draw_pill(d: ImageDraw.ImageDraw, x: int, y: int, text: str, bg: str | None = None,
              fg: str | None = None, border: str | None = None, size: int = 20, bold: bool = False) -> None:
    pf = font(FONT_BOLD if bold else FONT_SEMI, size)
    tw = d.textlength(text, font=pf)
    d.rounded_rectangle(
        (x, y, x + tw + 30, y + 42), radius=21,
        fill=bg or S52["ui_bg"], outline=border or S52["contour"], width=1,
    )
    d.text((x + 15, y + 8), text, font=pf, fill=fg or S52["ui_ink"])


def draw_s52_legend(d: ImageDraw.ImageDraw, x_right: int = W - 42, y_top: int = H - 64) -> None:
    swatches = [
        (S52["land"], "Land"),
        (S52["intertidal"], "Dry"),
        (S52["depvs"], "0–18 ft"),
        (S52["depms"], "18–30 ft"),
        (S52["depdw"], "> 30 ft"),
    ]
    sx = x_right - 448
    lf = font(FONT_SEMI, 15)
    d.rounded_rectangle((sx - 12, y_top - 8, x_right, y_top + 36), radius=10,
                        fill=rgba(S52["ui_bg"], 240), outline=S52["ui_border"], width=1)
    for col, lbl in swatches:
        d.rectangle((sx, y_top + 4, sx + 22, y_top + 24), fill=col, outline=S52["coast"], width=1)
        d.text((sx + 28, y_top + 5), lbl, font=lf, fill=S52["ui_ink"])
        sx += 96 if lbl == "18–30 ft" else 88


def _cooper_bend_data(npz_path: Path):
    d = np.load(npz_path)
    v, f, c, s = d["V"], d["F"], d["C"], d["S"]
    cx, cy = 2280.0, 5340.0
    half_h = 920.0
    half_w = half_h * (W / H)
    xlim = (cx - half_w, cx + half_w)
    ylim = (cy - half_h, cy + half_h)
    tri_xy = v[f, :2]
    in_view = (
        (tri_xy[..., 0].max(1) >= xlim[0] - 60) & (tri_xy[..., 0].min(1) <= xlim[1] + 60) &
        (tri_xy[..., 1].max(1) >= ylim[0] - 60) & (tri_xy[..., 1].min(1) <= ylim[1] + 60)
    )
    fv = f[in_view]
    is_land = np.all(v[fv, 2] >= -0.001, axis=1)
    f_water = fv[~is_land]
    coast_mesh = boundary_edges_from_tris(v[:, :2], f_water)
    c0 = c[np.isclose(c[:, 4], 0.0)]
    coast_c0 = np.stack([c0[:, :2], c0[:, 2:4]], axis=1) if len(c0) else np.empty((0, 2, 2))
    tri_water = mtri.Triangulation(v[:, 0], v[:, 1], f_water)
    depth_ft = -v[:, 2] / FT
    return d, v, f_water, c, s, xlim, ylim, coast_mesh, coast_c0, tri_water, depth_ft


def _draw_base_cooper(ax, c, s, xlim, ylim, coast_mesh, coast_c0, tri_water, depth_ft,
                      with_computed: bool = False, conf_values: np.ndarray | None = None,
                      marker: tuple[float, float] | None = (2190.0, 5265.0)) -> None:
    clean_ax(ax, xlim, ylim, S52["land"])
    if conf_values is not None:
        cmap = LinearSegmentedColormap.from_list("support", CONF)
        ax.tripcolor(tri_water, conf_values, shading="gouraud", cmap=cmap, vmin=0.0, vmax=1.0, zorder=2)
    else:
        ax.tricontourf(
            tri_water, depth_ft,
            levels=[-100.0, 0.0, 18.0, 30.0, 200.0],
            colors=[S52["intertidal"], S52["depvs"], S52["depms"], S52["depdw"]],
            zorder=2,
        )
    if with_computed:
        ax.tricontour(
            tri_water, depth_ft,
            levels=[3, 6, 9, 12, 15, 18, 21, 24, 27, 30, 33, 36, 39, 42, 45, 48],
            colors=S52["computed"], linewidths=0.85, alpha=0.85, zorder=4,
        )
        ax.tricontour(tri_water, depth_ft, levels=[18.0, 30.0], colors=S52["safety"], linewidths=[1.3, 2.0], zorder=5)
    elif conf_values is None:
        ax.tricontour(tri_water, depth_ft, levels=[18.0, 30.0], colors=S52["contour"], linewidths=[1.1, 1.8], zorder=4)

    for lv in [1.8, 3.6, 5.4, 9.1]:
        cc = c[np.isclose(c[:, 4], lv)]
        if len(cc):
            lw = 1.65 if math.isclose(lv, 9.1) else (1.2 if math.isclose(lv, 5.4) else 0.9)
            col = S52["safety"] if math.isclose(lv, 9.1) else S52["contour"]
            ax.add_collection(LineCollection(np.stack([cc[:, :2], cc[:, 2:4]], axis=1), colors=col, linewidths=lw, alpha=0.92, zorder=6))

    ax.add_collection(LineCollection(coast_mesh, colors=S52["coast"], linewidths=1.35, zorder=8))
    if len(coast_c0):
        ax.add_collection(LineCollection(coast_c0, colors=S52["coast"], linewidths=1.35, zorder=8.5))

    halo = S52["ui_bg"] if conf_values is not None else None
    place_soundings(ax, s, xlim, ylim, min_px=64, size=9.8, halo=halo)
    label_contours(ax, c, [3.6, 5.4, 9.1], xlim, ylim, color=S52["safety"], size=8.5, halo=halo or S52["depdw"])
    draw_compass_and_scale(ax, xlim, ylim, north_deg=0.0, bar_nm=0.25)

    if marker is not None:
        mx, my = marker
        ax.add_patch(Circle((mx, my), radius=42, fill=False, edgecolor=S52["track_casing"], linewidth=5.0, zorder=14))
        ax.add_patch(Circle((mx, my), radius=42, fill=False, edgecolor=S52["safety"], linewidth=2.2, zorder=15))


def render_cooper_chart(npz_path: Path, out_path: Path, title: str = "What the chart knows",
                        subtitle: str = "S-52 Day portrayal. Few contours, a few soundings — nothing in between.") -> None:
    _, _, _, c, s, xlim, ylim, coast_mesh, coast_c0, tri_water, depth_ft = _cooper_bend_data(npz_path)
    fig = plt.figure(figsize=(W / DPI, H / DPI), dpi=DPI, facecolor=S52["land"])
    ax = fig.add_axes([0, 0, 1, 1], facecolor=S52["land"])
    _draw_base_cooper(ax, c, s, xlim, ylim, coast_mesh, coast_c0, tri_water, depth_ft, with_computed=False)
    tmp = out_path.with_suffix(".tmp.png")
    fig.savefig(tmp, dpi=DPI, facecolor=S52["land"])
    plt.close(fig)
    im = draw_header(Image.open(tmp).convert("RGB"), title, subtitle, chip=f"{PLACE['cooper']['title']}  •  {PLACE['cooper']['cell']}")
    tmp.unlink(missing_ok=True)
    draw_s52_legend(ImageDraw.Draw(im))
    im.save(out_path)


def render_cooper_bend_split(npz_path: Path, out_path: Path) -> None:
    _, _, _, c, s, xlim, ylim, coast_mesh, coast_c0, tri_water, depth_ft = _cooper_bend_data(npz_path)
    halves = []
    for mode in ("chart", "leadline"):
        fig = plt.figure(figsize=(W / DPI, H / DPI), dpi=DPI, facecolor=S52["land"])
        ax = fig.add_axes([0, 0, 1, 1], facecolor=S52["land"])
        _draw_base_cooper(ax, c, s, xlim, ylim, coast_mesh, coast_c0, tri_water, depth_ft, with_computed=(mode == "leadline"))
        tmp = out_path.with_suffix(f".{mode}.tmp.png")
        fig.savefig(tmp, dpi=DPI, facecolor=S52["land"])
        plt.close(fig)
        halves.append(Image.open(tmp).convert("RGB"))
        tmp.unlink(missing_ok=True)

    im = Image.new("RGB", (W, H))
    im.paste(halves[0].crop((0, 0, W // 2, H)), (0, 0))
    im.paste(halves[1].crop((W // 2, 0, W, H)), (W // 2, 0))
    ImageDraw.Draw(im).line([(W // 2, 96), (W // 2, H)], fill=S52["coast"], width=3)
    im = draw_header(
        im,
        "Leadline — a new layer on your chart",
        "Every charted contour and sounding stays exact. Leadline fills what lies between them.",
        chip=f"{PLACE['cooper']['title']}  •  {PLACE['cooper']['cell']}",
    )
    d = ImageDraw.Draw(im)
    draw_pill(d, 48, H - 70, "S-52 Day chart (before)")
    draw_pill(d, W // 2 + 28, H - 70, "With Leadline 3 ft contour layer (after)", bg=S52["ui_ink"], fg=S52["track_casing"], border=S52["ui_ink"])
    draw_s52_legend(d)
    im.save(out_path)


def render_cooper_confidence(npz_path: Path, out_path: Path) -> None:
    d, _, _, c, s, xlim, ylim, coast_mesh, coast_c0, tri_water, depth_ft = _cooper_bend_data(npz_path)
    fig = plt.figure(figsize=(W / DPI, H / DPI), dpi=DPI, facecolor=S52["land"])
    ax = fig.add_axes([0, 0, 1, 1], facecolor=S52["land"])
    _draw_base_cooper(ax, c, s, xlim, ylim, coast_mesh, coast_c0, tri_water, depth_ft, with_computed=False, conf_values=d["cs"])
    tmp = out_path.with_suffix(".tmp.png")
    fig.savefig(tmp, dpi=DPI, facecolor=S52["land"])
    plt.close(fig)
    im = draw_header(
        Image.open(tmp).convert("RGB"),
        "What is measured, what is guessed",
        "Green lies on charted data. It fades smoothly with distance from it.",
        chip=f"{PLACE['cooper']['title']}  •  {PLACE['cooper']['cell']}",
    )
    tmp.unlink(missing_ok=True)
    dr = ImageDraw.Draw(im)
    cmap = LinearSegmentedColormap.from_list("support", CONF)
    lx0, ly0, lw, lh = W - 320, H - 74, 268, 16
    dr.rounded_rectangle((lx0 - 16, ly0 - 12, lx0 + lw + 16, ly0 + lh + 32), radius=10,
                         fill=rgba(S52["ui_bg"], 244), outline=S52["ui_border"], width=1)
    for i in range(lw):
        r, g, b, _ = cmap(i / lw)
        dr.line([(lx0 + i, ly0), (lx0 + i, ly0 + lh)], fill=(int(r * 255), int(g * 255), int(b * 255)))
    dr.rectangle((lx0, ly0, lx0 + lw, ly0 + lh), outline=S52["coast"], width=1)
    lf = font(FONT_SEMI, 15)
    dr.text((lx0, ly0 + 20), "Far from chart data", font=lf, fill=S52["ui_ink"])
    dr.text((lx0 + lw - 92, ly0 + 20), "On chart data", font=lf, fill=S52["ui_ink"])
    im.save(out_path)


def _port_transform(port_dir: Path):
    rows = [r for r in csv.DictReader(open(port_dir / "ais/cooperport_tracks.csv")) if r["track_id"] == "C0001"]
    w_tr = np.array([[float(r["x"]), float(r["y"])] for r in rows])
    w_tr = w_tr[np.r_[True, np.hypot(*np.diff(w_tr, axis=0).T) > 1.0]]
    in_reach = (w_tr[:, 1] > 2800) & (w_tr[:, 1] < 9200)
    wr = w_tr[in_reach]
    p_start, p_end = wr[0], wr[-1]
    ang = -math.degrees(math.atan2(p_end[1] - p_start[1], p_end[0] - p_start[0]))
    mid = 0.5 * (p_start + p_end)
    r_tr = rotate_pts(w_tr, mid[0], mid[1], ang)
    if r_tr[in_reach][0, 0] > r_tr[in_reach][-1, 0]:
        ang += 180
        r_tr = rotate_pts(w_tr, mid[0], mid[1], ang)
    return r_tr, in_reach, lambda xy: rotate_pts(xy, mid[0], mid[1], ang), ang


def render_cooper_nogo_split(port_dir: Path, out_path: Path) -> None:
    d_npz = np.load(port_dir / "cooperport.npz")
    go_npz = np.load(port_dir / "cooperport.go.npz")
    j = json.load(open(port_dir / "cooperport.go.json"))
    c, v, f, s = d_npz["C"], d_npz["V"], d_npz["F"], d_npz["S"]
    r_tr, in_reach, r2, rot_ang = _port_transform(port_dir)
    s_rot = np.c_[r2(s[:, :2]), s[:, 2]]
    c_rot = np.c_[r2(c[:, :2]), r2(c[:, 2:4]), c[:, 4]]

    panel_h_px = 486
    span_y = 2650.0
    span_x = span_y * (W / panel_h_px)
    xlim = (-span_x / 2 + 250, span_x / 2 + 250)
    ry_mid = float(np.median(r_tr[in_reach, 1])) - 180.0
    ylim = (ry_mid - span_y / 2, ry_mid + span_y / 2)

    water_r = r2(go_npz["water"])
    coast_r = boundary_edges_from_polys(water_r)
    c0 = c[np.isclose(c[:, 4], 0.0)]
    coast_c0 = r2(np.stack([c0[:, :2], c0[:, 2:4]], axis=1)) if len(c0) else np.empty((0, 2, 2))
    charted_all = np.concatenate([
        r2(np.stack([c[np.isclose(c[:, 4], lv), :2], c[np.isclose(c[:, 4], lv), 2:4]], axis=1))
        for lv in [1.8, 3.6, 5.4, 9.1] if np.any(np.isclose(c[:, 4], lv))
    ], axis=0)

    fig = plt.figure(figsize=(W / DPI, H / DPI), dpi=DPI, facecolor=S52["coast"])
    header_frac = 96 / H
    gap_frac = 4 / H
    panel_frac = (1.0 - header_frac - gap_frac) / 2.0
    ax_top = fig.add_axes([0, panel_frac + gap_frac, 1, panel_frac], facecolor=S52["land"])
    ax_bot = fig.add_axes([0, 0, 1, panel_frac], facecolor=S52["land"])

    # Top panel: by the chart (blocked twice)
    ax = ax_top
    clean_ax(ax, xlim, ylim, S52["land"])
    ax.add_collection(PolyCollection(water_r, facecolors=S52["depvs"], edgecolors=S52["depvs"], linewidths=0.2, antialiased=False, zorder=1))
    ax.add_collection(PolyCollection(r2(go_npz["chart_no"]), facecolors=S52["nogo_fill"], edgecolors=S52["nogo_fill"], linewidths=0.2, antialiased=False, zorder=2))
    ax.add_collection(PolyCollection(r2(go_npz["chart_go"]), facecolors=S52["depdw"], edgecolors=S52["depdw"], linewidths=0.2, antialiased=False, zorder=3))
    ax.add_collection(PolyCollection(r2(go_npz["chart_gap"]), facecolors=S52["nogo_strong"], edgecolors=S52["nogo_strong"], linewidths=0.2, antialiased=False, zorder=4))
    ax.add_collection(LineCollection(charted_all, colors=S52["contour"], linewidths=0.95, alpha=0.82, zorder=6))
    ax.add_collection(LineCollection(coast_r, colors=S52["coast"], linewidths=1.35, zorder=7))
    if len(coast_c0):
        ax.add_collection(LineCollection(coast_c0, colors=S52["coast"], linewidths=1.35, zorder=7.2))
    ax.plot(r_tr[:, 0], r_tr[:, 1], color=S52["track_casing"], linewidth=4.6, zorder=9, solid_capstyle="round")
    ax.plot(r_tr[:, 0], r_tr[:, 1], color=S52["track"], linewidth=2.5, zorder=10, solid_capstyle="round")
    place_soundings(ax, s_rot, xlim, ylim, min_px=54, size=8.0, color=S52["safety"], halo=S52["ui_bg"])
    label_contours(ax, c_rot, [3.6, 5.4, 9.1], xlim, ylim, color=S52["safety"], size=7.6, halo=S52["ui_bg"])
    for idx, b in enumerate(j["chart"]["breaks"], start=1):
        bx, by = r2(np.array(b["at"], dtype=float)).mean(axis=0)
        ax.add_patch(Circle((bx, by), radius=190, fill=False, edgecolor=S52["track_casing"], linewidth=5.5, zorder=12))
        ax.add_patch(Circle((bx, by), radius=190, fill=False, edgecolor=S52["nogo_edge"], linewidth=2.8, zorder=13))
        ax.text(bx, by + 290, f"BLOCKED {idx}  •  {b['least_band_ft']:.1f} ft band", color=S52["nogo_edge"],
                fontsize=11, fontfamily="Lato", fontweight="bold", ha="center", va="bottom",
                bbox=dict(boxstyle="round,pad=0.30", facecolor=S52["ui_bg"], edgecolor=S52["nogo_edge"], linewidth=1.5), zorder=14)

    # Bottom panel: by rebuilt seabed (exact clipped polygons — zero triangle teeth, runs in ms!)
    ax = ax_bot
    clean_ax(ax, xlim, ylim, S52["land"])
    v_depth = -v[:, 2]
    need_m = float(go_npz["need"])
    v_rot = r2(v[:, :2])
    tri_xy = v_rot[f]
    in_box = (
        (tri_xy[..., 0].max(1) >= xlim[0] - 60) & (tri_xy[..., 0].min(1) <= xlim[1] + 60) &
        (tri_xy[..., 1].max(1) >= ylim[0] - 60) & (tri_xy[..., 1].min(1) <= ylim[1] + 60)
    )
    is_land = np.all(v[f, 2] >= -0.001, axis=1)
    sea_ok = in_box & (~is_land)
    go_polys = clip_tris_above(tri_xy[sea_ok], v_depth[f[sea_ok]], need_m)
    ax.add_collection(PolyCollection(water_r, facecolors=S52["nogo_fill"], edgecolors=S52["nogo_fill"], linewidths=0.2, antialiased=False, zorder=1))
    ax.add_collection(PolyCollection(go_polys, facecolors=S52["depdw"], edgecolors=S52["depdw"], linewidths=0.15, antialiased=False, zorder=3))
    edge = go_npz["edge"]
    splits = np.flatnonzero(np.isnan(edge[:, 0]))
    segs_e = [r2(cc[~np.isnan(cc[:, 0])]) for cc in np.split(edge, splits) if len(cc[~np.isnan(cc[:, 0])]) > 8]
    if segs_e:
        ax.add_collection(LineCollection(segs_e, colors=S52["safety"], linewidths=1.35, alpha=0.88, zorder=5))
    ax.add_collection(LineCollection(charted_all, colors=S52["contour"], linewidths=0.9, alpha=0.75, zorder=6))
    ax.add_collection(LineCollection(coast_r, colors=S52["coast"], linewidths=1.35, zorder=7))
    if len(coast_c0):
        ax.add_collection(LineCollection(coast_c0, colors=S52["coast"], linewidths=1.35, zorder=7.2))
    ax.plot(r_tr[:, 0], r_tr[:, 1], color=S52["track_casing"], linewidth=4.6, zorder=9, solid_capstyle="round")
    ax.plot(r_tr[:, 0], r_tr[:, 1], color=S52["track"], linewidth=2.5, zorder=10, solid_capstyle="round")
    place_soundings(ax, s_rot, xlim, ylim, min_px=54, size=8.0, color=S52["safety"], halo=S52["ui_bg"])
    label_contours(ax, c_rot, [3.6, 5.4, 9.1], xlim, ylim, color=S52["safety"], size=7.6, halo=S52["ui_bg"])
    draw_compass_and_scale(ax, xlim, ylim, north_deg=rot_ang, bar_nm=0.5)
    for idx, b in enumerate(j["chart"]["breaks"], start=1):
        bx, by = r2(np.array(b["at"], dtype=float)).mean(axis=0)
        ax.add_patch(Circle((bx, by), radius=190, fill=False, edgecolor=S52["open_edge"], linewidth=2.8, linestyle=(0, (5, 3)), zorder=13))
        ax.text(bx, by + 290, f"OPEN {idx}  •  ≥ {j['need_charted_ft']:.1f} ft", color=S52["open_edge"],
                fontsize=11, fontfamily="Lato", fontweight="bold", ha="center", va="bottom",
                bbox=dict(boxstyle="round,pad=0.30", facecolor=S52["ui_bg"], edgecolor=S52["open_edge"], linewidth=1.5), zorder=14)

    tmp = out_path.with_suffix(".tmp.png")
    fig.savefig(tmp, dpi=DPI, facecolor=S52["coast"])
    plt.close(fig)

    im = draw_header(
        Image.open(tmp).convert("RGB"),
        "Same ship. Same tide (+3.4 ft). Two different answers.",
        f"Draught {j['draught_ft']:.1f} ft + {j['margin_ft']:.1f} ft margin  →  needs {j['need_charted_ft']:.1f} ft charted depth.  Real AIS departure, 2024-07-16.",
        chip="Cooper River  •  US5SC1MO / LO",
    )
    tmp.unlink(missing_ok=True)
    dr = ImageDraw.Draw(im)
    lane_ft = round(j["seabed"]["widest_lane_m"] / FT)
    draw_pill(dr, 40, 114, "BY THE CHART  —  route cut twice (cannot leave)",
              bg=S52["nogo_badge_bg"], fg=S52["nogo_edge"], border=S52["nogo_edge"], size=19, bold=True)
    draw_pill(dr, 40, 96 + 4 + 490 + 18, f"BY REBUILT SEABED (Leadline)  —  continuous lane, {lane_ft} ft wide",
              bg=S52["open_badge_bg"], fg=S52["open_edge"], border=S52["open_edge"], size=19, bold=True)
    tf = font(FONT_SEMI, 17)
    for y_off in (96 + 432, H - 56):
        dr.rounded_rectangle((W - 142, y_off, W - 40, y_off + 34), radius=17, fill=S52["ui_bg"], outline=S52["contour"], width=1)
        dr.text((W - 122, y_off + 6), "Sea  →", font=tf, fill=S52["ui_ink"])
    im.save(out_path)


def render_favorite_s52(npz_path: Path, ais_csv: Path, out_path: Path, after: bool = True) -> None:
    d = np.load(npz_path)
    v, f, c, s = d["V"], d["F"], d["C"], d["S"]
    cx, cy = 12000.0, 23300.0
    half_h = 8200.0
    half_w = half_h * (W / H)
    xlim = (cx - half_w, cx + half_w)
    ylim = (cy - half_h, cy + half_h)

    tri_xy = v[f, :2]
    in_view = (
        (tri_xy[..., 0].max(1) >= xlim[0] - 200) & (tri_xy[..., 0].min(1) <= xlim[1] + 200) &
        (tri_xy[..., 1].max(1) >= ylim[0] - 200) & (tri_xy[..., 1].min(1) <= ylim[1] + 200)
    )
    fv = f[in_view]
    is_land = np.all(v[fv, 2] >= -0.001, axis=1)
    f_water = fv[~is_land]
    coast_mesh = boundary_edges_from_tris(v[:, :2], f_water)
    c0 = c[np.isclose(c[:, 4], 0.0)]
    coast_c0 = np.stack([c0[:, :2], c0[:, 2:4]], axis=1) if len(c0) else np.empty((0, 2, 2))
    tri_water = mtri.Triangulation(v[:, 0], v[:, 1], f_water)
    depth_ft = -v[:, 2] / FT

    fig = plt.figure(figsize=(W / DPI, H / DPI), dpi=DPI, facecolor=S52["land"])
    ax = fig.add_axes([0, 0, 1, 1], facecolor=S52["land"])
    clean_ax(ax, xlim, ylim, S52["land"])

    if not after:
        # Wide band 18-300 ft closed in muted coral over S-52 Day chart (clipped strictly to water!)
        raw_t, raw_s = d["raw_t"], d["raw_s"]
        # Exclude triangles whose centroid lies on dry land (Z >= 0 in the DEM grid)
        X_g, Y_g, Z_g = d["X"], d["Y"], d["Z"]
        cents = raw_t.mean(axis=1)
        ix = np.clip(((cents[:, 0] - X_g[0]) / (X_g[1] - X_g[0])).round().astype(int), 0, len(X_g) - 1)
        iy = np.clip(((cents[:, 1] - Y_g[0]) / (Y_g[1] - Y_g[0])).round().astype(int), 0, len(Y_g) - 1)
        is_wet = Z_g[iy, ix] < 0.0
        ax.tricontourf(tri_water, depth_ft, levels=[-100, 18, 2000], colors=[S52["intertidal"], S52["depvs"]], zorder=1)
        m0 = (raw_s == 0) & is_wet
        m1 = (raw_s > 0) & is_wet
        ax.add_collection(PolyCollection(raw_t[m0], facecolors=S52["nogo_fill"], edgecolors=S52["nogo_fill"], linewidths=0.2, antialiased=False, zorder=2))
        ax.add_collection(PolyCollection(raw_t[m1], facecolors=S52["depdw"], edgecolors=S52["depdw"], linewidths=0.2, antialiased=False, zorder=2))
    else:
        ax.tricontourf(tri_water, depth_ft, levels=[-100, 0, 18, 120, 300, 2000],
                       colors=[S52["intertidal"], S52["depvs"], S52["depms"], S52["depdw"], S52["ui_bg"]], zorder=2)
        ax.tricontour(tri_water, depth_ft, levels=[30, 90, 150, 210, 270, 400, 500, 600],
                      colors=S52["computed"], linewidths=0.8, alpha=0.8, zorder=4)

    for lv in PLACE["favorite"]["charted"]:
        cc = c[np.isclose(c[:, 4], lv)]
        if len(cc):
            ax.add_collection(LineCollection(np.stack([cc[:, :2], cc[:, 2:4]], axis=1), colors=S52["contour"], linewidths=1.1, zorder=6))
    ax.add_collection(LineCollection(coast_mesh, colors=S52["coast"], linewidths=1.35, zorder=8))
    if len(coast_c0):
        ax.add_collection(LineCollection(coast_c0, colors=S52["coast"], linewidths=1.35, zorder=8.2))

    # Cruise ship AIS track (F0040)
    if ais_csv.is_file():
        pts = np.array([[float(r["x"]), float(r["y"])] for r in csv.DictReader(open(ais_csv)) if r["track_id"] == "F0040"])
        if len(pts):
            ax.plot(pts[:, 0], pts[:, 1], color=S52["track_casing"], linewidth=4.8, zorder=9)
            ax.plot(pts[:, 0], pts[:, 1], color=S52["track"], linewidth=2.6, zorder=10)

    place_soundings(ax, s, xlim, ylim, min_px=96, size=9.4, halo=S52["ui_bg"])
    label_contours(ax, c, [5.4, 18.2, 36.5, 54.8, 91.4], xlim, ylim, color=S52["safety"], size=8.4, halo=S52["ui_bg"])
    draw_compass_and_scale(ax, xlim, ylim, north_deg=0.0, bar_nm=1.0)
    tmp = out_path.with_suffix(".tmp.png")
    fig.savefig(tmp, dpi=DPI, facecolor=S52["land"])
    plt.close(fig)
    title = "Its own soundings open the strait" if after else "One wide band closes a strait"
    sub = "Same chart, same real cruise ship track (July 2019)." if after else "One depth area spans 18 to 300 ft. A check against the shallow edge stops here."
    im = draw_header(Image.open(tmp).convert("RGB"), title, sub, chip=f"{PLACE['favorite']['title']}  •  {PLACE['favorite']['cell']}")
    tmp.unlink(missing_ok=True)
    im.save(out_path)


def render_s100_export_card(s101_img: Path, s57_img: Path, out_path: Path) -> None:
    """Brief, authoritative product export card highlighting verified S-100 (S-101) & S-57 outputs."""
    im = Image.new("RGB", (W, H), S52["ui_bg"])
    im = draw_header(
        im,
        "Exports natively to S-100 (S-101) and S-57",
        "Standard chart overlay files. Switch the layer off and your original chart is unchanged.",
        chip="Verified  •  #319, #320, #322",
    )
    d = ImageDraw.Draw(im)
    card_w, card_h = 884, 720
    y0 = 148
    specs = [
        (48, s101_img, "IHO S-100  /  S-101 overlay", "Verified in EncDotNet.S100 Part 9 renderer over NOAA US5SC1LO"),
        (W - 48 - card_w, s57_img, "S-57 Inland ENC overlay", "Loaded live over NOAA US5SC1LO in OpenCPN 5.12.4"),
    ]
    for x0, src, heading, caption in specs:
        d.rounded_rectangle((x0, y0, x0 + card_w, y0 + card_h), radius=14,
                            fill=S52["track_casing"], outline=S52["ui_border"], width=2)
        if src.is_file():
            pic = Image.open(src).convert("RGB")
            tw, th = card_w - 24, card_h - 110
            scale = max(tw / pic.width, th / pic.height)
            nw, nh = round(pic.width * scale), round(pic.height * scale)
            pic = pic.resize((nw, nh), Image.Resampling.LANCZOS)
            cx0 = (nw - tw) // 2
            cy0 = (nh - th) // 2
            im.paste(pic.crop((cx0, cy0, cx0 + tw, cy0 + th)), (x0 + 12, y0 + 12))
        d.text((x0 + 24, y0 + card_h - 82), heading, font=font(FONT_BOLD, 26), fill=S52["ui_ink"])
        d.text((x0 + 24, y0 + card_h - 46), caption, font=font(FONT_REG, 18), fill=S52["ui_soft"])

    d.text((48, H - 64), "Advisory reconstruction overlay — keeps every charted sounding and contour intact.",
           font=font(FONT_SEMI, 18), fill=S52["ui_soft"])
    im.save(out_path)


def render_cooper_opening(port_dir: Path, out_path: Path) -> None:
    """Full-frame S-52 Day opening card: the chart cuts the real departure twice.
    No split, no spoiler of the rebuilt seabed.
    """
    d_npz = np.load(port_dir / "cooperport.npz")
    go_npz = np.load(port_dir / "cooperport.go.npz")
    j = json.load(open(port_dir / "cooperport.go.json"))
    c, s = d_npz["C"], d_npz["S"]
    r_tr, in_reach, r2, rot_ang = _port_transform(port_dir)
    s_rot = np.c_[r2(s[:, :2]), s[:, 2]]
    c_rot = np.c_[r2(c[:, :2]), r2(c[:, 2:4]), c[:, 4]]

    map_h_px = H - 96
    span_y = 3300.0
    span_x = span_y * (W / map_h_px)
    xlim = (-span_x / 2 + 250, span_x / 2 + 250)
    ry_mid = float(np.median(r_tr[in_reach, 1])) - 180.0
    ylim = (ry_mid - span_y / 2, ry_mid + span_y / 2)

    water_r = r2(go_npz["water"])
    coast_r = boundary_edges_from_polys(water_r)
    c0 = c[np.isclose(c[:, 4], 0.0)]
    coast_c0 = r2(np.stack([c0[:, :2], c0[:, 2:4]], axis=1)) if len(c0) else np.empty((0, 2, 2))
    charted_all = np.concatenate([
        r2(np.stack([c[np.isclose(c[:, 4], lv), :2], c[np.isclose(c[:, 4], lv), 2:4]], axis=1))
        for lv in [1.8, 3.6, 5.4, 9.1] if np.any(np.isclose(c[:, 4], lv))
    ], axis=0)

    fig = plt.figure(figsize=(W / DPI, H / DPI), dpi=DPI, facecolor=S52["land"])
    ax = fig.add_axes([0, 0, 1, map_h_px / H], facecolor=S52["land"])
    clean_ax(ax, xlim, ylim, S52["land"])
    ax.add_collection(PolyCollection(water_r, facecolors=S52["depvs"], edgecolors=S52["depvs"], linewidths=0.2, antialiased=False, zorder=1))
    ax.add_collection(PolyCollection(r2(go_npz["chart_no"]), facecolors=S52["nogo_fill"], edgecolors=S52["nogo_fill"], linewidths=0.2, antialiased=False, zorder=2))
    ax.add_collection(PolyCollection(r2(go_npz["chart_go"]), facecolors=S52["depdw"], edgecolors=S52["depdw"], linewidths=0.2, antialiased=False, zorder=3))
    ax.add_collection(PolyCollection(r2(go_npz["chart_gap"]), facecolors=S52["nogo_strong"], edgecolors=S52["nogo_strong"], linewidths=0.2, antialiased=False, zorder=4))
    ax.add_collection(LineCollection(charted_all, colors=S52["contour"], linewidths=1.1, alpha=0.85, zorder=6))
    ax.add_collection(LineCollection(coast_r, colors=S52["coast"], linewidths=1.5, zorder=7))
    if len(coast_c0):
        ax.add_collection(LineCollection(coast_c0, colors=S52["coast"], linewidths=1.5, zorder=7.2))
    ax.plot(r_tr[:, 0], r_tr[:, 1], color=S52["track_casing"], linewidth=5.4, zorder=9, solid_capstyle="round")
    ax.plot(r_tr[:, 0], r_tr[:, 1], color=S52["track"], linewidth=3.0, zorder=10, solid_capstyle="round")
    # Authentic chart markings: soundings, contour depths, north arrow, and scale bar
    place_soundings(ax, s_rot, xlim, ylim, min_px=56, size=9.0, color=S52["safety"], halo=S52["ui_bg"])
    label_contours(ax, c_rot, [1.8, 3.6, 5.4, 9.1], xlim, ylim, color=S52["safety"], size=8.4, halo=S52["ui_bg"])
    draw_compass_and_scale(ax, xlim, ylim, north_deg=rot_ang, bar_nm=0.5)
    for idx, b in enumerate(j["chart"]["breaks"], start=1):
        bx, by = r2(np.array(b["at"], dtype=float)).mean(axis=0)
        ax.add_patch(Circle((bx, by), radius=190, fill=False, edgecolor=S52["track_casing"], linewidth=6.0, zorder=12))
        ax.add_patch(Circle((bx, by), radius=190, fill=False, edgecolor=S52["nogo_edge"], linewidth=3.0, zorder=13))
        ax.text(bx, by + 290, f"BLOCKED {idx}  •  {b['least_band_ft']:.1f} ft band", color=S52["nogo_edge"],
                fontsize=12, fontfamily="Lato", fontweight="bold", ha="center", va="bottom",
                bbox=dict(boxstyle="round,pad=0.34", facecolor=S52["ui_bg"], edgecolor=S52["nogo_edge"], linewidth=1.7), zorder=14)

    tmp = out_path.with_suffix(".tmp.png")
    fig.savefig(tmp, dpi=DPI, facecolor=S52["land"])
    plt.close(fig)

    im = draw_header(
        Image.open(tmp).convert("RGB"),
        "The chart says no",
        f"A loaded ship leaves the port ({j['draught_ft']:.1f} ft draught, +{j['level_ft']:.1f} ft tide). By the chart, its way is cut twice.",
        chip="Cooper River  •  US5SC1MO / LO",
    )
    tmp.unlink(missing_ok=True)
    dr = ImageDraw.Draw(im)
    draw_pill(dr, 48, H - 72, "Real AIS departure, 2024-07-16  •  Berth → Sea")
    tf = font(FONT_SEMI, 18)
    dr.rounded_rectangle((W - 150, H - 68, W - 48, H - 30), radius=19, fill=S52["ui_bg"], outline=S52["contour"], width=1)
    dr.text((W - 128, H - 60), "Sea  →", font=tf, fill=S52["ui_ink"])
    im.save(out_path)


if __name__ == "__main__":
    root = Path(__file__).resolve().parents[2]
    wt_data = Path("/home/localadm/.bb-machines/blurman-bot73-default-string.getbb.app/plugins/environment-git-worktree/host-data/worktrees/thr_ubhqsmvvfy-1/leadline/data/film259_style")
    port_data = root / ".worktrees/259-port/data/film259_style"
    out_dir = root / "scratch/style_v2/cards"
    out_dir.mkdir(parents=True, exist_ok=True)

    render_cooper_opening(port_data, out_dir / "00_cooper_opening.png")

    render_cooper_chart(wt_data / "cooper.npz", out_dir / "01_cooper_chart.png")
    render_cooper_bend_split(wt_data / "cooper.npz", out_dir / "02_cooper_bend_split.png")
    render_cooper_confidence(wt_data / "cooper.npz", out_dir / "03_cooper_confidence.png")
    render_cooper_nogo_split(port_data, out_dir / "04_cooper_nogo_split.png")
    render_favorite_s52(wt_data / "favorite.npz", wt_data / "ais/favorite_tracks.csv", out_dir / "05_favorite_closed.png", after=False)
    render_favorite_s52(wt_data / "favorite.npz", wt_data / "ais/favorite_tracks.csv", out_dir / "06_favorite_open.png", after=True)
    render_s100_export_card(root / "gates/319_s101/viewer.png", root / "gates/259_film/opencpn/on.png", out_dir / "07_s100_s57_export.png")
    print("Done rendering S-52 Day cards to", out_dir)
