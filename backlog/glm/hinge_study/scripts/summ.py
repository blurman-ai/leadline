"""Summarise recorded holdout runs: usage summ.py NAME[:LABEL] ... (records diag/q1/NAME.tsv, log runs/probe/NAME.log)."""
import csv, os, re, sys
cap = lambda r: min(abs(float(r['dev'])), 2000.0)
inB = lambda r: r['dir'] == '1' and 35000 <= float(r['x']) < 36000 and 41000 <= float(r['y']) < 42000
print('%-22s %6s %8s %8s %5s %7s %8s %8s' % ('run', 'rel', 'dir0', 'dir1', 'comp', 'zoneB', 'all_d0', 'all_d1'))
for arg in sys.argv[1:]:
    # NAME | NAME:LABEL | REC:LABEL:LOG (records diag/q1/REC.tsv, log runs/probe/LOG.log)
    parts = arg.split(':')
    name, label = parts[0], (parts[1] if len(parts) > 1 and parts[1] else parts[0])
    log = parts[2] if len(parts) > 2 else name
    rp, lp = os.path.join('diag/q1', name + '.tsv'), os.path.join('backlog/glm/hinge_study/runs/probe', log + '.log')
    if not (os.path.exists(rp) and os.path.exists(lp)):
        print('%-22s missing' % label); continue
    rows = list(csv.DictReader(open(rp), delimiter='\t'))
    txt = open(lp).read()
    g = lambda pat: (re.search(pat, txt, re.M) or [None, '-'])[1]
    zb = [cap(r) for r in rows if inB(r)]
    a0 = [cap(r) for r in rows if r['dir'] == '0']; a1 = [cap(r) for r in rows if r['dir'] == '1']
    print('%-22s %6s %8s %8s %5s %7.1f %8.1f %8.1f' % (label, g(r'hinge-rel (\d+)'), g(r'recon_br_mean=([0-9.]+)'),
          g(r'ref_br_mean=([0-9.]+)'), g(r'holdout_iso comps=(\d+)'), sum(zb) / len(zb), sum(a0) / len(a0), sum(a1) / len(a1)))
