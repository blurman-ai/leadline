"""Compare all noncollapsed edges of the GeoJSON and EncDotNet.S100 → GDAL readback."""

import collections
import json
import sys

import numpy as np
import pyogrio
import shapely

def edge(z, a, b):
    return (z, *sorted((tuple(a), tuple(b))))

expected = collections.Counter()
collapsed = 0
with open(sys.argv[1]) as source:
    for feature in json.load(source)["features"]:
        a, b = np.rint(np.asarray(feature["geometry"]["coordinates"]) * 1e7).astype("int64")
        if np.array_equal(a, b):
            collapsed += 1
        else:
            expected[edge(feature["properties"]["level"], a, b)] += 1

df = pyogrio.read_dataframe(sys.argv[2], layer="DEPCNT", columns=["VALDCO"])
actual = collections.Counter()
vertices = 0
for z, line in zip(df.VALDCO, df.geometry):
    for part in shapely.get_parts(line):
        points = np.rint(shapely.get_coordinates(part) * 1e7).astype("int64")
        # EncDotNet's S-57 translation emits endpoints in the S-57 edge as well
        # as in its connected nodes. GDAL therefore reports each endpoint twice.
        assert len(points) >= 4 and np.array_equal(points[0], points[1]) and np.array_equal(points[-1], points[-2])
        points = points[1:-1]
        vertices += len(points)
        for a, b in zip(points[:-1], points[1:]):
            actual[edge(z, a, b)] += 1

missing, extra = expected - actual, actual - expected
print(f"features={len(df)} vertices={vertices} decoded_edges={actual.total()} source_edges={expected.total()+collapsed} "
      f"collapsed={collapsed} missing={missing.total()} extra={extra.total()}")
print("Examples", list(missing.items())[:3], list(extra.items())[:3])
assert not missing and not extra
