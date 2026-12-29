"""Shared reader for the leadline sparse.chart text format (matches C++ writeChart).

Used by the render tools. Reading exported data only — no geometry logic.
"""


def _is_number(tok):
    try:
        float(tok)
        return True
    except (TypeError, ValueError):
        return False


def parse_chart(path):
    toks = []
    for line in open(path):
        if not line.startswith("#"):
            toks.extend(line.split())
    return _consume(toks)


def _consume(toks):
    chart = {"scale": 1.0, "scaleX": 1.0, "scaleY": 1.0, "ox": 0.0, "oy": 0.0,
             "contours": [], "soundings": [], "depare": [], "walls": [], "land": []}
    i = 0

    def take():
        nonlocal i
        v = toks[i]
        i += 1
        return v

    def peek(off):
        return toks[i + off] if i + off < len(toks) else None

    while i < len(toks):
        kw = take()
        if kw == "META":
            # writeChart emits "scaleX scaleY originX originY" (4 tokens, possibly anisotropic);
            # legacy charts emitted "scale originX originY" (3 tokens, isotropic). The token after
            # the numbers is a keyword, so a numeric 4th look-ahead distinguishes the two forms.
            if all(_is_number(peek(k)) for k in range(4)):
                sx, sy, ox, oy = (float(take()) for _ in range(4))
            else:
                sx = float(take())
                sy = sx
                ox, oy = float(take()), float(take())
            chart.update(scaleX=sx, scaleY=sy, scale=sx, ox=ox, oy=oy)
        elif kw == "CONTOUR":
            level, n = float(take()), int(take())
            segs = [(int(take()), int(take()), int(take()), int(take())) for _ in range(n)]
            chart["contours"].append((level, segs))
        elif kw == "SOUNDING":
            n = int(take())
            chart["soundings"] = [(int(take()), int(take()), float(take())) for _ in range(n)]
        elif kw in ("DEPARE", "DRGARE"):
            zmin, zmax, n = float(take()), float(take()), int(take())
            segs = [(int(take()), int(take()), int(take()), int(take())) for _ in range(n)]
            chart["depare"].append((zmin, zmax, segs))
        elif kw == "WALL":
            first = take()
            if first in ("COASTLINE", "QUAY"):
                wall_type, dry_height, n = first.lower(), float(take()), int(take())
            else:  # legacy untyped WALL: ENC COALNE semantics
                wall_type, dry_height, n = "coastline", 0.0, int(first)
            chart["walls"].append([(int(take()), int(take())) for _ in range(n)])
            chart.setdefault("wall_types", []).append(wall_type)
            chart.setdefault("wall_dry_heights", []).append(dry_height)
        elif kw == "LAND":  # LNDARE land-polygon boundary segments — the de-facto coastline
            n = int(take())
            chart["land"].append([(int(take()), int(take()), int(take()), int(take())) for _ in range(n)])
    return chart


def seg_lines(segs, chart):
    sx, sy = chart["scaleX"], chart["scaleY"]
    ox, oy = chart["ox"], chart["oy"]
    return [[(ox + ax / sx, oy + ay / sy), (ox + bx / sx, oy + by / sy)]
            for (ax, ay, bx, by) in segs]
