#!/usr/bin/env python3
"""Family D: deterministic 0D persistence / merge-tree hierarchy with persistence-weighted
barrier-guarded geodesic soft memberships (no hard basin labels, no argmax)."""
from __future__ import annotations

import heapq
import math

import numpy as np

from candidates import CLASSES
from features import barrier_blur, sigmoid

MAX_EXTREMA = 6


def _union_find_persistence(values, wm, blocked_h, blocked_v, ny, nx):
    """Sublevel 0D persistence on the grid; returns (birth_node, persistence, birth_value)."""
    parent = -np.ones(ny * nx, dtype=np.int32)
    active = np.zeros(ny * nx, dtype=bool)
    birth_node = np.full(ny * nx, -1, dtype=np.int32)
    birth_val = np.zeros(ny * nx, dtype=np.float64)
    pairs = []

    def find(x):
        root = x
        while parent[root] != root:
            root = parent[root]
        while parent[x] != root:
            nxt = parent[x]
            parent[x] = root
            x = nxt
        return root

    flat_vals = values.ravel()
    idx = np.flatnonzero(wm.ravel())
    order = idx[np.lexsort((idx, flat_vals[idx]))]
    for p in order:
        j, i = divmod(int(p), nx)
        nbrs = []
        if i > 0 and not blocked_h[j, i - 1] and active[p - 1]:
            nbrs.append(int(p - 1))
        if i < nx - 1 and not blocked_h[j, i] and active[p + 1]:
            nbrs.append(int(p + 1))
        if j > 0 and not blocked_v[j - 1, i] and active[p - nx]:
            nbrs.append(int(p - nx))
        if j < ny - 1 and not blocked_v[j, i] and active[p + nx]:
            nbrs.append(int(p + nx))
        active[p] = True
        parent[p] = p
        birth_node[p] = p
        birth_val[p] = flat_vals[p]
        if not nbrs:
            continue
        roots = []
        for q in nbrs:
            r = find(q)
            if r not in roots:
                roots.append(r)
        if len(roots) == 1:
            continue
        roots.sort(key=lambda r: (birth_val[r], birth_node[r]))
        elder = roots[0]
        for r in roots[1:]:
            pers = flat_vals[p] - birth_val[r]
            if pers > 0.0:
                pairs.append((int(birth_node[r]), float(pers), float(birth_val[r])))
            parent[r] = elder
        parent[p] = elder
    # remaining components: persistence to the maximum of the filtered value
    roots = set()
    for p in order:
        if active[p]:
            roots.add(find(int(p)))
    for r in roots:
        pers = float(flat_vals[order[-1]] - birth_val[r])
        if pers > 0.0:
            pairs.append((int(birth_node[r]), pers, float(birth_val[r])))
    return pairs


def _dijkstra(start, water, blocked_h, blocked_v, ny, nx, dx):
    dist = np.full(ny * nx, np.inf, dtype=np.float64)
    dist[start] = 0.0
    heap = [(0.0, start)]
    diag = dx * math.sqrt(2.0)
    wm = water > 0.5
    while heap:
        d, p = heapq.heappop(heap)
        if d != dist[p]:
            continue
        j, i = divmod(p, nx)
        for dj, di, step in ((0, 1, dx), (0, -1, dx), (1, 0, dx), (-1, 0, dx),
                             (1, 1, diag), (1, -1, diag), (-1, 1, diag), (-1, -1, diag)):
            nj, ni = j + dj, i + di
            if nj < 0 or nj >= ny or ni < 0 or ni >= nx:
                continue
            q = nj * nx + ni
            if not wm[nj, ni]:
                continue
            if dj == 0:
                edge_i = i if di > 0 else i - 1
                if blocked_h[j, edge_i]:
                    continue
            elif di == 0:
                edge_j = j if dj > 0 else j - 1
                if blocked_v[edge_j, i]:
                    continue
            else:
                edge_i = i if di > 0 else i - 1
                edge_j = j if dj > 0 else j - 1
                if blocked_h[j, edge_i] or blocked_v[edge_j, i]:
                    continue
            nd = d + step
            if nd < dist[q]:
                dist[q] = nd
                heapq.heappush(heap, (nd, q))
    return dist.reshape(ny, nx)


def _extract_extrema(feat, ring):
    water = feat["water"]
    wm = water > 0.5
    z = feat["z"]
    for _ in range(ring):
        z = barrier_blur(z, water, 1.0)
    ny, nx = z.shape
    relief = float(feat["relief"])
    min_pers = max(1e-6, 0.01 * relief)
    q = feat["q"]
    out = []
    for sign, scalar in ((1.0, z), (-1.0, -z)):
        pairs = _union_find_persistence(scalar, wm, feat["blocked_h"], feat["blocked_v"], ny, nx)
        pairs.sort(key=lambda t: (-t[1], t[0]))
        seen = set()
        kept = 0
        for node, pers, bval in pairs:
            if node in seen or pers < min_pers:
                continue
            seen.add(node)
            j, i = divmod(node, nx)
            weights = np.array([max(0.0, float(q[c][j, i])) for c in CLASSES])
            tot = float(weights.sum())
            if tot < 1e-6:
                continue
            weights /= tot
            out.append({
                "node": node, "persistence": pers, "sign": sign,
                "weights": weights, "values": scalar,
            })
            kept += 1
            if kept >= MAX_EXTREMA:
                break
    pmax = max((e["persistence"] for e in out), default=1.0)
    for e in out:
        e["dist"] = _dijkstra(e["node"], water, feat["blocked_h"], feat["blocked_v"], ny, nx,
                              float(feat["dx"]))
        e["amp"] = e["persistence"] / max(pmax, 1e-9)
    return out


def prepare(feat):
    cache = feat.get("_pers_cache")
    if cache is None:
        cache = {}
        feat["_pers_cache"] = cache
    for ring in (1, 2):
        if ring not in cache:
            cache[ring] = _extract_extrema(feat, ring)
    return cache


def run(feat, params):
    cache = prepare(feat)
    extrema = cache[int(params["rings"])]
    sigma = float(params["sigma"])
    ny, nx = feat["ny"], feat["nx"]
    fields = np.zeros((len(CLASSES), ny, nx), dtype=np.float64)
    log_complement = np.zeros((len(CLASSES), ny, nx), dtype=np.float64)
    for e in extrema:
        p_norm = e["amp"]
        decay = sigma * (p_norm + 0.1)
        kernel = p_norm * np.exp(-e["dist"] / max(decay, 1e-9)) * (feat["water"] > 0.5)
        kernel = np.clip(kernel, 0.0, 0.999)
        for k, c in enumerate(CLASSES):
            w = e["weights"][k]
            if w <= 1e-9:
                continue
            contrib = np.clip(w * kernel, 0.0, 0.999)
            log_complement[k] += np.log1p(-contrib)
    fields = 1.0 - np.exp(log_complement)
    return {c: np.clip(fields[k], 0.0, 1.0) for k, c in enumerate(CLASSES)}
