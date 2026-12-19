#!/usr/bin/env python3
"""Closed truth scorer for the region classifier on synthetic scenes (orchestrator-owned).

The morphology battery (verify_morph.py) only judges masks that were emitted: an EMPTY class
passes it, so deleting a hard class looks like a fix. This scorer measures recall against the
generator's truth memberships (>= 50) per object:

- channel: pixel IoU, recall, precision.
- pit / bank: per truth component (>= 30 cells) detected when >= 25 % of its cells are
  predicted. Each truth object is typed from the dense TRUTH grid alone (never the TIN or the
  classifier): `closed` when it passes the battery closure test on the truth grid (>= 0.75,
  detrend sigma 2 x radius) — the class definition P-pi1/P-ba1 holds, so missing it is a
  detector defect; `unclosed` otherwise (in-channel shoals below the channel shoulders, objects
  on a slope whose downhill ring is deeper). `unclosed` recall is reported, not scored.
  False positives: predicted components (>= 30 cells) with < 10 % of their cells inside the
  same-class truth dilated by 3 cells.

`--selftest` runs the scorer on truth, empty and displaced predictions; it must report
recall 1 / 0 / low before a verdict is used.

Usage:
  python3 tools/score_region_truth.py --classifier <prototype.py> --scene-dir DIR [--tsv-dir DIR]
      [--scenes a,b,...] [--tag NAME] [--out results.tsv]
  python3 tools/score_region_truth.py --selftest --scene-dir DIR --scenes compound_reach
"""
import argparse
import os
import sys
import time

import numpy as np

TOOLS = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, TOOLS)
from verify_morph import closure_test, components  # noqa: E402

THR = 50


def dilate(m, n):
    g = m.copy()
    for _ in range(n):
        k = g.copy()
        g[:-1] |= k[1:]; g[1:] |= k[:-1]; g[:, :-1] |= k[:, 1:]; g[:, 1:] |= k[:, :-1]
    return g


def score_masks(pred, mem, zgrid=None):
    """pred: dict channel/pit/bank -> bool array; mem: (7, ny, nx) uint8 truth; zgrid: dense
    truth depth used only to type truth objects closed / unclosed."""
    ch_t = mem[2] >= THR
    rows = {}
    p = pred['channel']
    inter = (p & ch_t).sum()
    ch_lab, ch_ncomp = components(p)
    ch_td = dilate(ch_t, 3)
    ch_fp_comps = 0
    for i in range(1, ch_ncomp + 1):
        c = ch_lab == i
        if c.sum() >= 30 and ch_td[c].mean() < 0.10:
            ch_fp_comps += 1
    if ch_t.any():
        rows['channel'] = dict(iou=inter / max((p | ch_t).sum(), 1), recall=inter / max(ch_t.sum(), 1),
                               precision=inter / max(p.sum(), 1), fp_cells=int((p & ~ch_t).sum()),
                               fp_comps=ch_fp_comps)
    else:  # no channel in truth: only false-positive cells/components are meaningful
        rows['channel'] = dict(fp_cells=int(p.sum()), fp_comps=ch_fp_comps)
    for k, cls in ((3, 'pit'), (4, 'bank')):
        t = mem[k] >= THR
        p = pred[cls]
        lab, n = components(t)
        objs = []
        for i in range(1, n + 1):
            c = lab == i
            if c.sum() < 30:
                continue
            ctx = 'closed'
            if zgrid is not None:
                r = closure_test(zgrid, c, 10.0, deeper=(cls == 'pit'))
                ctx = 'closed' if (r is not None and r[0] >= 0.75) else 'unclosed'
            objs.append((ctx, float(p[c].mean())))
        plab, pn = components(p)
        td = dilate(t, 3)
        fp = 0
        for i in range(1, pn + 1):
            c = plab == i
            if c.sum() >= 30 and td[c].mean() < 0.10:
                fp += 1
        inter = (p & t).sum()
        rows[cls] = dict(iou=inter / max((p | t).sum(), 1),
                         objects=len(objs), detected=sum(f >= 0.25 for _, f in objs),
                         closed_n=sum(c == 'closed' for c, _ in objs),
                         closed_det=sum(c == 'closed' and f >= 0.25 for c, f in objs),
                         unclosed_n=sum(c == 'unclosed' for c, _ in objs),
                         unclosed_det=sum(c == 'unclosed' and f >= 0.25 for c, f in objs),
                         fp_comps=fp)
    return rows


def fmt(scene, rows):
    c = rows['channel']
    if 'iou' in c:
        out = [f"{scene}: channel IoU={c['iou']:.2f} rec={c['recall']:.2f} prec={c['precision']:.2f}"]
    else:
        out = [f"{scene}: channel absent in truth, predicted cells={c['fp_cells']} fp_comps={c['fp_comps']}"]
    for cls in ('pit', 'bank'):
        r = rows[cls]
        out.append(f"  {cls}: det {r['detected']}/{r['objects']} (closed {r['closed_det']}/{r['closed_n']}, "
                   f"unclosed {r['unclosed_det']}/{r['unclosed_n']}) fp_comps={r['fp_comps']} IoU={r['iou']:.2f}")
    return '\n'.join(out)


def load_scene(scene_dir, scene, tsv_dir):
    mem = np.load(os.path.join(scene_dir, f'{scene}.members.npy'))
    zgrid = np.loadtxt(os.path.join(scene_dir, f'{scene}.grid'), skiprows=1)
    chart = os.path.join(scene_dir, f'{scene}.chart')
    tsv = os.path.join(scene_dir if tsv_dir is None else tsv_dir, f'{scene}.tsv')
    return mem, chart, tsv, zgrid


def selftest(scene_dir, scenes, tsv_dir):
    ok = True
    for sc in scenes:
        mem, _, _, zg = load_scene(scene_dir, sc, tsv_dir)
        truth = {'channel': mem[2] >= THR, 'pit': mem[3] >= THR, 'bank': mem[4] >= THR}
        empty = {k: np.zeros_like(v) for k, v in truth.items()}
        shifted = {k: np.roll(v, (40, 40), axis=(0, 1)) for k, v in truth.items()}
        rt, re, rs = score_masks(truth, mem, zg), score_masks(empty, mem, zg), score_masks(shifted, mem, zg)
        for cls in ('pit', 'bank'):
            if rt[cls]['objects'] == 0:
                good = (rt[cls]['detected'] == 0 and rt[cls]['fp_comps'] == 0
                        and re[cls]['detected'] == 0 and rs[cls]['detected'] == 0
                        and rs[cls]['fp_comps'] == 0)
            else:
                good = (rt[cls]['detected'] == rt[cls]['objects'] and rt[cls]['fp_comps'] == 0
                        and re[cls]['detected'] == 0 and rs[cls]['detected'] < rs[cls]['objects']
                        and rs[cls]['fp_comps'] > 0)
            ok &= good
            print(f"selftest {sc} {cls}: truth {rt[cls]['detected']}/{rt[cls]['objects']} fp={rt[cls]['fp_comps']}"
                  f" | empty {re[cls]['detected']} | shifted {rs[cls]['detected']} fp={rs[cls]['fp_comps']}"
                  f" -> {'OK' if good else 'BROKEN'}")
        if 'iou' not in rt['channel']:
            injected = {k: np.zeros_like(v) for k, v in truth.items()}
            injected['channel'][10:15, 10:30] = True
            ri = score_masks(injected, mem, zg)
            good = (rt['channel']['fp_cells'] == 0 and re['channel']['fp_cells'] == 0
                    and ri['channel']['fp_cells'] > 0 and ri['channel']['fp_comps'] > 0)
            ok &= good
            print(f"selftest {sc} channel-negative: truth fp {rt['channel']['fp_cells']} | injected fp "
                  f"{ri['channel']['fp_cells']} cells/{ri['channel']['fp_comps']} comps -> {'OK' if good else 'BROKEN'}")
            continue
        good = rt['channel']['iou'] == 1.0 and re['channel']['recall'] == 0.0 and rs['channel']['iou'] < 0.5
        ok &= good
        print(f"selftest {sc} channel: truth IoU {rt['channel']['iou']:.2f} | empty rec "
              f"{re['channel']['recall']:.2f} | shifted IoU {rs['channel']['iou']:.2f} -> {'OK' if good else 'BROKEN'}")
    return ok


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--classifier')
    ap.add_argument('--scene-dir', required=True)
    ap.add_argument('--tsv-dir')
    ap.add_argument('--scenes', required=True)
    ap.add_argument('--tag', default='')
    ap.add_argument('--out')
    ap.add_argument('--selftest', action='store_true')
    args = ap.parse_args()
    scenes = args.scenes.split(',')
    if args.selftest:
        sys.exit(0 if selftest(args.scene_dir, scenes, args.tsv_dir) else 1)
    from run_battery import classify_one, load_classifier
    P = load_classifier(args.classifier)
    tot = {}
    for cls in ('pit', 'bank'):
        for key in ('objects', 'detected', 'closed_n', 'closed_det', 'unclosed_n', 'unclosed_det',
                    'fp_comps'):
            tot[(cls, key)] = 0
    for key in ('fp_cells', 'fp_comps', 'positive_scenes', 'negative_scenes'):
        tot[('channel', key)] = 0
    tot[('channel', 'iou')] = []
    for sc in scenes:
        mem, chart, tsv, zg = load_scene(args.scene_dir, sc, args.tsv_dir)
        _, pred, _ = classify_one(P, chart, tsv)
        rows = score_masks({'channel': pred[0], 'pit': pred[1], 'bank': pred[2]}, mem, zg)
        print(fmt(sc, rows))
        for cls in ('pit', 'bank'):
            for key in ('objects', 'detected', 'closed_n', 'closed_det', 'unclosed_n', 'unclosed_det',
                        'fp_comps'):
                tot[(cls, key)] += rows[cls][key]
        tot[('channel', 'fp_cells')] += rows['channel']['fp_cells']
        tot[('channel', 'fp_comps')] += rows['channel']['fp_comps']
        if 'iou' in rows['channel']:
            tot[('channel', 'iou')].append(rows['channel']['iou'])
            tot[('channel', 'positive_scenes')] += 1
        else:
            tot[('channel', 'negative_scenes')] += 1
        if args.out:
            new = not os.path.exists(args.out)
            with open(args.out, 'a') as f:
                if new:
                    f.write('when\ttag\tclassifier\tscene\tclass\tmetric\tvalue\n')
                stamp = time.strftime('%Y-%m-%dT%H:%M:%S')
                for cls, r in rows.items():
                    for key, v in r.items():
                        f.write(f'{stamp}\t{args.tag}\t{args.classifier}\t{sc}\t{cls}\t{key}\t{v:.4g}\n')
    for cls in ('pit', 'bank'):
        print(f"TOTAL {cls}: det {tot[(cls, 'detected')]}/{tot[(cls, 'objects')]} "
              f"(closed {tot[(cls, 'closed_det')]}/{tot[(cls, 'closed_n')]}, unclosed "
              f"{tot[(cls, 'unclosed_det')]}/{tot[(cls, 'unclosed_n')]}) fp_comps={tot[(cls, 'fp_comps')]}")
    print(f"TOTAL channel fp: cells={tot[('channel', 'fp_cells')]} "
          f"comps={tot[('channel', 'fp_comps')]} "
          f"positive_scenes={tot[('channel', 'positive_scenes')]} "
          f"negative_scenes={tot[('channel', 'negative_scenes')]}")
    if tot[('channel', 'iou')]:
        print(f"TOTAL channel: median IoU {np.median(tot[('channel', 'iou')]):.2f} "
              f"min {min(tot[('channel', 'iou')]):.2f}")


if __name__ == '__main__':
    main()
