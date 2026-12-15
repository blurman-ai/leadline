#!/usr/bin/env python3
"""#220 cross-sections through the bank-inside-channel scene: TSV + PNG per candidate, showing
channel and bank memberships coexisting along transverse and longitudinal cuts (not a partition)."""
from __future__ import annotations

import argparse
import sys
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
import numpy as np  # noqa: E402

sys.path.insert(0, str(Path(__file__).resolve().parent))
from candidates import build_candidates  # noqa: E402
from common import CLASSES, DX, DY, FIXTURES, NX, NY, ROOT, X0, Y0, gaussian_blur, load_features, load_truth  # noqa: E402


def sample_bilinear(arr, x, y):
    fi = (x - X0) / DX
    fj = (y - Y0) / DY
    i0 = np.clip(np.floor(fi).astype(int), 0, NX - 2)
    j0 = np.clip(np.floor(fj).astype(int), 0, NY - 2)
    ti = np.clip(fi - i0, 0.0, 1.0)
    tj = np.clip(fj - j0, 0.0, 1.0)
    v00 = arr[j0, i0]
    v10 = arr[j0, i0 + 1]
    v01 = arr[j0 + 1, i0]
    v11 = arr[j0 + 1, i0 + 1]
    return (1 - tj) * ((1 - ti) * v00 + ti * v10) + tj * ((1 - ti) * v01 + ti * v11)


def sections():
    # bank centre (600,500): channel runs along x (y=500); transverse cut x=600 across y.
    trans_x = np.full(201, 600.0)
    trans_y = np.linspace(300.0, 700.0, 201)
    trans_s = trans_y - 500.0
    long_x = np.linspace(100.0, 1100.0, 201)
    long_y = np.full(201, 500.0)
    long_s = long_x - 600.0
    return [
        ("transverse_x600", trans_x, trans_y, trans_s),
        ("longitudinal_y500", long_x, long_y, long_s),
    ]


def write_candidate(scene, name, fields, truth, out_dir: Path):
    lines = [
        "candidate\tsection\ts_m\tx\ty\ttruth_channel\ttruth_bank\ttruth_shelf\tcand_channel\tcand_bank\tcand_shelf"
    ]
    arrays = {}
    for section, xs, ys, ss in sections():
        arr = {
            "s_m": ss,
            "x": xs,
            "y": ys,
            "truth_channel": sample_bilinear(truth["channel"], xs, ys),
            "truth_bank": sample_bilinear(truth["bank"], xs, ys),
            "truth_shelf": sample_bilinear(truth["shelf"], xs, ys),
            "cand_channel": sample_bilinear(fields["channel"], xs, ys),
            "cand_bank": sample_bilinear(fields["bank"], xs, ys),
            "cand_shelf": sample_bilinear(fields["shelf"], xs, ys),
        }
        arrays[section] = arr
        for k in range(len(ss)):
            lines.append(
                "\t".join(
                    [
                        name,
                        section,
                        f"{ss[k]:.3f}",
                        f"{xs[k]:.3f}",
                        f"{ys[k]:.3f}",
                        f"{arr['truth_channel'][k]:.5f}",
                        f"{arr['truth_bank'][k]:.5f}",
                        f"{arr['truth_shelf'][k]:.5f}",
                        f"{arr['cand_channel'][k]:.5f}",
                        f"{arr['cand_bank'][k]:.5f}",
                        f"{arr['cand_shelf'][k]:.5f}",
                    ]
                )
            )
    tsv_path = out_dir / f"{name}.tsv"
    tsv_path.write_text("\n".join(lines) + "\n")
    fig, axes = plt.subplots(1, 2, figsize=(9.0, 3.2))
    for ax, (section, arr) in zip(axes, arrays.items()):
        ax.plot(arr["s_m"], arr["truth_channel"], "C0--", lw=1.2, label="truth channel")
        ax.plot(arr["s_m"], arr["truth_bank"], "C1--", lw=1.2, label="truth bank")
        ax.plot(arr["s_m"], arr["cand_channel"], "C0-", lw=1.8, label="cand channel")
        ax.plot(arr["s_m"], arr["cand_bank"], "C1-", lw=1.8, label="cand bank")
        ax.set_ylim(-0.05, 1.05)
        ax.set_xlabel("distance along section (m)")
        ax.set_ylabel("membership")
        ax.set_title(section, fontsize=9)
        ax.grid(alpha=0.25)
    axes[0].legend(fontsize=7, loc="best")
    fig.suptitle(f"bank_in_channel — {name}", fontsize=10)
    fig.tight_layout(rect=[0, 0, 1, 0.94])
    fig.savefig(out_dir / f"{name}.png", dpi=90, metadata={"Software": "leadline-220"})
    plt.close(fig)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--scene", default="bank_in_channel")
    ap.add_argument("--features-dir", default="data-local/regions220")
    ap.add_argument("--out-dir", default="gates/regions220/bank_in_channel/profiles")
    ap.add_argument("--fixtures", default=str(FIXTURES))
    args = ap.parse_args()
    scene = args.scene
    feat = load_features(Path(args.features_dir) / f"{scene}.tsv")
    truth = load_truth(scene, Path(args.fixtures))
    out_dir = Path(args.out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    cands = build_candidates(feat)
    cands["calib_truth_blur"] = {c: np.clip(gaussian_blur(truth[c], 1.2), 0.0, 1.0) for c in CLASSES}
    for name, fields in cands.items():
        write_candidate(scene, name, fields, truth, out_dir)
    print(f"wrote {len(cands)} profile TSV+PNG pairs under {out_dir}")


if __name__ == "__main__":
    main()
