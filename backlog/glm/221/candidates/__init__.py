"""#221 plug-in candidate families A-E plus #218 baseline and negative controls."""
from __future__ import annotations

import sys
from pathlib import Path

_HERE = Path(__file__).resolve().parent
_ROOT221 = _HERE.parent
if str(_ROOT221) not in sys.path:
    sys.path.insert(0, str(_ROOT221))

import numpy as np  # noqa: E402

from compat import CLASSES  # noqa: E402

KINDS = ("sym", "dirA", "dirB")


def make_k(kind: str):
    K = np.ones((len(CLASSES), len(CLASSES)), dtype=np.float64)
    bi = CLASSES.index("bank")
    ci = CLASSES.index("channel")
    if kind == "dirA":
        K[bi, ci] = 1.0
        K[ci, bi] = 0.25
    elif kind == "dirB":
        K[bi, ci] = 0.25
        K[ci, bi] = 1.0
    elif kind != "sym":
        raise ValueError(f"unknown K kind: {kind}")
    return K


def zeros_like_feat(feat):
    return {c: np.zeros((feat["ny"], feat["nx"]), dtype=np.float64) for c in CLASSES}


def frame_conductance(feat):
    from gridops import barrier_conductance

    return barrier_conductance(feat["blocked_h"], feat["blocked_v"], feat["nx"], feat["ny"])
