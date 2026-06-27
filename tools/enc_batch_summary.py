#!/usr/bin/env python3
"""Summary of ENC batch run: how many charts passed, where invariants break, distribution of land%/violations."""
import re
import sys


def num(line, key):
    m = re.search(rf"{key}=(-?[0-9.]+)", line)
    return float(m.group(1)) if m else None


def main():
    rows = [l for l in open(sys.argv[1]) if "INVAR" in l]
    fails = [l for l in open(sys.argv[1]) if "CONVERT_FAIL" in l]
    n = len(rows)
    print(f"=== BATCH ENC: charts OK={n}  convert_fail={len(fails)} ===")
    if not n:
        return
    deg = sum(1 for r in rows if (num(r, "degen") or 0) > 0)
    nan = sum(1 for r in rows if (num(r, "nan") or 0) > 0)
    orig = sum(1 for r in rows if (num(r, "origBad") or 0) > 0)
    print(f"INVARIANTS broken: degen>0 on {deg} charts, nan>0 on {nan}, origBad>0 on {orig} (should be 0/0/0)")
    bf = [num(r, "badFolds") for r in rows if num(r, "badFolds") is not None]
    if bf:
        print(f"badFolds: median={sorted(bf)[len(bf)//2]:.0f} max={max(bf):.0f}")
    land = [num(r, "land") for r in rows if num(r, "land") is not None]
    if land:
        print(f"land%: median={sorted(land)[len(land)//2]:.0f} (charts with land mask: {len(land)})")
    viol = [num(r, "VIOLATE") for r in rows if num(r, "VIOLATE") is not None]
    if viol:
        print(f"DEPARE violations per chart: median={sorted(viol)[len(viol)//2]:.0f} max={max(viol):.0f}")
    print("\ncharts with invariant violations (if any):")
    for r in rows:
        if (num(r, "degen") or 0) > 0 or (num(r, "nan") or 0) > 0 or (num(r, "origBad") or 0) > 0:
            print("  " + r.split("|")[0].strip())


if __name__ == "__main__":
    main()
