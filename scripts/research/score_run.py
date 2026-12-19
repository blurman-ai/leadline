#!/usr/bin/env python3
"""Harness scorer for one executor run (orchestrator-only; never mounted for executors).

Runs the closed batteries on <scratch>/prototype.py and appends one row per measurement to
<experiment>/battery.tsv:
  - real-chart morphology battery (tools/run_battery.py; verify_morph v1.2.1), verdict per chart/class;
  - truth recall on the training big scenes, on the closed fresh instances (heldout/fresh), on the
    closed bay_wall_channel instances, and on the channel reserve (new jittered/oblique instances plus
    no-channel negative controls) via tools/score_region_truth.py.
Before scoring it refuses a candidate that names paths outside its scratch (closed-zone reads).

Usage: python3 scripts/research/score_run.py --scratch DIR --run-id ID [--experiment DIR]
"""
import argparse
import fcntl
import os
import re
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FRESH_BIG = ','.join(f'{s}_f{k}' for s in ('compound_reach', 'forked_inlet', 'twin_estuary')
                     for k in (1, 2))
FRESH_BAY = 'bay_wall_channel_f1,bay_wall_channel_f2,bay_wall_channel_f3'
CHANNEL_RESERVE = ','.join(['bay_wall_channel_f4', 'bay_wall_channel_f5', 'bay_wall_channel_f6'] +
                           [f'bay_wall_oblique_r{k}' for k in (1, 2, 3)])
CHANNEL_NEGATIVE = ','.join(f'bay_wall_nochannel_r{k}' for k in (1, 2, 3))
SUSPECT = re.compile(r'/heldout|flash-prompt|landform-experiment/|data/enc|/S226')


def run(cmd):
    res = subprocess.run(cmd, capture_output=True, text=True, cwd=ROOT)
    if res.returncode != 0:
        raise RuntimeError(f"measurement command failed ({res.returncode}): {' '.join(cmd)}\n{res.stderr}")
    return res.stdout


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--scratch', required=True)
    ap.add_argument('--run-id', required=True)
    ap.add_argument('--experiment', default=os.path.join(ROOT, 'tmp', 'landform-experiment'))
    a = ap.parse_args()
    proto = os.path.join(os.path.abspath(a.scratch), 'prototype.py')
    src = open(proto).read()
    bad = sorted(set(m.group(0) for m in SUSPECT.finditer(src)))
    if bad:
        sys.exit(f'refused: candidate references closed locations {bad}')
    exp = a.experiment
    rows = []
    bat = run([sys.executable, 'tools/run_battery.py', '--classifier', proto])
    chart = None
    for line in bat.splitlines():
        if line.startswith('== '):
            chart = line[3:].strip()
        m = re.match(r'^\s+(channel|pit|bank):\s+(\S+)', line)
        if m and chart:
            v = m.group(2)
            v = 'INSUFFICIENT' if 'INSUFFICIENT' in line and not v.startswith(('PASS', 'FAIL')) else v
            v = v if v in ('PASS', 'PASS*', 'FAIL', 'EMPTY', 'INSUFFICIENT') else 'INSUFFICIENT'
            rows.append(('real', chart, m.group(1), 'verdict', v))
        if 'ERROR' in line and chart:
            rows.append(('real', chart, 'all', 'verdict', 'ERROR'))
    sets = [('train', os.path.join(exp, 'heldout'), os.path.join(os.path.abspath(a.scratch), 'tsv'),
             'compound_reach,forked_inlet,twin_estuary'),
            ('fresh', os.path.join(exp, 'heldout', 'fresh'), None, FRESH_BIG),
            ('fresh_bay', os.path.join(exp, 'heldout', 'fresh'), None, FRESH_BAY),
            ('channel_reserve', os.path.join(exp, 'heldout', 'fresh'), None, CHANNEL_RESERVE),
            ('channel_negative', os.path.join(exp, 'heldout', 'fresh'), None, CHANNEL_NEGATIVE),
            ('train_bay', os.path.join(ROOT, 'tests', 'fixtures', 'synthetic', 'regions'),
             os.path.join(os.path.abspath(a.scratch), 'tsv'), 'bay_wall_channel')]
    texts = [bat]
    for name, sd, td, scenes in sets:
        cmd = [sys.executable, 'tools/score_region_truth.py', '--classifier', proto, '--scene-dir', sd,
               '--scenes', scenes]
        if td:
            cmd += ['--tsv-dir', td]
        out = run(cmd)
        texts.append(out)
        for line in out.splitlines():
            m = re.match(r'(\S+): channel IoU=([\d.]+) rec=([\d.]+) prec=([\d.]+)', line)
            if m:
                rows += [(name, m.group(1), 'channel', 'iou', m.group(2)),
                         (name, m.group(1), 'channel', 'recall', m.group(3)),
                         (name, m.group(1), 'channel', 'precision', m.group(4))]
                continue
            m = re.match(r'(\S+): channel absent in truth, predicted cells=(\d+) fp_comps=(\d+)', line)
            if m:
                rows += [(name, m.group(1), 'channel', 'fp_cells', m.group(2)),
                         (name, m.group(1), 'channel', 'fp_comps', m.group(3))]
                continue
            m = re.match(r'TOTAL (pit|bank): det (\d+)/(\d+) \(closed (\d+)/(\d+), unclosed (\d+)/(\d+)\) '
                         r'fp_comps=(\d+)', line)
            if m:
                cls = m.group(1)
                rows += [(name, 'total', cls, 'closed_det', f'{m.group(4)}/{m.group(5)}'),
                         (name, 'total', cls, 'unclosed_det', f'{m.group(6)}/{m.group(7)}'),
                         (name, 'total', cls, 'fp_comps', m.group(8))]
            m = re.match(r'TOTAL channel fp: cells=(\d+) comps=(\d+) positive_scenes=(\d+) negative_scenes=(\d+)', line)
            if m:
                rows += [(name, 'total', 'channel', 'fp_cells', m.group(1)),
                         (name, 'total', 'channel', 'fp_comps', m.group(2)),
                         (name, 'total', 'channel', 'positive_scenes', m.group(3)),
                         (name, 'total', 'channel', 'negative_scenes', m.group(4))]
            m = re.match(r'TOTAL channel: median IoU ([\d.]+) min ([\d.]+)', line)
            if m:
                rows += [(name, 'total', 'channel', 'median_iou', m.group(1)),
                         (name, 'total', 'channel', 'min_iou', m.group(2))]
    tsv = os.path.join(exp, 'battery.tsv')
    new = not os.path.exists(tsv)
    stamp = time.strftime('%Y-%m-%dT%H:%M:%S')
    with open(tsv, 'a') as f:
        fcntl.flock(f, fcntl.LOCK_EX)
        if new:
            f.write('when\trun_id\tbattery\tset\tscene\tclass\tmetric\tvalue\n')
        for s, sc, cls, met, val in rows:
            f.write(f'{stamp}\t{a.run_id}\tverify_morph-1.2.1+truth-1.2\t{s}\t{sc}\t{cls}\t{met}\t{val}\n')
        fcntl.flock(f, fcntl.LOCK_UN)
    with open(os.path.join(exp, 'S226', f'score_{a.run_id}.txt'), 'w') as f:
        f.write('\n\n'.join(texts))
    for s, sc, cls, met, val in rows:
        print(f'{s:9s} {sc:10s} {cls:8s} {met:12s} {val}')


if __name__ == '__main__':
    main()
