"""Compare all noncollapsed GeoJSON edges to an S-57 cell read by GDAL."""

import argparse
import collections
import json

import numpy as np
import pyogrio
import shapely

def edge(z, a, b):
    return (z, *sorted((tuple(a), tuple(b))))

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("source")
parser.add_argument("cell")
parser.add_argument("--native", action="store_true", help="Cell written directly with --format s57")
args = parser.parse_args()

expected = collections.Counter()
collapsed = 0
with open(args.source, encoding="utf-8") as source:
    for feature in json.load(source)["features"]:
        a, b = np.rint(np.asarray(feature["geometry"]["coordinates"]) * 1e7).astype("int64")
        if np.array_equal(a, b):
            collapsed += 1
        else:
            expected[edge(feature["properties"]["level"], a, b)] += 1

df = pyogrio.read_dataframe(args.cell, layer="DEPCNT", columns=["VALDCO", "INFORM", "NAME_RCID"],
                            RETURN_LINKAGES="ON")
if args.native:
    primitives = pyogrio.read_dataframe(args.cell, layer="Edge", read_geometry=False, RETURN_PRIMITIVES="ON")
    quality = primitives.set_index("RCID").QUAPOS
    for ids, text, line in zip(df.NAME_RCID, df.INFORM, df.geometry):
        assert len(ids) == 1 and quality.loc[ids[0]] == 4
        assert 0 < len(text) <= 300
        assert len(text.partition(":")[2].split()) == shapely.get_num_coordinates(line) - 1
actual = collections.Counter()
vertices = 0
for z, line in zip(df.VALDCO, df.geometry):
    for part in shapely.get_parts(line):
        points = np.rint(shapely.get_coordinates(part) * 1e7).astype("int64")
        # EncDotNet's S-57 translation emits endpoints in the S-57 edge as well
        # as in its connected nodes. GDAL therefore reports each endpoint twice.
        if not args.native:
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
