#!/usr/bin/env python3
"""#221 deterministic sweep of the five continuous landform-region families on the #220
synthetic testbed. One command produces RESULTS.json (byte-identical on repeat), RESULTS.md,
timing.tsv (machine-dependent) and gate PNGs under gates/221/."""
from __future__ import annotations

import argparse
import importlib
import inspect
import json
import math
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))
os.chdir(ROOT)

import features  # noqa: E402
import metrics  # noqa: E402
from compat import CLASSES, FIXTURES, SCENES, common220  # noqa: E402

FAMILY_MODULES = {
    "A": "candidates.A_screened_poisson",
    "B": "candidates.B_directed_label_prop",
    "C": "candidates.C_phase_field",
    "D": "candidates.D_persistence",
    "E": "candidates.E_aniso_flow",
}
SEMANTIC = {
    "flat_shelf": "flat_shelf_sparse",
    "linear_slope_stripes": "linear_slope_wavy",
    "curved_basin": "curved_basin_bend",
    "trapezoid_channel": "trapezoid_channel_shelf",
    "bank_in_channel": "nested_bank_in_channel",
    "pit_in_shelf": "pit_in_shelf",
    "bank_on_slope": "bank_on_slope",
    "bay_wall_channel": "bay_wall_channel",
}
ALL_CELLS = []
for _form in ("box", "simplex"):
    for _lf in (0.5, 1.0, 2.0):
        ALL_CELLS.append({
            "id": f"A_{_form}_l{_lf:g}", "family": "A", "variant": _form, "K_kind": "sym",
            "grid": {"l_factor": _lf, "form": _form},
            "nominal": _form == "box" and _lf == 1.0,
        })
for _k in ("sym", "dirA", "dirB"):
    for _lf in (0.5, 1.0, 2.0):
        ALL_CELLS.append({
            "id": f"B_{_k}_l{_lf:g}", "family": "B", "variant": _k, "K_kind": _k,
            "grid": {"l_factor": _lf},
            "nominal": _k == "sym" and _lf == 1.0,
        })
for _k in ("sym", "dirA", "dirB"):
    for _ef in (0.5, 1.0, 2.0):
        for _ld in (0.5, 2.0):
            ALL_CELLS.append({
                "id": f"C_{_k}_eps{_ef:g}_ld{_ld:g}", "family": "C", "variant": _k,
                "K_kind": _k, "grid": {"eps_factor": _ef, "lambda_d": _ld},
                "nominal": _k == "sym" and _ef == 1.0 and _ld == 2.0,
            })
for _rings in (1, 2):
    for _sf in (0.5, 1.0, 2.0):
        ALL_CELLS.append({
            "id": f"D_r{_rings}_sig{_sf:g}", "family": "D", "variant": "filtration",
            "K_kind": "filtration", "grid": {"rings": _rings, "sigma_factor": _sf},
            "nominal": _rings == 1 and _sf == 1.0,
        })
for _k in ("sym", "dirA", "dirB"):
    for _al in (0.05, 0.2, 0.5):
        for _rho in (0.5, 1.0):
            ALL_CELLS.append({
                "id": f"E_{_k}_a{_al:g}_rho{_rho:g}", "family": "E", "variant": _k,
                "K_kind": _k, "grid": {"alpha": _al, "rho_factor": _rho},
                "nominal": _k == "sym" and _al == 0.2 and _rho == 1.0,
            })
NOMINAL_CELL = {fam: next(c["id"] for c in ALL_CELLS if c["family"] == fam and c["nominal"])
                for fam in FAMILY_MODULES}
SCALE_AXIS = {
    "A": [f"A_box_l{lf:g}" for lf in (0.5, 1.0, 2.0)],
    "B": [f"B_sym_l{lf:g}" for lf in (0.5, 1.0, 2.0)],
    "C": [f"C_sym_eps{ef:g}_ld2" for ef in (0.5, 1.0, 2.0)],
    "D": [f"D_r1_sig{sf:g}" for sf in (0.5, 1.0, 2.0)],
    "E": [f"E_sym_a{al:g}_rho1" for al in (0.05, 0.2, 0.5)],
}
PLOT_SCENES = ["flat_shelf", "bank_in_channel", "bay_wall_channel"]
PLOT_CELLS = {
    "A": ["A_box_l1"],
    "B": ["B_sym_l1", "B_dirA_l1", "B_dirB_l1"],
    "C": ["C_sym_eps1_ld2", "C_dirA_eps1_ld2", "C_dirB_eps1_ld2"],
    "D": ["D_r1_sig1"],
    "E": ["E_sym_a0.2_rho1", "E_dirA_a0.2_rho1", "E_dirB_a0.2_rho1"],
}
FORBIDDEN = ("truth", "member", "answer", "ground")


class GuardedFeat(dict):
    """Chart-only feature mapping handed to candidates; blocks truth-like keys."""

    def __getitem__(self, key):
        low = str(key).lower()
        if any(tok in low for tok in FORBIDDEN):
            raise AssertionError(f"candidate tried to access forbidden key {key!r}")
        return super().__getitem__(key)

    def get(self, key, default=None):
        low = str(key).lower()
        if any(tok in low for tok in FORBIDDEN):
            raise AssertionError(f"candidate tried to access forbidden key {key!r}")
        return super().get(key, default)

    def __setitem__(self, key, value):
        low = str(key).lower()
        if any(tok in low for tok in FORBIDDEN):
            raise AssertionError(f"candidate tried to store forbidden key {key!r}")
        super().__setitem__(key, value)


def resolve_params(cell, feat):
    w = float(feat["w_chart"])
    h = float(feat["h_med"])
    g = cell["grid"]
    fam = cell["family"]
    if fam == "A":
        return {"l_lambda": g["l_factor"] * w, "form": g["form"]}
    if fam == "B":
        return {"l_lambda": g["l_factor"] * w, "K_kind": cell["K_kind"]}
    if fam == "C":
        return {"eps_factor": g["eps_factor"], "lambda_d": g["lambda_d"],
                "K_kind": cell["K_kind"], "h_med": h}
    if fam == "D":
        return {"sigma": g["sigma_factor"] * w, "rings": int(g["rings"])}
    if fam == "E":
        return {"alpha": g["alpha"], "rho_factor": g["rho_factor"], "K_kind": cell["K_kind"]}
    raise ValueError(fam)


def perturb_params(cell, feat, scale):
    p = dict(resolve_params(cell, feat))
    fam = cell["family"]
    if fam in ("A", "B"):
        p["l_lambda"] = p["l_lambda"] * scale
    elif fam == "C":
        p["eps_factor"] = p["eps_factor"] * scale
        p["lambda_d"] = p["lambda_d"] * scale
    elif fam == "D":
        p["sigma"] = p["sigma"] * scale
    elif fam == "E":
        p["alpha"] = min(1.0, max(1e-4, p["alpha"] * scale))
        p["rho_factor"] = p["rho_factor"] * scale
    return p


def ensure_bench():
    build = Path(os.environ.get("LEADLINE_BUILD_DIR", str(ROOT / "build/labs")))
    bench = build / "regions_bench"
    if not bench.exists():
        subprocess.run(["cmake", "-B", str(build), "-S", str(ROOT), "-G", "Ninja",
                        "-DCMAKE_BUILD_TYPE=Release", "-DLEADLINE_BUILD_LABS=ON"],
                       check=True, stdout=subprocess.DEVNULL, stderr=subprocess.STDOUT)
        subprocess.run(["cmake", "--build", str(build), "--target", "regions_bench",
                        "-j", str(os.cpu_count() or 1)], check=True,
                       stdout=subprocess.DEVNULL, stderr=subprocess.STDOUT)
    return bench


def run_bench(bench, chart, tsv, extra_args=None):
    cmd = [str(bench), "--chart", str(chart), "--out", str(tsv)]
    if extra_args:
        cmd += [str(a) for a in extra_args]
    subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.STDOUT)


def decimate_chart(src: Path, dst: Path, drop3of10=True):
    lines = src.read_text().splitlines()
    out = []
    i = 0
    snd_idx = 0
    while i < len(lines):
        line = lines[i]
        tok = line.split()
        if tok and tok[0] == "SOUNDING":
            n = int(tok[1])
            kept = []
            for k in range(n):
                p = lines[i + 1 + k]
                keep = True
                if drop3of10 and snd_idx % 10 < 3:
                    keep = False
                snd_idx += 1
                if keep:
                    kept.append(p)
            out.append(f"SOUNDING {len(kept)}")
            out.extend(kept)
            i += n + 1
            continue
        out.append(line)
        i += 1
    dst.parent.mkdir(parents=True, exist_ok=True)
    dst.write_text("\n".join(out) + "\n")


def upsample_fields(fields, nx_f, ny_f, dx_f, dy_f, dx_c, dy_c):
    out = {}
    for c, a in fields.items():
        ny_c, nx_c = a.shape
        if nx_c == nx_f and ny_c == ny_f:
            out[c] = a
            continue
        xs = np.arange(nx_f) * dx_f / dx_c
        ys = np.arange(ny_f) * dy_f / dy_c
        x0 = np.clip(np.floor(xs).astype(int), 0, nx_c - 1)
        y0 = np.clip(np.floor(ys).astype(int), 0, ny_c - 1)
        x1 = np.clip(x0 + 1, 0, nx_c - 1)
        y1 = np.clip(y0 + 1, 0, ny_c - 1)
        tx = np.clip(xs - x0, 0.0, 1.0)[None, :]
        ty = np.clip(ys - y0, 0.0, 1.0)[:, None]
        a00 = a[np.ix_(y0, x0)]
        a10 = a[np.ix_(y0, x1)]
        a01 = a[np.ix_(y1, x0)]
        a11 = a[np.ix_(y1, x1)]
        out[c] = (a00 * (1 - tx) + a10 * tx) * (1 - ty) + (a01 * (1 - tx) + a11 * tx) * ty
    return out


def strip_runtime(obj):
    if isinstance(obj, dict):
        return {k: strip_runtime(v) for k, v in obj.items() if k not in ("runtime_s",)}
    if isinstance(obj, list):
        return [strip_runtime(v) for v in obj]
    return obj


def sanitize(obj):
    if isinstance(obj, dict):
        return {str(k): sanitize(v) for k, v in obj.items()}
    if isinstance(obj, (list, tuple)):
        return [sanitize(v) for v in obj]
    if isinstance(obj, (np.integer,)):
        return int(obj)
    if isinstance(obj, (np.floating, float)):
        v = float(obj)
        if not math.isfinite(v):
            return None
        return round(v, 6)
    if isinstance(obj, (np.bool_, bool)):
        return bool(obj)
    if isinstance(obj, np.ndarray):
        return sanitize(obj.tolist())
    return obj


class Runner:
    def __init__(self, args):
        self.args = args
        self.features_dir = Path(args.features_dir)
        self.features_dir.mkdir(parents=True, exist_ok=True)
        self.fixtures = Path(args.fixtures)
        self.timing = []
        self.cand_mod = {fam: importlib.import_module(mod) for fam, mod in FAMILY_MODULES.items()}
        for fam, mod in self.cand_mod.items():
            sig = inspect.signature(mod.run)
            assert len(sig.parameters) == 2, f"{fam} run signature must take (feat, params)"
        self.controls = importlib.import_module("candidates.controls")
        self.baseline = importlib.import_module("candidates.baseline_218")
        self.bench = ensure_bench()
        self.guarded = {}
        self.truths = {}
        self.tcache = {}

    def check_guard(self, feat):
        for k in feat.keys():
            low = str(k).lower()
            if any(tok in low for tok in FORBIDDEN):
                raise AssertionError(f"truth-like key in candidate input: {k}")

    def call_candidate(self, fam, feat, params, label=""):
        self.check_guard(feat)
        t0 = time.perf_counter()
        fields = self.cand_mod[fam].run(feat, params)
        dt = time.perf_counter() - t0
        self.timing.append((label, dt))
        return fields, dt

    def build_scene(self, scene, tag="fine"):
        chart = self.fixtures / f"{scene}.chart"
        if tag == "fine":
            tsv = self.features_dir / f"{scene}.tsv"
            run_bench(self.bench, chart, tsv)
            t0 = time.perf_counter()
            feat = features.build_features(chart, tsv)
            self.timing.append((f"features:{scene}:fine", time.perf_counter() - t0))
            return feat
        if tag == "drop":
            drop_chart = self.features_dir / "stab_drop" / f"{scene}.chart"
            decimate_chart(chart, drop_chart)
            tsv = self.features_dir / "stab_drop" / f"{scene}.tsv"
            run_bench(self.bench, drop_chart, tsv)
            t0 = time.perf_counter()
            feat = features.build_features(drop_chart, tsv)
            self.timing.append((f"features:{scene}:drop30", time.perf_counter() - t0))
            return feat
        if tag == "coarse":
            tsv = self.features_dir / "coarse" / f"{scene}.tsv"
            tsv.parent.mkdir(parents=True, exist_ok=True)
            run_bench(self.bench, chart, tsv, ["--nx", "61", "--ny", "51", "--dx", "20", "--dy", "20"])
            t0 = time.perf_counter()
            feat = features.build_features(chart, tsv, nx=61, ny=51, dx=20.0, dy=20.0)
            self.timing.append((f"features:{scene}:coarse", time.perf_counter() - t0))
            return feat
        raise ValueError(tag)

    def run(self):
        results = {
            "meta": {
                "ticket": 221,
                "testbed": 220,
                "scenes": SCENES,
                "classes": CLASSES,
                "scene_map": {s: SEMANTIC[s] for s in SCENES},
                "w_ref": metrics.W_REF,
                "cells": ALL_CELLS,
                "nominal_cells": NOMINAL_CELL,
                "depth_band_max_m": 25.0,
                "floor_depth_m": 50.0,
            },
            "scenes": {},
            "negative_controls": {},
            "stability": {},
            "envelope": {},
        }
        result_scenes = [s for s in SCENES if not self.args.scenes or s in self.args.scenes.split(",")]
        self.scene_feats = {}
        scales_meta = {}
        for scene in result_scenes:
            feat = self.build_scene(scene, "fine")
            self.scene_feats[scene] = feat
            scales_meta[scene] = {
                "w_chart": float(feat["w_chart"]),
                "h_med": float(feat["h_med"]),
                "w_ref": float(metrics.W_REF[scene]),
            }
            truth = common220.load_truth(scene, self.fixtures)
            tc = metrics.TruthCache(scene, truth, feat)
            self.truths[scene] = truth
            self.tcache[scene] = tc
            self.guarded[scene] = GuardedFeat(feat)
            # D persistence preprocessing (cached in feat, chart-only)
            if "D" in self.cand_mod:
                t0 = time.perf_counter()
                self.cand_mod["D"].prepare(self.guarded[scene])
                self.timing.append((f"D_prepare:{scene}", time.perf_counter() - t0))
            scene_res = {}
            for cell in ALL_CELLS:
                params = resolve_params(cell, feat)
                fields, dt = self.call_candidate(cell["family"], self.guarded[scene], params,
                                                 f"{cell['id']}:{scene}")
                ev = metrics.evaluate_fields(scene, fields, tc, feat)
                gates = metrics.gate_flags(scene, ev, tc)
                entry = {
                    "family": cell["family"],
                    "variant": cell["variant"],
                    "K_kind": cell["K_kind"],
                    "grid": cell["grid"],
                    "nominal": cell["nominal"],
                    "params": {k: (round(v, 6) if isinstance(v, float) else v)
                               for k, v in params.items()},
                    "classes": ev["classes"],
                    "artifacts": ev["artifacts"],
                    "gates": gates,
                    "runtime_s": round(dt, 4),
                }
                for k in ("xt", "claim", "child_recall", "child_soft_iou", "parent_recall",
                          "parent_soft_iou", "nested_soft_iou"):
                    if k in ev:
                        entry[k] = ev[k]
                scene_res[cell["id"]] = entry
            # negative controls (binary truth indicator is calibration-only, from truth)
            ctrl = {}
            binary = {c: (truth[c] >= 0.5).astype(np.float64) for c in CLASSES}
            ev = metrics.evaluate_fields(scene, binary, tc, feat)
            ctrl["calib_binary_truth"] = {"classes": ev["classes"], "artifacts": ev["artifacts"],
                                           "gates": metrics.gate_flags(scene, ev, tc)}
            for name, fn, params in (
                ("neg_random", self.controls.random_field, {}),
                ("neg_constant", self.controls.constant_field, {}),
                ("neg_pure_harmonic", self.controls.pure_harmonic, {}),
                ("baseline_218", self.baseline.run, {}),
            ):
                t0 = time.perf_counter()
                fields = fn(self.guarded[scene], params)
                self.timing.append((f"{name}:{scene}", time.perf_counter() - t0))
                ev = metrics.evaluate_fields(scene, fields, tc, feat)
                ctrl[name] = {"classes": ev["classes"], "artifacts": ev["artifacts"],
                              "gates": metrics.gate_flags(scene, ev, tc),
                              "runtime_s": round(time.perf_counter() - t0, 4)}
            results["negative_controls"][scene] = ctrl
            results["scenes"][scene] = scene_res
        results["meta"]["scales"] = scales_meta

        # parameter perturbation envelope (+-20%) for nominal cells
        for scene in result_scenes:
            feat = self.scene_feats[scene]
            tc = self.tcache[scene]
            feat_g = self.guarded[scene]
            env_scene = {}
            for fam in FAMILY_MODULES:
                cell = next(c for c in ALL_CELLS if c["id"] == NOMINAL_CELL[fam])
                nominal = results["scenes"][scene][cell["id"]]
                e = {"nominal": {k: nominal[k] for k in ("gates", "classes", "artifacts")}}
                for tag, sc in (("lo", 0.8), ("hi", 1.2)):
                    params = perturb_params(cell, feat, sc)
                    fields, dt = self.call_candidate(fam, feat_g, params, f"env_{tag}:{cell['id']}:{scene}")
                    ev = metrics.evaluate_fields(scene, fields, tc, feat)
                    e[tag] = {
                        "params": sanitize(params),
                        "classes": ev["classes"],
                        "artifacts": ev["artifacts"],
                        "gates": metrics.gate_flags(scene, ev, tc),
                        "runtime_s": round(dt, 4),
                    }
                all_pass = True
                for tag in ("nominal", "lo", "hi"):
                    g = e[tag]["gates"]
                    applicable = ["identity", "coherence", "false_rings", "leakage",
                                  "nested_crosstalk", "nested_recall", "transition"]
                    if not all(g[k] for k in applicable):
                        all_pass = False
                e["envelope_all_gates_pass"] = bool(all_pass)
                env_scene[fam] = e
            results["envelope"][scene] = env_scene

        # barrier natural vs pinned comparison on the wall/coast scene (open question #5)
        if "bay_wall_channel" in result_scenes:
            scene = "bay_wall_channel"
            feat = self.scene_feats[scene]
            tc = self.tcache[scene]
            feat_nat = GuardedFeat(dict(feat))
            feat_nat.pop("_pers_cache", None)
            feat_nat["blocked_h"] = np.zeros_like(feat["blocked_h"])
            feat_nat["blocked_v"] = np.zeros_like(feat["blocked_v"])
            feat_nat["blocked_h"][:] = False
            feat_nat["blocked_v"][:] = False
            if "D" in self.cand_mod:
                self.cand_mod["D"].prepare(feat_nat)
            bc = {}
            for fam in FAMILY_MODULES:
                cell = next(c for c in ALL_CELLS if c["id"] == NOMINAL_CELL[fam])
                params = resolve_params(cell, feat)
                fields_nat, dt = self.call_candidate(fam, feat_nat, params,
                                                     f"barrier_natural:{cell['id']}:{scene}")
                ev_nat = metrics.evaluate_fields(scene, fields_nat, tc, feat)
                pinned = results["scenes"][scene][cell["id"]]
                bc[fam] = {
                    "pinned": {"gates": pinned["gates"], "artifacts": pinned["artifacts"],
                               "classes": pinned["classes"]},
                    "natural": {"gates": metrics.gate_flags(scene, ev_nat, tc),
                                "artifacts": ev_nat["artifacts"], "classes": ev_nat["classes"],
                                "runtime_s": round(dt, 4)},
                    "wall_crossing_delta": (pinned["artifacts"]["wall_crossing_area_frac"] -
                                            ev_nat["artifacts"]["wall_crossing_area_frac"]),
                }
            results["barrier_comparison"] = {"bay_wall_channel": bc}

        # stability battery: nominal cell under 30% sounding drop and one coarsening ring
        stab = {fam: {} for fam in FAMILY_MODULES}
        for scene in result_scenes:
            tc = self.tcache[scene]
            feat_fine = self.scene_feats[scene]
            variants = {}
            for tag in ("drop", "coarse"):
                feat_stab = self.build_scene(scene, tag)
                if tag == "coarse":
                    size_note = [61, 51, 20.0, 20.0]
                else:
                    size_note = None
                if "D" in self.cand_mod:
                    self.cand_mod["D"].prepare(feat_stab)
                variants[tag] = (feat_stab, GuardedFeat(feat_stab))
            for fam in FAMILY_MODULES:
                cell = next(c for c in ALL_CELLS if c["id"] == NOMINAL_CELL[fam])
                nominal_ev = results["scenes"][scene][cell["id"]]
                fam_res = {}
                stab_ok = True
                for tag in ("drop", "coarse"):
                    feat_s, feat_gs = variants[tag]
                    params = resolve_params(cell, feat_s)
                    fields, dt = self.call_candidate(fam, feat_gs, params,
                                                     f"stab_{tag}:{cell['id']}:{scene}")
                    if tag == "coarse":
                        fields = upsample_fields(fields, feat_fine["nx"], feat_fine["ny"],
                                                 float(feat_fine["dx"]), float(feat_fine["dy"]),
                                                 float(feat_s["dx"]), float(feat_s["dy"]))
                    ev = metrics.evaluate_fields(scene, fields, tc, feat_fine)
                    cls_delta = {}
                    worst_diou = 0.0
                    worst_dc = 0.0
                    ok = True
                    for c in tc.active:
                        diou = abs(ev["classes"][c]["iou05"] - nominal_ev["classes"][c]["iou05"])
                        dc = abs(ev["classes"][c]["comp05"] - nominal_ev["classes"][c]["comp05"])
                        cls_delta[c] = {"delta_iou05": diou, "delta_comp05": dc}
                        worst_diou = max(worst_diou, diou)
                        worst_dc = max(worst_dc, dc)
                        if diou > 0.10 + 1e-9 or dc > 1 + 1e-9:
                            ok = False
                    if not ok:
                        stab_ok = False
                    fam_res[tag] = {
                        "classes": cls_delta,
                        "worst_delta_iou05": worst_diou,
                        "worst_delta_comp05": worst_dc,
                        "pass": bool(ok),
                    }
                scale_ids = SCALE_AXIS[fam]
                pass_count = sum(1 for cid in scale_ids
                                 if results["scenes"][scene][cid]["gates"]["identity"])
                fam_res["scale_axis_cells"] = scale_ids
                fam_res["scale_identity_pass_count"] = int(pass_count)
                fam_res["scale_pass"] = bool(pass_count >= 2)
                fam_res["stability_gate"] = bool(stab_ok and pass_count >= 2)
                stab[fam][scene] = fam_res
        results["stability"] = stab
        return results


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default="backlog/glm/221/RESULTS.md")
    ap.add_argument("--json", default="backlog/glm/221/RESULTS.json")
    ap.add_argument("--fixtures", default=str(FIXTURES))
    ap.add_argument("--features-dir", default="data-local/regions221")
    ap.add_argument("--gates-dir", default="gates/221")
    ap.add_argument("--timing", default="data-local/regions221/timing.tsv")
    ap.add_argument("--scenes", default="")
    ap.add_argument("--skip-plots", action="store_true")
    args = ap.parse_args()
    t_start = time.perf_counter()
    runner = Runner(args)
    results = runner.run()
    stage_seconds = time.perf_counter() - t_start
    sweep_seconds = stage_seconds
    # runtime summary per candidate cell (median across scenes) and stages
    cell_times = {}
    for (label, dt) in runner.timing:
        if ":" in label and label.split(":")[0] in [c["id"] for c in ALL_CELLS]:
            cid = label.split(":")[0]
            cell_times.setdefault(cid, []).append(dt)
    runtime_summary = {}
    for cid, vals in cell_times.items():
        runtime_summary[cid] = {"median_s": float(np.median(vals)), "max_s": float(np.max(vals)),
                                "n": len(vals)}
    results["runtime_summary"] = runtime_summary
    results["sweep_total_s"] = round(sweep_seconds, 3)
    # write JSON (deterministic content: no wall-clock except runtime_summary which is timing!)
    json_result = json.loads(json.dumps(sanitize(results), sort_keys=True))
    # determinism contract: drop machine-dependent timing from RESULTS.json
    json_result = strip_runtime(json_result)
    json_result.pop("runtime_summary", None)
    json_result.pop("sweep_total_s", None)
    Path(args.json).parent.mkdir(parents=True, exist_ok=True)
    with open(args.json, "w") as f:
        json.dump(json_result, f, sort_keys=True, indent=1)
        f.write("\n")
    # timing file (machine-dependent, gitignored via data-local)
    timing_path = Path(args.timing)
    timing_path.parent.mkdir(parents=True, exist_ok=True)
    with open(timing_path, "w") as f:
        f.write("label\tseconds\n")
        for label, dt in runner.timing:
            f.write(f"{label}\t{dt:.6f}\n")
        for cid in sorted(runtime_summary):
            r = runtime_summary[cid]
            f.write(f"cell_median:{cid}\t{r['median_s']:.6f}\n")
        f.write(f"sweep_total\t{sweep_seconds:.6f}\n")
    # plots
    gate_paths = []
    if not args.skip_plots:
        import plot_gates
        gate_paths = plot_gates.make_gates(args.gates_dir, runner, results)
    sweep_seconds = time.perf_counter() - t_start
    import report221
    md = report221.build_md(results, runtime_summary, sweep_seconds, gate_paths, args)
    Path(args.out).parent.mkdir(parents=True, exist_ok=True)
    Path(args.out).write_text(md)
    print(f"wrote {args.json}, {args.out}, {timing_path}, {len(gate_paths)} gate PNGs")
    print(f"sweep wall {sweep_seconds:.1f} s")


if __name__ == "__main__":
    main()
