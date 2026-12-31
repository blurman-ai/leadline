"""Render the v317 layer plates for the navigation edit."""
import argparse
import json
from pathlib import Path

from motion_assets import inputs, run
from motion_navigation import ROOT, ease

PLATES = {
    "port-before": ("cooperport", "gochart", "PLAN", "before-breaks"),
    "port-breaks": ("cooperport", "gochart", "PLAN"),
    "pair-before": ("cooperport", "gochart", "PAIR", "before-breaks"),
    "pair-breaks": ("cooperport", "gochart", "PAIR"),
    "pair-open": ("cooperport", "go", "PAIR", "lines"),
    "hand-chart": ("cooperport", "chart", "BEND", "thin=.55"),
    "bend-plain": ("cooper", "chart", "PLAN", "no-chart-lines", "layers"),
    "bend-chart": ("cooper", "chart", "OBLIQUE"),
    "product-no-lines": ("cooper", "plan-bed", "PLAN"),
    "strait-chart": ("favorite", "chart", "OBLIQUE"),
    "strait-band": ("favorite", "band", "OBLIQUE"),
    "strait-open": ("favorite", "bed", "OBLIQUE", "lines"),
    "bay-plain": ("lituya", "bed", "BAY", "lines", "axis=lituya", "no-axis", "layers"),
    "bay-relief": ("lituya", "bed", "BAY"),
    "head-plain": ("lituya", "bed", "SHORE", "lines"),
    "delta-flat": ("lmoeenaive", "bed", "OBLIQUE"),
    "bend-closed": ("cooper", "band", "OBLIQUE", "layers"),
    "bend-open": ("cooper", "nogo", "OBLIQUE", "need=7.4824"),
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("work", type=Path)
    parser.add_argument("phase", choices=("draft", "final"))
    parser.add_argument("only", nargs="*", metavar="plate")
    args = parser.parse_args()
    unknown = set(args.only)-{*PLATES, "el"}
    if unknown:
        parser.error(f"unknown plate: {', '.join(sorted(unknown))}")
    source = ROOT/"data/film259_style"
    original = source/"v317"
    work = args.work.resolve()
    inputs(work, source)
    for name in ("cooper.npz", "favorite.npz", "lmoeenaive.npz", "lituya.axis.json"):
        if not (work/name).is_symlink():
            (work/name).symlink_to(original/name)
    directory = work/args.phase/"layers"
    directory.mkdir(parents=True, exist_ok=True)
    script = ROOT/"tools/film"
    gpu = ["flock", str(original/"gpu.lock"), "nice", "-n", "12",
           str(original/"dl/blender-5.0.1-linux-x64/blender"), "-b", "-t", "4",
           "--python-exit-code", "1"]
    pct, samples = ("50", "8") if args.phase == "draft" else ("100", "24")
    selected = args.only or ["el", *PLATES]
    for name in selected:
        if name == "el":
            shelf = directory/"el"
            shelf.mkdir(exist_ok=True)
            steps = 64
            indices = sorted(set(range(0, steps, 5 if args.phase == "draft" else 1)) | {steps-1})
            paths = [(ease(i/(steps-1)), str(shelf/f"{i:03}.png")) for i in indices]
            manifest = shelf/"movement.json"
            manifest.write_text(json.dumps(paths))
            if not all(Path(path).exists() for _, path in paths):
                run([*gpu, "-P", str(script/"elastic.py"), "--",
                     str(source/"animatic/bench/new-sheet.npz"), str(shelf/"probe.png"),
                     pct, samples, f"movement={manifest}"], work, shelf/"render.log")
            continue
        target = directory/f"{name}.png"
        if target.is_file():
            continue
        place, layer, camera, *options = PLATES[name]
        pending = target.with_suffix(".part.png")
        run([*gpu, "-P", str(script/"shot.py"), "--", place, layer, camera,
             str(pending), pct, samples, *options], work, directory/f"{name}.log")
        pending.with_suffix(".json").replace(target.with_suffix(".json"))
        pending.replace(target)
        print(name, flush=True)


if __name__ == "__main__":
    main()
