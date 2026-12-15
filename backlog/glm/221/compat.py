#!/usr/bin/env python3
"""Load #220 shared testbed modules without shadowing #221's candidates package."""
from __future__ import annotations

import importlib.util
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
GLM220 = ROOT / "backlog/glm/220"


def _load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


common220 = _load("common220", GLM220 / "common.py")
sys.modules["common"] = common220  # #220 candidates/score import `common` by bare name
candidates220 = _load("candidates220", GLM220 / "candidates.py")
# score.py does `from candidates import ...`: temporarily bind #220 candidates, then restore;
# score.py also inserts its directory into sys.path, which must not shadow #221's candidates package.
saved = sys.modules.get("candidates")
saved_path = list(sys.path)
sys.modules["candidates"] = candidates220
try:
    score220 = _load("score220", GLM220 / "score.py")
finally:
    if saved is None:
        sys.modules.pop("candidates", None)
    else:
        sys.modules["candidates"] = saved
    sys.path[:] = saved_path

CLASSES = list(common220.CLASSES)
SCENES = list(common220.SCENES)
FIXTURES = common220.FIXTURES
NX, NY = common220.NX, common220.NY
DX = DY = common220.DX
X0 = Y0 = common220.X0, common220.Y0


def load_features_tsv(path: Path, nx: int, ny: int):
    with open(path) as f:
        cols = f.readline().strip().split("\t")
    arr = __import__("numpy").loadtxt(path, skiprows=1, delimiter="\t")
    out = {}
    for k, name in enumerate(cols):
        out[name] = arr[:, k].reshape(ny, nx)
    return out
