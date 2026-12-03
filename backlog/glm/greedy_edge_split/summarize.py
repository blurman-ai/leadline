#!/usr/bin/env python3
"""Summarise matrix.sh logs into one markdown row per (patch, variant).

Reads only the text-eye cards the lab already prints (no geometry here).
Usage: python3 -I summarize.py logs/
"""
import glob
import os
import re
import sys


LEVELS = {"P1": "10", "P2": "2", "P3": "5", "P4": "5", "P5": "200"}


def grab(text, pattern, default=""):
    m = re.search(pattern, text, re.M)
    return m.group(1).strip() if m else default


def parse(path):
    t = open(path, encoding="utf-8").read()
    row = {}
    m = re.search(r"^GREEDY kept=(\d+) rejected=(\d+) invalid=(\d+) attempts=(\d+) z=(\d+) flips=(\d+) xy=(\d+) "
                  r"EU=([\d.eE+-]+) -> ([\d.eE+-]+).*t=([\d.]+)s", t, re.M)
    if m:
        (row["kept"], row["rej"], row["inv"], row["att"], row["z"], row["flips"], row["xy"],
         row["eu0"], row["eu1"], row["t"]) = m.groups()
    else:
        row.update({"kept": "0", "rej": "0", "inv": "0", "att": "0", "z": "0", "flips": "0",
                    "xy": "0", "eu0": "", "eu1": "", "t": ""})
    m = re.search(r"^ENERGY E=([\d.eE+-]+) EU=([\d.eE+-]+).*flat_faces=(\d+)/(\d+) slivers=(\d+)", t, re.M)
    if m:
        row["E"], row["EU"], row["flat"], row["faces"], row["sliv"] = m.groups()
    row["fid"] = (grab(t, r"^TRUTH grid n=\d+ rmse=([\d.]+)", "-") if "TRUTH grid" in t else
                  grab(t, r"^TRUTH soundg n=\d+ rmse=([\d.]+)", "-") if "TRUTH soundg" in t else "-")
    row["hold"] = grab(t, r"^HOLD L=5 .*?mean=([\d.]+)", "-")
    row["hold95"] = grab(t, r"^HOLD L=5 .*?p95=([\d.]+)", "-")
    row["holdref"] = grab(t, r"^HOLDREF L=5 n=\d+ mean=([\d.]+)", "-")
    return row


def main():
    root = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "logs")
    rows = []
    for path in sorted(glob.glob(os.path.join(root, "*.txt"))):
        base = os.path.basename(path)[:-4]
        if base.startswith("full_"):
            continue
        patch, variant = base.split("_", 1)
        r = parse(path)
        lv = LEVELS.get(patch, "5")
        t = open(path, encoding="utf-8").read()
        mi = re.search(rf"^ISO L={lv} .*?meanTurn=([\d.]+)deg maxTurn=([\d.]+)deg kink30=(\d+) kink45=(\d+) zig=(\d+)",
                       t, re.M)
        ki = re.search(rf"^KINK L={lv} crossed=(\d+) k30=(\d+) k45=(\d+) u30=(\d+) u45=(\d+) u45m=(\d+) "
                       r"max=([\d.]+)deg mean=([\d.]+)deg", t, re.M)
        r["iso_mean"], r["iso_max"], r["iso_k45"], r["iso_zig"] = mi.groups()[:4] if mi else ("-",) * 4
        r["k_crossed"], _, r["k_k45"], _, r["k_u45"], r["k_u45m"], r["k_max"], r["k_mean"] = (
            ki.groups() if ki else ("-",) * 8)
        r["patch"], r["variant"] = patch, variant
        rows.append(r)
    hdr = ("| patch | variant | kept | z | flips | EU0 | EU1 | E | slivers | flat | fid | holdref | "
           "ISO mean/max | ISO k45 | KINK u45/u45m | KINK max/mean | t |")
    print(hdr)
    print("|" + "---|" * (hdr.count("|") - 1))
    for r in rows:
        print(f"| {r['patch']} | {r['variant']} | {r['kept']}/{r['att']} | {r['z']} | {r['flips']} | "
              f"{r['eu0']} | {r['eu1']} | {r['E']} | {r['sliv']}/{r['faces']} | {r['flat']} | {r['fid']} | "
              f"{r['holdref']} | {r['iso_mean']}/{r['iso_max']} | {r['iso_k45']} | "
              f"{r['k_u45']}/{r['k_u45m']} | {r['k_max']}/{r['k_mean']} | {r['t']}s |")


if __name__ == "__main__":
    main()
