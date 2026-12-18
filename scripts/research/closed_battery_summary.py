#!/usr/bin/env python3
"""Closed-battery PASS/FAIL summary for the multi-role research loop.

Reads the full output of tools/run_battery.py (which carries chart names, counts,
flank/closure fractions and worst components) and emits ONLY aggregate PASS/FAIL/
INSUFFICIENT counts per class. This is the summary the orchestrator may put into an
executor prompt: no map names, no mechanisms, no fractions.

Usage:
  python3 scripts/research/closed_battery_summary.py <battery-output.txt>
  python3 tools/run_battery.py ... | python3 scripts/research/closed_battery_summary.py
"""
import re
import sys

CLASSES = ('channel', 'pit', 'bank')
LINE = re.compile(r'^\s+(channel|pit|bank):\s+(.*)$')


def verdict(rest):
    if 'INSUFFICIENT' in rest and not rest.startswith(('PASS', 'FAIL')):
        return 'INSUFFICIENT'
    tok = rest.split()[0] if rest.split() else ''
    if tok.startswith('PASS'):
        return 'PASS'
    if tok.startswith('FAIL'):
        return 'FAIL'
    if tok == 'EMPTY':
        return 'EMPTY'
    return 'INSUFFICIENT'


def main():
    text = open(sys.argv[1]).read() if len(sys.argv) > 1 else sys.stdin.read()
    counts = {c: {'PASS': 0, 'FAIL': 0, 'INSUFFICIENT': 0, 'EMPTY': 0} for c in CLASSES}
    for line in text.splitlines():
        m = LINE.match(line)
        if not m:
            continue
        counts[m.group(1)][verdict(m.group(2))] += 1
    for c in CLASSES:
        v = counts[c]
        print(f'{c}: PASS {v["PASS"]} | FAIL {v["FAIL"]} | '
              f'INSUFFICIENT {v["INSUFFICIENT"]} | EMPTY {v["EMPTY"]}')


if __name__ == '__main__':
    main()
