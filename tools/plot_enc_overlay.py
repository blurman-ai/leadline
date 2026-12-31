#!/usr/bin/env python3
"""Plot the NOAA S-57 source and the independently decoded S-101 contours.

The computed cell is translated only for the plot by EncDotNet.S100:
s100 s101 convert --to s57 --inform-length truncate -o XX5COOPR.000 1010TSTUS5SC1LO.000
"""

import argparse
import json

import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection
from matplotlib.lines import Line2D
from matplotlib.ticker import MaxNLocator
import numpy as np
import pyogrio
import shapely


def edge_key(level, a, b):
    points = np.rint(np.array((a, b)) * 1e7).astype("int64")
    return (level, *sorted(map(tuple, points)))


def read_confidence(path):
    with open(path, encoding="utf-8") as source:
        features = json.load(source)["features"]
    return {
        edge_key(f["properties"]["level"], *f["geometry"]["coordinates"]): f["properties"]["min_confidence"]
        for f in features
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("noaa")
    parser.add_argument("decoded")
    parser.add_argument("confidence", help="GeoJSON from the same build, used for the colour opacity")
    parser.add_argument("output")
    args = parser.parse_args()
    base = pyogrio.read_dataframe(args.noaa, layer="DEPCNT")
    coast = pyogrio.read_dataframe(args.noaa, layer="LNDARE")
    overlay = pyogrio.read_dataframe(args.decoded, layer="DEPCNT")
    confidence = read_confidence(args.confidence)

    segments, colors = [], []
    for z, geometry in zip(overlay.VALDCO, overlay.geometry):
        for line in shapely.get_parts(geometry):
            points = shapely.get_coordinates(line)[1:-1]  # Remove the two S-57 conversion duplicates.
            for a, b in zip(points[:-1], points[1:]):
                segments.append((a, b))
                colors.append((0.01, 0.31, 0.75, 0.12 + 0.78 * confidence[edge_key(z, a, b)]))

    fig, axes = plt.subplots(1, 2, figsize=(12, 6), gridspec_kw={"width_ratios": [1, 1.18]})
    for ax, bounds, title in zip(
        axes,
        [overlay.total_bounds, (-79.935, 32.944, -79.897, 32.978)],
        ["Cell extent", "Cooper River detail"],
    ):
        ax.set_facecolor("#f1f8fb")
        coast.plot(ax=ax, color="#eee4ce", edgecolor="#d1c6ad", linewidth=0.4)
        ax.add_collection(LineCollection(segments, colors=colors, linewidths=0.8))
        base.plot(ax=ax, color="#9d371a", linewidth=1.0)
        ax.set(xlim=(bounds[0], bounds[2]), ylim=(bounds[1], bounds[3]), title=title)
        ax.set_xlabel("Longitude (°)")
        ax.set_ylabel("")
        ax.xaxis.set_major_locator(MaxNLocator(4))
        ax.ticklabel_format(useOffset=False)
    axes[0].set_ylabel("Latitude (°)")
    fig.suptitle("Cooper River · NOAA US5SC1LO + computed isobaths", fontsize=16, y=0.97)
    fig.legend(
        handles=[
            Line2D([], [], color="#9d371a", label="NOAA charted contours"),
            Line2D([], [], color="#1565bd", label="Computed contours · opacity shows minimum model confidence"),
        ],
        loc="lower center",
        bbox_to_anchor=(0.5, 0.07),
        ncol=2,
        frameon=False,
    )
    fig.text(0.5, 0.042, "Advisory reconstruction for simulation and appraisal · Not for navigation",
             ha="center", color="#454d57", fontsize=10)
    fig.subplots_adjust(left=0.075, right=0.98, bottom=0.18, top=0.84, wspace=0.19)
    fig.savefig(args.output, dpi=145)


if __name__ == "__main__":
    main()
