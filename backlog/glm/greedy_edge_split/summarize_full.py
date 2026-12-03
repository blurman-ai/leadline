#!/usr/bin/env python3
"""Summarise full_charts.sh logs (base vs sel) into markdown rows.

Text-eye cards only; no geometry is computed here.
Usage: python3 -I summarize_full.py logs/
"""
import glob
import os
import re
import sys


def grab(t, pat, default="-"):
    m = re.search(pat, t, re.M)
    return m.group(1).strip() if m else default


def row(path):
    t = open(path, encoding="utf-8").read()
    name = os.path.basename(path)[len("full_"):-4]
    chart, variant = name.rsplit("_", 1)
    out = {"chart": chart, "variant": variant}
    out["verts"] = grab(t, r"^PATCH verts=(\d+)")
    out["tris"] = grab(t, r"^PATCH tris=(\d+)")
    out["EU0"] = grab(t, r"^GREEDY .*?EU=([\d.eE+-]+) ->")
    out["EU1"] = grab(t, r"^GREEDY .*?EU=[\d.eE+-]+ -> ([\d.eE+-]+)")
    out["kept"] = grab(t, r"^GREEDY kept=(\d+)")
    out["sliv"] = grab(t, r"^ENERGY .*?slivers=(\d+)")
    out["micro"] = grab(t, r"^ENERGY .*?micro=(\d+)")
    out["faces"] = grab(t, r"flat_faces=\d+/(\d+)")
    out["fid"] = (grab(t, r"^TRUTH grid n=\d+ rmse=([\d.]+)") if "TRUTH grid" in t else
                  grab(t, r"^TRUTH soundg n=\d+ rmse=([\d.]+)") if "TRUTH soundg" in t else "-")
    out["holdref"] = grab(t, r"^HOLDREF L=\d+ n=\d+ mean=([\d.]+)")
    # biggest-level ISO cards available in the log
    isos = re.findall(r"^ISO L=([\d.]+) .*?meanTurn=([\d.]+)deg maxTurn=([\d.]+)deg kink30=(\d+) kink45=(\d+)",
                      t, re.M)
    out["iso"] = "; ".join(f"{lv}:{mean}/{mx} k45={k45}" for lv, mean, mx, _, k45 in isos[:3])
    ks = re.findall(r"^KINK L=([\d.]+) crossed=\d+ k30=\d+ k45=(\d+) u30=\d+ u45=(\d+) u45m=(\d+) "
                    r"max=([\d.]+)deg mean=([\d.]+)deg", t, re.M)
    out["kink"] = "; ".join(f"{lv}:u45={u45}/{u45m} k45={k45} max={mx}" for lv, k45, u45, u45m, mx, _ in ks[:3])
    inv = re.search(r"^INVARIANT dangling_interior_ends=(\d+) isobath_on_land=(\d+)", t, re.M)
    out["inv"] = f"{inv.group(1)}/{inv.group(2)}" if inv else "-"
    out["wall"] = grab(t, r"^WALL ([\d.]+) s")
    return out


def main():
    root = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "logs")
    rows = [row(p) for p in sorted(glob.glob(os.path.join(root, "full_*_*.txt"))) if os.path.getsize(p) > 0]
    print("| chart | variant | verts | EU0 | EU1 | kept | slivers | micro | fidelity | HOLDREF | "
          "ISO (level:mean/max) | KINK (level:u45/u45m) | #151 | wall |")
    print("|" + "---|" * 14)
    for r in rows:
        print(f"| {r['chart']} | {r['variant']} | {r['verts']} | {r['EU0']} | {r['EU1']} | {r['kept']} | "
              f"{r['sliv']}/{r['faces']} | {r['micro']} | {r['fid']} | {r['holdref']} | {r['iso']} | "
              f"{r['kink']} | {r['inv']} | {r['wall']}s |")


if __name__ == "__main__":
    main()
