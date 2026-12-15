#!/usr/bin/env python3
"""#220 candidate field palette. Each candidate maps chart-only base features (regions_bench TSV)
to soft memberships for the seven region classes. New methods register here; the scorer does not
change. No candidate receives truth memberships."""
from __future__ import annotations

import math

import numpy as np

from common import CLASSES, DX, NX, NY, gaussian_blur, ramp, screened_poisson


def _zeros():
    return {c: np.zeros((NY, NX), dtype=np.float64) for c in CLASSES}


def _onehot(codes, mapping):
    out = _zeros()
    for code, cls in mapping.items():
        out[cls] = np.maximum(out[cls], (np.rint(codes).astype(int) == code).astype(np.float64))
    return out


def _nz(a, default=0.0):
    return np.where(np.isfinite(a), a, default)


def memberships_218(feat):
    w = np.clip(_nz(feat["w_m"], 0.0), 0.0, None)
    steep = np.clip(_nz(feat["steep"], 0.0), 0.0, None)
    parallel = _nz(feat["parallel_deg"], 90.0)
    dens = _nz(feat["snd_density"], 0.0)
    plane = feat["snd_plane_rms"]
    pdev = _nz(feat["p1_chord_dev"], 0.0)
    mc = np.clip(0.7 * _nz(feat["m_chain"], 0.0) + 0.6 * _nz(feat["m_network"], 0.0) + 0.15 * _nz(feat["m_corridor"], 0.0), 0.0, 1.0)
    wide = ramp(w, 800.0, 3000.0)
    low_slope = 1.0 - ramp(steep, 0.004, 0.02)
    dens_r = ramp(dens, 0.5, 2.0)
    flat_snd = np.where(np.isfinite(plane), 1.0 - ramp(_nz(plane, 0.0), 1.0, 6.0), 0.5)
    relief = ramp(steep, 0.0015, 0.01)
    parallel_r = ramp(parallel, 3.0, 9.0)
    shape = ramp(pdev, 0.8, 3.0)
    comb = np.maximum(shape, 0.8 * parallel_r)
    non_ch = 1.0 - mc
    shelf_raw = non_ch * wide * low_slope * (0.2 + 0.8 * dens_r) * flat_snd
    curved_raw = non_ch * comb * relief * np.maximum(0.0, 1.0 - wide * low_slope)
    linear_raw = non_ch * (1.0 - comb) * relief * np.maximum(0.0, 1.0 - 0.8 * shelf_raw) + 0.01 * non_ch
    total = shelf_raw + linear_raw + curved_raw + mc
    total = np.where(total > 1e-9, total, 1.0)
    out = _zeros()
    out["shelf"] = shelf_raw / total
    out["slope"] = linear_raw / total
    out["bay"] = curved_raw / total
    out["channel"] = mc / total
    return out


def raw_scores(feat):
    """Chart-only per-class raw score (existing chart evidence + geometry, no truth)."""
    m = memberships_218(feat)
    valid = (np.rint(feat["feat_label"]).astype(int) > 0).astype(np.float64)
    label = np.rint(feat["feat_label"]).astype(int)
    corr = np.rint(feat["corr_label"]).astype(int)
    out = _zeros()
    flat_shelf = 1.0 - ramp(_nz(feat["grad_mag"], 0.0), 0.003, 0.010)
    out["shelf"] = np.maximum(m["shelf"], np.maximum(flat_shelf, (label == 1).astype(np.float64)))
    slope_sig = np.maximum(m["slope"], np.maximum((corr == 0).astype(np.float64), (label == 2).astype(np.float64)))
    out["slope"] = slope_sig
    out["bay"] = np.maximum(m["bay"], _nz(feat["corr_pit"], 0.0))
    ch_sig = np.maximum(m["channel"], np.maximum(_nz(feat["corr_ch"], 0.0), _nz(feat["chain_ch"], 0.0)))
    out["channel"] = ch_sig
    out["bank"] = np.maximum(np.clip(_nz(feat["bank_mu"], 0.0), 0.0, 1.0), _nz(feat["corr_bank"], 0.0)) * valid
    pit_sig = np.maximum(_nz(feat["corr_pit"], 0.0), np.clip(_nz(-feat["curv_kc"], 0.0) / 0.7, 0.0, 1.0))
    out["pit"] = pit_sig * valid
    wd = np.minimum(_nz(feat["d_wall"], 1e9), _nz(feat["d_land"], 1e9))
    out["wall"] = np.where(wd < 1e8, 1.0 - ramp(wd, 8.0, 42.0), 0.0)
    return out


def chart_conductance(feat):
    """Edge conductance from the chart P1 depth/contour geometry (no truth)."""
    z = _nz(feat["z_p1"], 0.0)
    dzx = np.abs(z[:, 1:] - z[:, :-1]) / DX
    dzy = np.abs(z[1:, :] - z[:-1, :]) / DX
    gx = np.exp(-((dzx / 0.12) ** 2))
    gy = np.exp(-((dzy / 0.12) ** 2))
    return gx, gy


REGISTRY = {}


def register(name):
    def deco(fn):
        REGISTRY[name] = fn
        return fn

    return deco


@register("feature_label")
def _feature_label(feat):
    return _onehot(feat["feat_label"], {1: "shelf", 2: "slope", 3: "pit", 4: "bank", 5: "channel", 6: "bank"})


@register("feature_label_coherent")
def _feature_label_coherent(feat):
    return _onehot(feat["feat_label_coh"], {1: "shelf", 2: "slope", 3: "pit", 4: "bank", 5: "channel", 6: "bank"})


@register("corridor")
def _corridor(feat):
    return _onehot(feat["corr_label"], {0: "slope", 1: "channel", 2: "pit", 3: "bank", 4: "bank"})


@register("curvature")
def _curvature(feat):
    out = _zeros()
    valid = (np.rint(feat["feat_label"]).astype(int) > 0).astype(np.float64)
    out["bank"] = np.clip(_nz(feat["bank_mu"], 0.0), 0.0, 1.0) * valid
    neg = np.clip(_nz(-feat["curv_kc"], 0.0) / 0.7, 0.0, 1.0) * valid
    out["channel"] = neg
    out["pit"] = neg
    return out


@register("bank_pit_flat")
def _bank_pit_flat(feat):
    return _onehot(feat["flat_feat"], {1: "bank", 2: "pit"})


@register("bank_pit_lift")
def _bank_pit_lift(feat):
    return _onehot(feat["lift_feat"], {1: "bank", 2: "pit"})


@register("flow_accum")
def _flow_accum(feat):
    out = _zeros()
    out["channel"] = np.clip(_nz(feat["flow_ch"], 0.0), 0.0, 1.0)
    out["pit"] = np.clip(_nz(feat["flow_sink"], 0.0), 0.0, 1.0)
    return out


@register("merge_tree")
def _merge_tree(feat):
    out = _zeros()
    deep = _nz(feat["merge_deep"], 0.0)
    shallow = _nz(feat["merge_shallow"], 0.0)
    dmax = max(float(np.max(deep)), 1e-9)
    smax = max(float(np.max(shallow)), 1e-9)
    out["channel"] = np.clip(deep / dmax, 0.0, 1.0)
    out["pit"] = np.clip(deep / dmax, 0.0, 1.0)
    out["bank"] = np.clip(shallow / smax, 0.0, 1.0)
    return out


@register("profile_chain")
def _profile_chain(feat):
    out = _zeros()
    out["channel"] = np.clip(_nz(feat["chain_ch"], 0.0), 0.0, 1.0)
    return out


@register("thalweg_network")
def _thalweg_network(feat):
    out = _zeros()
    out["channel"] = np.clip(_nz(feat["thalweg_ch_cov"], 0.0), 0.0, 1.0)
    out["bank"] = np.clip(_nz(feat["thalweg_ri_cov"], 0.0), 0.0, 1.0)
    return out


@register("skeleton_raw")
def _skeleton_raw(feat):
    out = _zeros()
    out["channel"] = np.clip(_nz(feat["skel_raw_cov"], 0.0), 0.0, 1.0)
    return out


@register("skeleton_thalweg")
def _skeleton_thalweg(feat):
    out = _zeros()
    out["channel"] = np.clip(_nz(feat["skel_flat_cov"], 0.0), 0.0, 1.0)
    return out


@register("cand_218_ramp")
def _cand_218_ramp(feat):
    return memberships_218(feat)


@register("neg_218_threshold")
def _neg_218_threshold(feat):
    m = memberships_218(feat)
    out = _zeros()
    for c in ("shelf", "slope", "bay", "channel"):
        out[c] = (m[c] >= 0.5).astype(np.float64)
    return out


@register("neg_random")
def _neg_random(feat):
    out = _zeros()
    for k, c in enumerate(CLASSES):
        ii = np.arange(NX)[None, :]
        jj = np.arange(NY)[:, None]
        h = np.sin((ii + 1) * (12.9898 + 3.1 * k) + (jj + 1) * (78.233 + 5.7 * k) + 11.3 * k) * 43758.5453
        out[c] = h - np.floor(h)
    return out


@register("neg_coarse_smoothing")
def _neg_coarse_smoothing(feat):
    base = raw_scores(feat)
    out = _zeros()
    for c in CLASSES:
        out[c] = np.clip(gaussian_blur(base[c], 6.0), 0.0, 1.0)
    return out


@register("screened_poisson")
def _screened_poisson(feat):
    base = raw_scores(feat)
    cond = chart_conductance(feat)
    out = _zeros()
    for c in CLASSES:
        out[c] = np.clip(screened_poisson(base[c], alpha=4.0, iters=120, conductance=cond), 0.0, 1.0)
    return out


@register("coupled_diffusion")
def _coupled_diffusion(feat):
    """Two-sided screened diffusion prototype: channel and bank/membership fields share chart
    geometry but have asymmetric cross-permeability (bank can sit inside channel; channel is not
    erased by bank; contours/biases stay sharp via conductance from the chart depth)."""
    base = raw_scores(feat)
    cond = chart_conductance(feat)
    out = _zeros()
    for c in ("shelf", "slope", "bay", "channel", "bank", "pit", "wall"):
        out[c] = np.clip(screened_poisson(base[c], alpha=2.5, iters=90, conductance=cond), 0.0, 1.0)
    # asymmetric nesting: bank keeps its value where channel is strong; channel is not attenuated by bank
    for c in ("shelf", "slope", "bay"):
        out[c] = np.clip(out[c] * np.maximum(0.0, 1.0 - 0.6 * np.maximum(out["channel"], out["bank"])), 0.0, 1.0)
    return out


def build_candidates(feat):
    return {name: fn(feat) for name, fn in REGISTRY.items()}
