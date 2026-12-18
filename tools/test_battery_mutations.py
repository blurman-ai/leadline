#!/usr/bin/env python3
"""Mutation set for tools/verify_morph.py (the orchestrator's independent battery).

Before a battery verdict is trusted, inject known defects into predictions over a
scene with known truth and confirm the battery catches each one. Negative controls
must never PASS. Taxonomy follows docs/RESEARCH_LOOP.md ("Circular evidence" /
"Validation of the battery itself"):
  1. negative control (random masks)
  2. class swapped (closed elevation read as depression)
  3. boundary flood (mask dilated past the object ring)
  4. sub-resolution speckle (object fragmented / shrunk)
  5. wrong location (mask displaced from the true object)
  6. missing flank contrast (channel mask on one-sided / flat cross-section)
Verdict PASS on a mutated class is a miss and fails the run.

Usage: python3 tools/test_battery_mutations.py [--verbose]
"""
import argparse
import os
import sys

import numpy as np

TOOLS = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(TOOLS)
FIX = os.path.join(ROOT, 'tests', 'fixtures', 'synthetic', 'regions')
sys.path.insert(0, TOOLS)
from verify_morph import morph_report  # noqa: E402


def load(scene):
    base = os.path.join(FIX, scene)
    with open(base + '.grid') as f:
        head = f.readline().split()
    z = np.loadtxt(base + '.grid', skiprows=1)
    mem = np.load(base + '.members.npy')
    return z, mem, float(head[4])


def truth_pred(mem):
    return np.stack([mem[2] >= 50, mem[3] >= 50, mem[4] >= 50])


def verdict_for(text, cls):
    for line in text.splitlines():
        s = line.strip()
        if s.startswith(cls + ':'):
            return s
    raise KeyError(cls)


def is_pass(line):
    tok = line.split(':')[1].strip().split()
    return bool(tok) and tok[0].startswith('PASS')


def dilate(mask, n):
    g = mask.copy()
    for _ in range(n):
        m = g.copy()
        g[:-1] |= m[1:]
        g[1:] |= m[:-1]
        g[:, :-1] |= m[:, 1:]
        g[:, 1:] |= m[:, :-1]
    return g


def shift(mask, dy, dx):
    out = np.zeros_like(mask)
    ys = slice(max(0, dy), mask.shape[0] + min(0, dy))
    xs = slice(max(0, dx), mask.shape[1] + min(0, dx))
    ys0 = slice(max(0, -dy), mask.shape[0] + min(0, -dy))
    xs0 = slice(max(0, -dx), mask.shape[1] + min(0, -dx))
    out[ys, xs] = mask[ys0, xs0]
    return out


def mutate_cases():
    rng = np.random.default_rng(123)
    z, mem, dx = load('bank_in_channel')
    base = truth_pred(mem)
    ch, bk = base[0], base[2]

    cases = []

    # 1. negative control: random masks of the same size as the real objects
    rnd = np.zeros_like(base)
    for k, m in ((0, ch), (2, bk)):
        idx = rng.choice(m.size, int(m.sum()), replace=False)
        rnd[k].flat[idx] = True
    for k, name in ((0, 'channel'), (2, 'bank')):
        mut = base.copy()
        mut[k] = rnd[k]
        cases.append(('negative_control_random_' + name, z, mut, name,
                      'random mask must not pass'))

    # 2. class swapped: bank mask read as a closed depression (pit)
    mut = base.copy()
    mut[1] = bk
    cases.append(('class_swapped_bank_as_pit', z, mut, 'pit',
                  'closed elevation must not pass pit closure'))

    # 3. boundary flood: bank dilated into deeper water and channel widened
    mut = base.copy()
    mut[2] = dilate(bk, 12)
    cases.append(('boundary_flood_bank', z, mut, 'bank',
                  'dilated mask must fail ring-deeper closure'))
    mut = base.copy()
    mut[0] = dilate(ch, 12)
    cases.append(('boundary_flood_channel', z, mut, 'channel',
                  'widened mask must lose flank contrast or width ratio'))

    # 4. sub-resolution speckle: object fragmented into isolated cells
    mut = base.copy()
    mut[0] = np.zeros_like(ch)
    ys, xs = np.where(ch)
    for y, x in zip(ys[::40], xs[::40]):
        mut[0][y, x] = True
    cases.append(('sub_resolution_channel', z, mut, 'channel',
                  'speckle below 30 cells must be INSUFFICIENT, not PASS'))

    # 5. wrong location: channel mask displaced across the scene
    mut = base.copy()
    mut[0] = shift(ch, 25, 0)
    cases.append(('wrong_location_channel', z, mut, 'channel',
                  'displaced mask must fail the flank test'))

    # 6. missing flank contrast: the mask stays, one side becomes a deep basin
    #    (deeper than the axis) while the other flank stays shelf: a one-sided
    #    deepening is a slope/basin edge, not a channel
    z2 = z.copy()
    ys, xs = np.where(ch)
    y0, y1, x0, x1 = ys.min(), ys.max(), xs.min(), xs.max()
    cy = int(round(0.5 * (y0 + y1)))
    yy = np.arange(z.shape[0])[:, None]
    z2[cy:, x0:x1 + 1] = 20.0 + (yy[cy:] - cy) * 0.1
    cases.append(('missing_flank_contrast', z2, base, 'channel',
                  'one-sided deepening must fail the flank test'))

    # pit scene: speckle and displacement
    zp, memp, dxp = load('pit_in_shelf')
    pit = memp[3] >= 50
    bp = np.stack([np.zeros_like(pit), pit, np.zeros_like(pit)])
    mut = bp.copy()
    mut[1] = np.zeros_like(pit)
    ys, xs = np.where(pit)
    for y, x in zip(ys[::25], xs[::25]):
        mut[1][y, x] = True
    cases.append(('sub_resolution_pit', zp, mut, 'pit',
                  'speckle must be INSUFFICIENT, not PASS'))
    mut = bp.copy()
    mut[1] = shift(pit, 15, 15)
    cases.append(('wrong_location_pit', zp, mut, 'pit',
                  'displaced pit mask must fail ring-shallower closure'))

    # bank_on_slope: bank read as pit
    zs, mems, dxs = load('bank_on_slope')
    sb = mems[4] >= 50
    bs = np.stack([np.zeros_like(sb), np.zeros_like(sb), sb])
    mut = bs.copy()
    mut[1] = sb
    cases.append(('class_swapped_slope_bank_as_pit', zs, mut, 'pit',
                  'slope bank must not pass pit closure'))
    return cases


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--verbose', action='store_true')
    args = ap.parse_args()

    # baseline: truth masks must PASS (battery is validated on truth first)
    z0, mem0, dx0 = load('bank_in_channel')
    base_text = morph_report(z0, truth_pred(mem0), dx0, 'baseline')
    zp, memp, dxp = load('pit_in_shelf')
    base2 = morph_report(zp, np.stack([np.zeros_like(memp[3] >= 50),
                                       memp[3] >= 50,
                                       np.zeros_like(memp[3] >= 50)]), dxp, 'baseline2')
    # wide flat-topped bank on a gentle slope (radius 32 cells at 40 m): v1.1 detrended with a
    # 2-cell high-pass (unit error) and failed it at closure 0.73; sigma must scale with radius
    yy, xx = np.mgrid[0:160, 0:160].astype(float)
    rr = np.hypot(xx - 80, yy - 80)
    zf = 8 + 0.02 * yy - 6.0 * np.clip((40 - rr) / 15, 0, 1)
    flat = np.zeros_like(rr, bool)
    base3 = morph_report(zf, np.stack([flat, flat, rr <= 32]), 40.0, 'flat_top_bank')
    baseline_ok = is_pass(verdict_for(base_text, 'channel')) and \
        is_pass(verdict_for(base_text, 'bank')) and \
        is_pass(verdict_for(base2, 'pit')) and \
        is_pass(verdict_for(base3, 'bank'))
    print(f'baseline truth masks PASS: {baseline_ok}')
    if args.verbose:
        print(base_text)
        print(base2)
    failures = 0 if baseline_ok else 1

    cases = mutate_cases()
    print(f'\n{"mutation":38s} {"class":8s} {"verdict":10s} caught  why')
    for name, z, pred, cls, why in cases:
        # every scene in tests/fixtures/synthetic/regions uses dx = 10 m
        text = morph_report(z, pred, 10.0, name)
        line = verdict_for(text, cls)
        passed = is_pass(line)
        caught = not passed
        if passed:
            failures += 1
        tok = line.split(':', 1)[1].strip().split()
        verdict = (tok[0] if tok else 'EMPTY') + (('*' if tok and tok[0].endswith('*') else ''))
        verdict = verdict.rstrip('*')
        print(f'{name:38s} {cls:8s} {verdict:10s} {"OK" if caught else "MISS":6s} {why}')
        if args.verbose:
            print('  ' + line)
            print(text)
    print(f'\nmutations caught: {len(cases) - failures}/{len(cases)}; failures={failures}')
    sys.exit(1 if failures else 0)


if __name__ == '__main__':
    main()
