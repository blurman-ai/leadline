#!/usr/bin/env python3
"""Агрегат аудита: парсит audit_report.txt (строки 'OK ...'), считает распределения и аномалии по стадиям.
ТОЛЬКО чтение/суммирование. Печатает сводку для утреннего ревью."""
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
        print("нет OK-строк")
        return

    def col(key):
        return [num(r, key) for r in rows if num(r, key) is not None]

    def count(key, pred):
        return sum(1 for r in rows if num(r, key) is not None and pred(num(r, key)))

    print(f"=== АУДИТ: тайлов OK={n}  load_fail={load_fail}  flat={flat} ===")
    print(f"размеры faces: {min(col('faces')):.0f}..{max(col('faces')):.0f}")
    print()
    print("--- TIN / числовые (должны быть 0) ---")
    print(f"  degen>0:     {count('degen', lambda v: v>0)} тайлов")
    print(f"  nan>0:       {count('nan', lambda v: v>0)} тайлов")
    print(f"  origBad>0:   {count('origBad', lambda v: v>0)} тайлов  (consistency!)")
    print(f"  overshoot=1: {count('overshoot', lambda v: v>0)} тайлов")
    print()
    print("--- Поверхность ---")
    bf = count('badFolds', lambda v: v > 0)
    print(f"  badFolds>0:  {bf} тайлов  (worstFold max={max(col('worstFold')):.2f}м)")
    print(f"  slivers сред={sum(col('slivers'))/n:.0f}  max={max(col('slivers')):.0f}")
    print(f"  dihWorst max={max(col('dihWorst')):.1f}°  dihMean сред={sum(col('dihMean'))/n:.2f}°")
    print()
    print("--- Банки ---")
    print(f"  banks сред={sum(col('banks'))/n:.0f}  max={max(col('banks')):.0f}")
    print(f"  absurd>0:    {count('absurd', lambda v: v>0)} тайлов  (maxAmp max={max(col('maxAmp')):.1f}м)")
    print()
    print("--- Headline: geomorph vs naive (redPct>0 = geo лучше) ---")
    red = col('redPct')
    print(f"  redPct сред={sum(red)/n:+.1f}%  min={min(red):+.1f}  max={max(red):+.1f}")
    print(f"  geo ХУЖЕ наива (redPct<-2): {count('redPct', lambda v: v<-2)} тайлов")
    print(f"  geo ЛУЧШЕ наива (redPct>2): {count('redPct', lambda v: v>2)} тайлов")
    print()
    print("--- Худшие по складкам (badFolds) ---")
    worst = sorted([r for r in rows if (num(r, 'badFolds') or 0) > 0], key=lambda r: -num(r, 'badFolds'))[:5]
    for r in worst:
        name = r.split()[0].split('/')[-1]
        print(f"  {name}: badFolds={num(r,'badFolds'):.0f} worstFold={num(r,'worstFold'):.2f} dihWorst={num(r,'dihWorst'):.0f}°")


if __name__ == "__main__":
    main()
