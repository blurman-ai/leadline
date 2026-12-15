#!/usr/bin/env python3
"""Chart geometry reader for overlays (world metres) — contour segments, walls, land rings."""
from __future__ import annotations

from pathlib import Path


def read_chart_geometry(chart_path: Path):
    lines = chart_path.read_text().splitlines()
    scale_x = scale_y = 1.0
    ox = oy = 0.0
    contours = []
    walls = []
    land = []
    i = 0
    while i < len(lines):
        tok = lines[i].split()
        if not tok:
            i += 1
            continue
        if tok[0] == "META":
            v = [float(x) for x in tok[1:]]
            if len(v) >= 4:
                scale_x, scale_y, ox, oy = v
            else:
                scale_x = scale_y = v[0]
                ox, oy = v[1], v[2]
        elif tok[0] == "CONTOUR":
            level = float(tok[1])
            n = int(tok[2])
            segs = []
            for k in range(n):
                p = [float(x) for x in lines[i + 1 + k].split()]
                segs.append(((p[0] / scale_x + ox, p[1] / scale_y + oy), (p[2] / scale_x + ox, p[3] / scale_y + oy)))
            contours.append((level, segs))
            i += n
        elif tok[0] == "WALL":
            n = int(tok[3])
            pts = []
            for k in range(n):
                p = [float(x) for x in lines[i + 1 + k].split()]
                pts.append((p[0] / scale_x + ox, p[1] / scale_y + oy))
            walls.append((tok[1], pts))
            i += n
        elif tok[0] == "LAND":
            n = int(tok[1])
            segs = []
            for k in range(n):
                p = [float(x) for x in lines[i + 1 + k].split()]
                segs.append(((p[0] / scale_x + ox, p[1] / scale_y + oy), (p[2] / scale_x + ox, p[3] / scale_y + oy)))
            land.append(segs)
            i += n
        elif tok[0] == "SOUNDING":
            i += int(tok[1])
        elif tok[0] == "DEPARE":
            i += int(tok[3])
        i += 1
    return {"contours": contours, "walls": walls, "land": land}
