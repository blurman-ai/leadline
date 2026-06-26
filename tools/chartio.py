"""Shared reader for the leadline sparse.chart text format (matches C++ writeChart).

Used by the render tools. Reading exported data only — no geometry logic.
"""


def parse_chart(path):
    toks = []
    for line in open(path):
        if not line.startswith("#"):
            toks.extend(line.split())
    return _consume(iter(toks))


def _consume(it):
    chart = {"scale": 1.0, "ox": 0.0, "oy": 0.0,
             "contours": [], "soundings": [], "depare": [], "walls": [], "land": []}
    nxt = lambda: next(it)
    try:
        while True:
            kw = next(it)
            if kw == "META":
                chart["scale"], chart["ox"], chart["oy"] = float(nxt()), float(nxt()), float(nxt())
            elif kw == "CONTOUR":
                level, n = float(nxt()), int(nxt())
                segs = [(int(nxt()), int(nxt()), int(nxt()), int(nxt())) for _ in range(n)]
                chart["contours"].append((level, segs))
            elif kw == "SOUNDING":
                n = int(nxt())
                chart["soundings"] = [(int(nxt()), int(nxt()), float(nxt())) for _ in range(n)]
            elif kw == "DEPARE":
                zmin, zmax, n = float(nxt()), float(nxt()), int(nxt())
                segs = [(int(nxt()), int(nxt()), int(nxt()), int(nxt())) for _ in range(n)]
                chart["depare"].append((zmin, zmax, segs))
            elif kw == "WALL":
                n = int(nxt())
                chart["walls"].append([(int(nxt()), int(nxt())) for _ in range(n)])
            elif kw == "LAND":  # LNDARE land-polygon boundary segments — the de-facto coastline
                n = int(nxt())
                chart["land"].append([(int(nxt()), int(nxt()), int(nxt()), int(nxt())) for _ in range(n)])
    except StopIteration:
        return chart


def seg_lines(segs, chart):
    s, ox, oy = chart["scale"], chart["ox"], chart["oy"]
    return [[(ox + ax / s, oy + ay / s), (ox + bx / s, oy + by / s)] for (ax, ay, bx, by) in segs]
