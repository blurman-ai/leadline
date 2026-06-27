#!/usr/bin/env python3
"""Audit aggregator: parse audit_report.txt ('OK ...' lines), compute distributions and anomalies per stage.
READ/summarize only. Print summary for morning review."""
import re
import sys


def num(line, key):
    m = re.search(rf"{key}=(-?[0-9.]+)", line)
    return float(m.group(1)) if m else None


def main():
    rows = []
    load_fail = flat = 0
    for ln in open(sys.argv[1]):
        if " OK " not in ln:
            if "LOAD_FAIL" in ln:
                load_fail += 1
            if "FLAT_RANGE" in ln:
                flat += 1
            continue
        rows.append(ln)
    n = len(rows)
    if not n:
        print("no OK rows")
        return

    def col(key):
        return [num(r, key) for r in rows if num(r, key) is not None]

    def count(key, pred):
        return sum(1 for r in rows if num(r, key) is not None and pred(num(r, key)))

    print(f"=== AUDIT: tiles OK={n}  load_fail={load_fail}  flat={flat} ===")
    print(f"face counts: {min(col('faces')):.0f}..{max(col('faces')):.0f}")
    print()
    print("--- TIN / numeric (should be 0) ---")
    print(f"  degen>0:     {count('degen', lambda v: v>0)} tiles")
    print(f"  nan>0:       {count('nan', lambda v: v>0)} tiles")
    print(f"  origBad>0:   {count('origBad', lambda v: v>0)} tiles  (consistency!)")
    print(f"  overshoot=1: {count('overshoot', lambda v: v>0)} tiles")
    print()
    print("--- Surface ---")
    bf = count('badFolds', lambda v: v > 0)
    print(f"  badFolds>0:  {bf} tiles  (worstFold max={max(col('worstFold')):.2f}m)")
    print(f"  slivers avg={sum(col('slivers'))/n:.0f}  max={max(col('slivers')):.0f}")
    print(f"  dihWorst max={max(col('dihWorst')):.1f}°  dihMean avg={sum(col('dihMean'))/n:.2f}°")
    print()
    print("--- Banks ---")
    print(f"  banks avg={sum(col('banks'))/n:.0f}  max={max(col('banks')):.0f}")
    print(f"  absurd>0:    {count('absurd', lambda v: v>0)} tiles  (maxAmp max={max(col('maxAmp')):.1f}m)")
    print()
    print("--- Headline: geomorph vs naive (redPct>0 = geo better) ---")
    red = col('redPct')
    print(f"  redPct avg={sum(red)/n:+.1f}%  min={min(red):+.1f}  max={max(red):+.1f}")
    print(f"  geo WORSE than naive (redPct<-2): {count('redPct', lambda v: v<-2)} tiles")
    print(f"  geo BETTER than naive (redPct>2): {count('redPct', lambda v: v>2)} tiles")
    print()
    print("--- Worst by folds (badFolds) ---")
    worst = sorted([r for r in rows if (num(r, 'badFolds') or 0) > 0], key=lambda r: -num(r, 'badFolds'))[:5]
    for r in worst:
        name = r.split()[0].split('/')[-1]
        print(f"  {name}: badFolds={num(r,'badFolds'):.0f} worstFold={num(r,'worstFold'):.2f} dihWorst={num(r,'dihWorst'):.0f}°")


if __name__ == "__main__":
    main()
