"""Render the clean port plan and calculated states for the moving scenes."""
import argparse
import json
import os
import subprocess
import sys
from pathlib import Path

from motion_navigation import SCENE_STEPS, ease


def run(command, work, log):
    with log.open("ab") as output:
        subprocess.run(command, cwd=work, stdout=output, stderr=subprocess.STDOUT, check=True)


def manifest(path, states):
    path.write_text(json.dumps(states))
    return path


def inputs(output, source):
    output.mkdir(parents=True, exist_ok=True)
    local = {
        "lituya.npz": source / "v317/lituya.npz",
        "cooperport.npz": source / "v317/cooperport.npz",
        "cooperport.go.npz": source / "v317/cooperport.go.npz",
        "cooperport.chart": source / "cooper.chart",
        "cooperport.surface.glb": source / "v317/cooper.surface.glb",
        "cooperport.go.json": source / "new/port/cooperport.go.json",
        "ais": source / "v317/ais",
    }
    for name, path in local.items():
        link = output / name
        if not link.is_symlink():
            link.symlink_to(path)
    return json.loads(local["cooperport.go.json"].read_text())


def solve_sheet(script, engine_source, engine_build, work, frames, states, chart):
    program = work / "elastic_export"
    if not program.exists():
        run(["nice", "-n", "12", "g++", "-std=c++20", "-O2", f"-I{engine_source/'src'}",
             str(script/"elastic_export.cpp"), str(engine_build/"libleadline_product.a"),
             "-lpthread", "-o", str(program)], work, work/"build.log")
    result = []
    for index, image in frames:
        sample = states/f"{index:03}"
        mesh = sample.with_suffix(".npz")
        if not mesh.exists() and not Path(image).exists():
            scale = 0.005 * (2.0 / 0.005) ** ease(index / (SCENE_STEPS["el"]-1))
            run([str(program), str(chart), "24", str(sample), str(scale)], work, work/"sheet.log")
            run([sys.executable, str(script/"elastic_mesh.py"), str(chart),
                 str(sample), str(mesh)], work, work/"sheet.log")
        result.append((str(mesh), image))
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("phase", choices=("draft", "final"))
    parser.add_argument("scene", choices=("push", "el", "wat", "f5"))
    parser.add_argument("--engine-source", type=Path, help="Source tree of the engine used for v317")
    parser.add_argument("--engine-build", type=Path, help="Build of the same engine, for the elastic fixture")
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[2]
    if (args.engine_source is None) != (args.engine_build is None):
        parser.error("--engine-source and --engine-build must be used together")
    engine_source = args.engine_source.resolve() if args.engine_source else root
    engine_build = args.engine_build.resolve() if args.engine_build else root/"build/film259"
    source = root/"data/film259_style"
    work = args.output.resolve()
    port = inputs(work, source)
    if args.scene == "wat":
        from PIL import Image
        from notes import draw_notes

        data = json.loads((source/"animatic/titled/sb/wat.json").read_text())
        # The datum/120 ft ruler introduces the endpoint only on the rest frame.
        draw_notes(Image.new("RGBA", (1920, 1080)), data, ruler=False).save(work/"water-labels.png")
    directory = work/args.phase/args.scene
    directory.mkdir(parents=True, exist_ok=True)
    step = 6 if args.phase == "draft" else 1
    samples = 6 if args.phase == "draft" else 24
    size = 50 if args.phase == "draft" else 100
    film = root/"tools/film"
    blender = source/"v317/dl/blender-5.0.1-linux-x64/blender"
    gpu = ["flock", str(source/"v317/gpu.lock"), "nice", "-n", "12",
           str(blender), "-b", "-t", "4", "--python-exit-code", "1"]
    log = directory/"render.log"
    if args.scene == "push":
        target = directory/"plate.png"
        if not target.exists():
            temp = target.with_suffix(".part.png")
            run([*gpu, "-P", str(film/"shot.py"), "--", "cooperport", "gochart", "PLAN",
                 str(temp), str(size), str(samples), "track"], work, log)
            temp.with_suffix(".json").replace(target.with_suffix(".json"))
            temp.replace(target)
        return
    count = SCENE_STEPS[args.scene]
    indexes = sorted(set(range(0, count, step)) | {count-1})
    frames = [(index, str(directory/f"{index:03}.png")) for index in indexes]
    if all(Path(image).exists() for _, image in frames) and (
        args.scene != "el" or (directory/"folded.png").exists()
    ):
        return
    list_file = directory/"manifest.json"
    probe = directory/"probe.png"
    if args.scene == "el":
        chart = root/"data/film259_elastic/four_points/saddle_inverse.chart"
        poses = solve_sheet(film, engine_source, engine_build, work, frames, directory, chart)
        rest = source/"animatic/bench/new-sheet.npz"
        folded = directory/"folded.png"
        if not folded.exists():
            run([*gpu, "-P", str(film/"elastic.py"), "--", str(rest), str(folded),
                 str(size), str(samples), "move=0.0"], work, log)
        run([*gpu, "-P", str(film/"elastic.py"), "--", str(rest), str(probe),
             str(size), str(samples), f"sequence={manifest(list_file, poses)}"], work, log)
    elif args.scene == "wat":
        levels = [(120 * ease(index / (count-1)), image) for index, image in frames]
        run([*gpu, "-P", str(film/"shot.py"), "--", "lituya", "bed", "DROP",
             str(probe), str(size), str(samples), "drop=120",
             f"water-sequence={manifest(list_file, levels)}"], work, log)
    else:
        levels = [(port["level_m"] * ease(index / (count-1)), image, size) for index, image in frames]
        run(["nice", "-n", "12", sys.executable, str(film/"port.py"), "f5-sequence",
             str(manifest(list_file, levels))], work, log)
    print(f"{args.phase} {args.scene}: {len(frames)} frames at {size}%")


if __name__ == "__main__":
    os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")
    main()
