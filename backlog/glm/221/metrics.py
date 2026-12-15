#!/usr/bin/env python3
"""#219 §1.1 metric battery on the #220 grid area measure / truth sites.

Reuses #220's metric conventions (soft min/max IoU, 4-connected components, transition width,
gap recall) and adds the #219 gate metrics: Brier, IoU_0.5, leakage/penetration, contour leak,
J95/Jmax, nested cross-talk Xt, component/island gates and §6 artifact census.
"""
from __future__ import annotations

import math

import numpy as np

from compat import CLASSES

W_REF = {
    "flat_shelf": 1200.0,
    "linear_slope_stripes": 1000.0,
    "curved_basin": 600.0,
    "trapezoid_channel": 270.0,
    "bank_in_channel": 290.0,
    "pit_in_shelf": 200.0,
    "bank_on_slope": 300.0,
    "bay_wall_channel": 230.0,
}


def _edt_1d(f):
    n = len(f)
    d = np.empty(n, dtype=np.float64)
    v = np.zeros(n, dtype=np.int32)
    z = np.empty(n + 1, dtype=np.float64)
    k = 0
    v[0] = 0
    z[0] = -1e30
    z[1] = 1e30
    for q in range(1, n):
        s = ((f[q] + q * q) - (f[v[k]] + v[k] * v[k])) / (2.0 * q - 2.0 * v[k])
        while s <= z[k]:
            k -= 1
            s = ((f[q] + q * q) - (f[v[k]] + v[k] * v[k])) / (2.0 * q - 2.0 * v[k])
        k += 1
        v[k] = q
        z[k] = s
        z[k + 1] = 1e30
    k = 0
    for q in range(n):
        while z[k + 1] < q:
            k += 1
        d[q] = (q - v[k]) * (q - v[k]) + f[v[k]]
    return d


def edt_sources(mask, dx, dy):
    """Euclidean distance in metres from every grid node to the nearest True cell."""
    ny, nx = mask.shape
    if not np.any(mask):
        return np.full((ny, nx), 1e9)
    big = 1.0e20
    f = np.where(mask, 0.0, big)
    for j in range(ny):
        f[j, :] = _edt_1d(f[j, :]) * dx * dx
    for i in range(nx):
        f[:, i] = _edt_1d(f[:, i]) * dy * dy
    return np.sqrt(np.maximum(f, 0.0))


def components(mask, truth_mask=None):
    """4-connected components of boolean mask -> list of (size, overlap)."""
    ny, nx = mask.shape
    seen = np.zeros((ny, nx), dtype=bool)
    out = []
    for j in range(ny):
        row = mask[j]
        for i in range(nx):
            if not row[i] or seen[j, i]:
                continue
            stack = [(j, i)]
            seen[j, i] = True
            size = 0
            overlap = 0
            while stack:
                cj, ci = stack.pop()
                size += 1
                if truth_mask is not None and truth_mask[cj, ci]:
                    overlap += 1
                if cj > 0 and mask[cj - 1, ci] and not seen[cj - 1, ci]:
                    seen[cj - 1, ci] = True
                    stack.append((cj - 1, ci))
                if cj + 1 < ny and mask[cj + 1, ci] and not seen[cj + 1, ci]:
                    seen[cj + 1, ci] = True
                    stack.append((cj + 1, ci))
                if ci > 0 and mask[cj, ci - 1] and not seen[cj, ci - 1]:
                    seen[cj, ci - 1] = True
                    stack.append((cj, ci - 1))
                if ci + 1 < nx and mask[cj, ci + 1] and not seen[cj, ci + 1]:
                    seen[cj, ci + 1] = True
                    stack.append((cj, ci + 1))
            out.append((size, overlap))
    return out


def count_components_ge(comps, amin):
    return sum(1 for size, _ in comps if size >= amin)


class TruthCache:
    def __init__(self, scene, truth, feat):
        self.scene = scene
        self.truth = truth
        self.feat = feat
        self.nx, self.ny = feat["nx"], feat["ny"]
        self.dx, self.dy = float(feat["dx"]), float(feat["dy"])
        self.domain_cells = self.nx * self.ny
        self.active = [c for c in CLASSES if float(np.sum(truth[c])) > 0.05]
        self.tmask = {}
        self.tsum = {}
        self.amin = {}
        self.ctruth = {}
        self.boundary_edges = {}
        self.boundary_len = {}
        self.dist = {}
        self.brier_den = self.domain_cells
        for c in self.active:
            t = truth[c]
            tm = t >= 0.5
            self.tmask[c] = tm
            self.tsum[c] = int(np.sum(tm))
            self.amin[c] = max(0.05 * self.tsum[c], 4.0)
            comps = components(tm)
            self.ctruth[c] = count_components_ge(comps, self.amin[c])
            bh = tm[:, :-1] != tm[:, 1:]
            bv = tm[:-1, :] != tm[1:, :]
            self.boundary_edges[c] = int(np.sum(bh) + np.sum(bv))
            self.boundary_len[c] = (int(np.sum(bh)) + int(np.sum(bv))) * self.dx
            self.dist[c] = edt_sources(tm, self.dx, self.dy) if self.boundary_edges[c] > 0 else None


def _class_metrics(u, t, tc, c):
    u = np.clip(np.nan_to_num(u, nan=0.0, posinf=1.0, neginf=0.0), 0.0, 1.0)
    t = np.clip(np.nan_to_num(t, nan=0.0), 0.0, 1.0)
    tm = tc.tmask[c]
    sm = u >= 0.5
    inter = int(np.sum(sm & tm))
    union = int(np.sum(sm | tm))
    iou05 = inter / union if union > 0 else 0.0
    recall05 = inter / tc.tsum[c] if tc.tsum[c] > 0 else 0.0
    ssum = int(np.sum(sm))
    precision05 = inter / ssum if ssum > 0 else 0.0
    soft_inter = float(np.sum(np.minimum(u, t)))
    soft_union = float(np.sum(np.maximum(u, t)))
    soft_iou = soft_inter / soft_union if soft_union > 1e-9 else 0.0
    brier = float(np.mean((u - t) ** 2))
    comps = components(sm, tm)
    amin = tc.amin[c]
    comp05 = count_components_ge(comps, amin)
    all_size = sum(s for s, _ in comps)
    largest = max((s for s, _ in comps), default=0) / all_size if all_size > 0 else 0.0
    false_comps = [(s, o) for s, o in comps if s >= 2 and o < 0.1 * s]
    island_cells = int(np.sum(sm & ~tm))
    leak = island_cells / tc.tsum[c] if tc.tsum[c] > 0 else 0.0
    miss = int(np.sum(tm & ~sm)) / tc.tsum[c] if tc.tsum[c] > 0 else 0.0
    off = sm & ~tm
    if np.any(off) and tc.dist[c] is not None:
        pen95 = float(np.percentile(tc.dist[c][off], 95))
    else:
        pen95 = 0.0
    # contour leak rate over truth boundary edges
    be = 0
    leaks = 0
    th = tm[:, :-1] != tm[:, 1:]
    if np.any(th):
        be += int(np.sum(th))
        leaks += int(np.sum(th & (tm[:, :-1] == False) & sm[:, :-1]))
        leaks += int(np.sum(th & (tm[:, 1:] == False) & sm[:, 1:]))
    tv = tm[:-1, :] != tm[1:, :]
    if np.any(tv):
        be += int(np.sum(tv))
        leaks += int(np.sum(tv & (tm[:-1, :] == False) & sm[:-1, :]))
        leaks += int(np.sum(tv & (tm[1:, :] == False) & sm[1:, :]))
    contour_leak = leaks / be if be > 0 else 0.0
    # transition width / continuity
    band_cells = int(np.sum((u > 0.1) & (u < 0.9)))
    bl = tc.boundary_len[c]
    if bl > 0:
        w_eff = band_cells * tc.dx * tc.dy / bl
    else:
        w_eff = float("nan")
    ex = np.abs(u[:, :-1] - u[:, 1:]).ravel()
    ey = np.abs(u[:-1, :] - u[1:, :]).ravel()
    e = np.concatenate([ex, ey])
    j95 = float(np.percentile(e, 95)) if e.size else 0.0
    jmax = float(np.max(e)) if e.size else 0.0
    return {
        "soft_iou": soft_iou,
        "brier": brier,
        "iou05": iou05,
        "precision05": precision05,
        "recall05": recall05,
        "comp05": comp05,
        "comp_truth": tc.ctruth[c],
        "largest_share": largest,
        "island_area": island_cells / tc.domain_cells,
        "leak_area": leak,
        "miss_area": miss,
        "pen95_over_wchart": pen95 / float(tc.feat["w_chart"]),
        "pen95_m": pen95,
        "contour_leak_rate": contour_leak,
        "w_eff_m": w_eff,
        "w_eff_over_hmed": w_eff / float(tc.feat["h_med"]) if math.isfinite(w_eff) else float("nan"),
        "w_eff_over_wref": w_eff / W_REF[tc.scene] if math.isfinite(w_eff) else float("nan"),
        "w_eff_over_wchart": w_eff / float(tc.feat["w_chart"]) if math.isfinite(w_eff) else float("nan"),
        "j95": j95,
        "jmax": jmax,
        "false_components": len(false_comps),
        "speckle_components": sum(1 for s, _ in comps if s <= 4),
        "speckle_cells": sum(s for s, _ in comps if s <= 4),
    }


def evaluate_fields(scene, fields, tc, feat, keep_masks=False):
    nx, ny = feat["nx"], feat["ny"]
    out = {"scene": scene, "classes": {}, "artifacts": {}}
    masks = {}
    false_rings_total = 0
    speckle_components = 0
    speckle_cells = 0
    for c in CLASSES:
        u = np.clip(np.nan_to_num(fields.get(c, np.zeros((ny, nx))), nan=0.0), 0.0, 1.0)
        sm = u >= 0.5
        masks[c] = sm
        if c in tc.active:
            m = _class_metrics(u, tc.truth[c], tc, c)
            out["classes"][c] = m
            false_rings_total += m["false_components"]
            speckle_components += m["speckle_components"]
            speckle_cells += m["speckle_cells"]
        elif float(np.max(u)) >= 0.05:
            comps = components(sm)
            fc = [(s, o) for s, o in comps if s >= 2]
            false_rings_total += len(fc)
            speckle_components += sum(1 for s, _ in comps if s <= 4)
            speckle_cells += sum(s for s, _ in comps if s <= 4)
    # artefacts
    art = {
        "false_rings": false_rings_total,
        "speckle_components": speckle_components,
        "speckle_cells": speckle_cells,
    }
    if "channel" in masks:
        ch = masks["channel"]
        if "channel" in tc.tsum:
            t = tc.tmask["channel"]
            art["channel_merged_area_frac"] = float(np.sum(ch & ~t)) / tc.domain_cells
        else:
            art["channel_merged_area_frac"] = float(np.sum(ch)) / tc.domain_cells
    else:
        art["channel_merged_area_frac"] = 0.0
    bridged = 0
    merged_delta = 0
    for c in tc.active:
        m = out["classes"][c]
        merged_delta += m["comp05"] - m["comp_truth"]
        if m["comp_truth"] >= 2 and m["comp05"] < m["comp_truth"]:
            bridged += 1
    art["bridged_classes"] = bridged
    art["component_delta_sum"] = merged_delta
    land = feat["land"] > 0.5
    if np.any(land):
        wall_cells = 0
        soft_leaks = []
        for c in tc.active:
            if c == "wall":
                continue  # truth wall band itself straddles the coast/quay land edge
            wall_cells += int(np.sum(masks[c] & land))
            u_c = np.clip(np.nan_to_num(fields.get(c, np.zeros((ny, nx))), nan=0.0), 0.0, 1.0)
            soft_leaks.append(float(np.mean(u_c[land])))
        art["wall_crossing_area_frac"] = wall_cells / tc.domain_cells
        art["soft_land_leak"] = float(np.mean(soft_leaks)) if soft_leaks else 0.0
    else:
        art["wall_crossing_area_frac"] = 0.0
        art["soft_land_leak"] = 0.0
    water = feat["water"] > 0.5
    if np.any(water):
        allv = np.stack([np.clip(np.nan_to_num(fields.get(c, np.zeros((ny, nx))), nan=0.0), 0.0, 1.0)
                         for c in CLASSES], axis=0)
        art["collapse_frac"] = float(np.mean(np.max(allv, axis=0)[water] < 0.1))
        stds = [float(np.std(allv[CLASSES.index(c)][water])) for c in tc.active]
        art["field_std_max"] = max(stds) if stds else 0.0
    else:
        art["collapse_frac"] = 0.0
        art["field_std_max"] = 0.0
    if scene == "bank_in_channel":
        art["persistence_erased_bank"] = 1 if (
            "bank" in out["classes"] and out["classes"]["bank"]["recall05"] < 0.60) else 0
    else:
        art["persistence_erased_bank"] = 0
    out["artifacts"] = art
    # nested cross-talk
    if scene == "bank_in_channel" and all(c in tc.tmask for c in ("bank", "channel")):
        xt = {}
        claim = {}
        for r in ("bank", "channel"):
            sr = masks[r]
            for s in ("bank", "channel"):
                ts = tc.tmask[s]
                denom = max(tc.tsum[s], 1)
                xt[f"{r}->{s}"] = float(np.sum(sr & ts & ~tc.tmask[r])) / denom
                claim[f"{r}->{s}"] = float(np.sum(sr & ts)) / denom
        out["xt"] = xt
        out["claim"] = claim
        if "bank" in out["classes"]:
            out["child_recall"] = out["classes"]["bank"]["recall05"]
            out["child_soft_iou"] = out["classes"]["bank"]["soft_iou"]
        if "channel" in out["classes"]:
            out["parent_recall"] = out["classes"]["channel"]["recall05"]
            out["parent_soft_iou"] = out["classes"]["channel"]["soft_iou"]
        if "child_soft_iou" in out and "parent_soft_iou" in out:
            out["nested_soft_iou"] = 0.5 * (out["child_soft_iou"] + out["parent_soft_iou"])
    if keep_masks:
        out["masks"] = masks
    return out


def gate_flags(scene, ev, tc):
    """Per-scene gate pass flags (worst-case over active classes)."""
    cls = ev["classes"]
    active = tc.active
    single = len(active) == 1
    ident = all(cls[c]["iou05"] >= 0.70 and cls[c]["brier"] <= 0.18 for c in active)
    coh = True
    for c in active:
        m = cls[c]
        allow = max(1, int(math.ceil(1.5 * m["comp_truth"])))
        if m["comp05"] > allow or m["largest_share"] < 0.85 or m["island_area"] > 0.02:
            coh = False
        if single and m["comp05"] != 1:
            coh = False
    rings = True
    if scene == "flat_shelf":
        rings = ev["artifacts"]["false_rings"] == 0
    leak = True
    if scene != "bank_in_channel":
        for c in active:
            m = cls[c]
            if (m["leak_area"] > 0.15 or m["miss_area"] > 0.20 or
                    m["pen95_over_wchart"] > 0.50 or m["contour_leak_rate"] > 0.10):
                leak = False
    xt_ok = True
    if scene == "bank_in_channel":
        xt = ev.get("xt", {})
        for key in ("bank->channel", "channel->bank"):
            if xt.get(key, 0.0) > 0.10:
                xt_ok = False
    trans = True
    for c in active:
        m = cls[c]
        if not math.isfinite(m["w_eff_m"]):
            continue
        if (m["j95"] > 0.25 or m["jmax"] > 0.60 or m["w_eff_over_hmed"] < 0.5 or
                m["w_eff_over_wref"] > 0.75):
            trans = False
    nested_ok = True
    if scene == "bank_in_channel":
        if ev.get("child_recall", 0.0) < 0.60 or ev.get("parent_recall", 0.0) < 0.80:
            nested_ok = False
    return {
        "identity": bool(ident),
        "coherence": bool(coh),
        "false_rings": bool(rings),
        "leakage": bool(leak),
        "nested_crosstalk": bool(xt_ok),
        "nested_recall": bool(nested_ok),
        "transition": bool(trans),
    }
