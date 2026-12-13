#!/usr/bin/env python3
"""Q3 corpus summary. Usage: corpsumm.py REF_TAG TAG [TAG ...]
Per pair: every direction-1 row of the hidden rung (positions are config-independent), deviation capped at
2 km; direction 0 the same way; reconstructed component count. Ratios are taken per pair, then per unique
coarse chart (pairs sharing a coarse chart are not independent shape cells, DECISIONS 2026-12-08 #167), and
the geometric mean is reported per frozen split (corpus/tune.txt, corpus/holdout.txt).
Files: records diag/q3/<TAG>__<pair>.rec.tsv, logs backlog/glm/hinge_study/runs/q3/<TAG>__<pair>.log."""
import csv, math, os, re, sys

CAP = 2000.0
RUNS = 'backlog/glm/hinge_study/runs/q3'


def pairs(path):
    return [l.strip() for l in open(path) if l.strip() and not l.startswith('#')]


def load(tag, pair):
    rec, log = f'diag/q3/{tag}__{pair}.rec.tsv', f'{RUNS}/{tag}__{pair}.log'
    if not (os.path.exists(rec) and os.path.exists(log)):
        return None
    rows = list(csv.DictReader(open(rec), delimiter='\t'))
    if not rows:
        return None
    m = lambda pat: (re.search(pat, open(log).read(), re.M) or [None, None])[1]
    d = lambda direction: [min(CAP, abs(float(r['dev']))) for r in rows if r['dir'] == direction]
    d1, d0 = d('1'), d('0')
    pcg = re.findall(r'DIAG pcg iters=(\d+) free=(\d+) rN=([0-9.e+-]+) rN/b=([0-9.e+-]+)', open(log).read())
    return {'d1': sum(d1) / len(d1), 'n1': len(d1), 'd0': sum(d0) / len(d0), 'n0': len(d0),
            'comps': int(m(r'holdout_iso comps=(\d+)') or 0), 'recon': float(m(r'recon_br_mean=([0-9.]+)') or 0),
            'ref': float(m(r'ref_br_mean=([0-9.]+)') or 0), 'ins': int(m(r'inserted (\d+)') or 0),
            'wall': float(m(r'TIME wall=([0-9.]+)') or 0), 'rss': int(m(r'rss=(\d+)') or 0),
            'pcg': ' / '.join(f'{float(p[3]):.3g}' for p in pcg)}


def geomean(v):
    return math.exp(sum(map(math.log, v)) / len(v))


def main():
    ref, tags = sys.argv[1], sys.argv[2:]
    tune, hold = pairs('corpus/tune.txt'), pairs('corpus/holdout.txt')
    data = {t: {p: load(t, p) for p in tune + hold} for t in tags}
    print('pair                       ' + ' '.join(f'{t:>26}' for t in tags))
    print('                           ' + ' '.join(f'{"d1(n)  d0  comps wall":>26}' for t in tags))
    for p in tune + hold:
        cells = []
        for t in tags:
            v = data[t][p]
            cells.append(f'{v["d1"]:7.1f}({v["n1"]}) {v["d0"]:5.1f} {v["comps"]:3d} {v["wall"]:5.0f}' if v else 'missing'.rjust(26))
        print(f'{p:<27}' + ' '.join(f'{c:>26}' for c in cells))
    print('\nbracketed means of the log (recon_br_mean / ref_br_mean), the form the earlier #195 tables used')
    for p in tune + hold:
        cells = [f'{data[t][p]["recon"]:7.1f} / {data[t][p]["ref"]:6.1f}' if data[t][p] else 'missing'.rjust(17) for t in tags]
        print(f'{p:<27}' + ' '.join(f'{c:>17}' for c in cells))
    print(f'\nratio to {ref} of the direction-1 mean, geometric mean over pairs of each unique coarse chart, then over charts')
    for name, split in (('tune', tune), ('holdout', hold)):
        charts = sorted({p.split('__')[0] for p in split})
        for t in tags:
            per, signs, missing = [], [], 0
            for c in charts:
                rs = []
                for p in split:
                    a, b = data[t][p], data[ref][p]
                    if a is None or b is None:
                        missing += 1
                        continue
                    rs.append(a['d1'] / b['d1'])
                if rs:
                    per.append(geomean(rs))
            if not per:
                continue
            g = geomean(per)
            better = sum(1 for r in per if r < 1.0 / 1.01)
            worse = sum(1 for r in per if r > 1.01)
            worst = max(per)
            print(f'  {name:<8} {t:<8} geomean {g:.4f}  charts {len(per)}  better {better} / worse {worse}  worst {worst:.3f}  missing {missing}')


main()
