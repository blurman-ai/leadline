#!/usr/bin/env python3
"""#237 session 2: open executor scratch F21 (orchestrator-owned preparation).

Copies only open material: sanitized tune charts/TSVs/control masks (from F20/F18/rA, already
META/CONTOUR/SOUNDING only), open synthetic controls (F20/axis_controls_open) and the open limit
controls (S237/limit_controls), the scorer as open training signal, prior candidates (#236 final,
#236 deep0 diagnostic, #237 R2 self-review) and the named-case reference axes. Closed controls
(S236/closed_controls, S237/closed2), heldout/ and the spent reserve are not copied.
"""
import json, shutil, sys
from pathlib import Path
R = Path('/home/localadm/projects/leadline/tmp/landform-experiment')
DST = R / 'F21'


def main():
    if DST.exists():
        shutil.rmtree(DST)
    DST.mkdir()
    shutil.copytree(R / 'F20/F18', DST / 'F18', ignore=shutil.ignore_patterns('__pycache__', 'runs'))
    shutil.copytree(R / 'F20/axis_controls_open', DST / 'axis_controls_open')
    shutil.copytree(R / 'S237/limit_controls', DST / 'limit_controls')
    shutil.copy2(R / 'S236/axis_score.py', DST / 'axis_eval.py')
    p = DST / 'prior'; p.mkdir()
    shutil.copy2(R / 'S236/candidate_rA/axis_prototype_final.py', p / 'axis_prototype_236_final.py')
    shutil.copy2(R / 'S236/candidate_rA/axis_prototype_deep0.py', p / 'axis_prototype_236_deep0.py')
    shutil.copy2(R / 'S237/axis_prototype_237.py', p / 'axis_prototype_237_R2.py')
    shutil.copy2(R / 'F20/RESULTS.md', p / 'RESULTS_236.md')
    for f in ('case_eval.py', 'cases.json', 'AXIS_RULE_237.md', 'PRIOR_R2.md'):
        shutil.copy2(R / 'S237/f21_src' / f, DST / f)
    shutil.copy2(DST / 'prior/axis_prototype_237_R2.py', DST / 'axis_prototype.py')
    (DST / 'RESULTS.md').write_text('# RESULTS — #237 executor rB\n\n(executor fills this file)\n')
    print('ready', DST, round(sum(f.stat().st_size for f in DST.rglob('*') if f.is_file()) / 1e6, 1), 'MB')


if __name__ == '__main__':
    main()
