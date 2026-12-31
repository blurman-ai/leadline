"""Compose the gate 4 methods still or its sequential reveal from the film directory.

Run methods.sh data to produce the JSON probes. Shared chart, surface and sheet
assets are the same inputs used by the rest of the storyboard.
"""

import argparse
import json
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

from style import C, CONF, DEPTH, FONT, FT, LAND, PLACE, METHODS_CAMERA
from prof import along, chart, line, load

# Each citation is the public basis for the product adaptation named in code.
# The published Clough–Tocher proceedings are dated 1966, from the 1965 conference.
SHEET = [
    (
        "Charted lines kept",
        "Anglada 1997",
        "src/cdt.cpp: delaunayConstrained",
        "Computers & Graphics 21(2):215–223",
        "https://doi.org/10.1016/S0097-8493(96)00085-4",
    ),
    (
        "Edge flips",
        "Lawson 1977",
        "src/cdt.cpp: LiveCdt::insert, legalizeEdge",
        "Mathematical Software III",
        "https://doi.org/10.1016/B978-0-12-587260-7.50011-X",
    ),
    (
        "Exact predicates",
        "Shewchuk 1997",
        "src/predicates.cpp: orient2d, inCircle",
        "Discrete & Computational Geometry 18:305–363",
        "https://doi.org/10.1007/PL00009321",
    ),
    (
        "Finer triangles",
        "Ruppert 1995",
        "src/interpolate/graded_mesh.cpp: gradedMesh",
        "Journal of Algorithms 18(3):548–585",
        "https://doi.org/10.1006/jagm.1995.1021",
    ),
    (
        "Elastic sheet",
        "Smith & Wessel 1990",
        "src/interpolate/tension_surface.cpp: solveTensionSurface",
        "Geophysics 55(3):293–305",
        "https://doi.org/10.1190/1.1442837",
    ),
    (
        "Cubic patches",
        "Clough & Tocher 1966",
        "src/interpolate/curved_tin.cpp: drawTin; src/interpolate/clough_tocher.cpp: cloughTocherMicros",
        "AFFDL-TR-66-80, pp. 515–545 (1965 conference)",
        "https://contrails.library.iit.edu/item/160951",
    ),
    (
        "Monotone slope",
        "Fritsch & Carlson 1980",
        "src/interpolate/tension_surface.cpp: buildFcPenalty",
        "SIAM Journal on Numerical Analysis 17(2):238–246",
        "https://doi.org/10.1137/0717021",
    ),
    (
        "Shore profile",
        "Dean 1991",
        "src/interpolate/tension_surface.cpp: estimateAdaptiveDepthPower, transformPowerSpace",
        "Journal of Coastal Research 7(1):53–84",
        "https://www.jstor.org/stable/4297805",
    ),
    (
        "Along the shore",
        "Merwade et al. 2006",
        "src/interpolate/tension_surface.cpp: applyStrikeAnisotropy",
        "Merwade, Maidment & Goff, Journal of Hydrology 331:731–741",
        "https://doi.org/10.1016/j.jhydrol.2006.06.018",
    ),
    (
        "Channel axis",
        "Prasad 2007",
        "src/geomorph/channel_middle.cpp: channelMiddle; src/geomorph/channel_bed.cpp: findChannelBeds",
        "Image and Vision Computing 25(10):1557–1571",
        "https://doi.org/10.1016/j.imavis.2006.06.025",
    ),
    (
        "No invented pit",
        "Jacobson et al. 2012",
        "src/interpolate/extremum_limiter.cpp: limitUnchartedExtrema",
        "Jacobson, Weinkauf & Sorkine, Computer Graphics Forum 31(5)",
        "https://doi.org/10.1111/j.1467-8659.2012.03163.x",
    ),
    (
        "Confidence",
        "Amante & Eakins 2016",
        "src/geomorph/confidence.cpp: ConfidenceField::support",
        "Journal of Coastal Research SI 76:123–133",
        "https://doi.org/10.2112/si76-011",
    ),
]
SAYS = "Deterministic methods only. No AI inside."
W, H = 1920, 1080
Q = 2
CW, CH, GAP = 338, 290, 20
MX, TOP = (W - 4 * CW - 3 * GAP) // 2, 132
PH = 196
w, h = CW * Q, PH * Q  # Q: drawn twice as large
f = lambda z, k="Bold": ImageFont.truetype(FONT.format(k), z)
hx = lambda c: np.array([int(c[i : i + 2], 16) for i in (1, 3, 5)], float)


def ramp(S, t):
    t = np.clip(t, 0, 1)
    P = [p for p, _ in S]
    K = np.array([hx(c) for _, c in S])
    return np.stack([np.interp(t, P, K[:, i]) for i in range(3)], -1)


def J(n):
    return json.loads(Path(f"met/{n}.json").read_text())


NOTE = {}


class Plan:  # a map: x0,y0 the lower left corner, and the width in metres
    def __init__(s, x0, y0, wide, bg=C["blank"]):
        s.x0, s.y0, s.k = x0, y0, w / wide
        s.im = Image.new("RGB", (w, h), bg)
        s.d = ImageDraw.Draw(s.im)
        s.box = (x0, y0, x0 + wide, y0 + h / s.k)

    def p(s, a):
        a = np.asarray(a, float)
        return np.stack([(a[..., 0] - s.x0) * s.k, h - (a[..., 1] - s.y0) * s.k], -1)

    def near(s, T, m=0):
        x0, y0, x1, y1 = s.box
        q = T[..., :2]
        return T[
            ((q.max(1) >= [x0 - m, y0 - m]) & (q.min(1) <= [x1 + m, y1 + m])).all(1)
        ]

    def fill(s, T, col):
        [
            s.d.polygon([tuple(v) for v in t], fill=tuple(int(v) for v in c))
            for t, c in zip(s.p(T[..., :2]), col)
        ]

    def mesh(s, T, c, u):
        [
            s.d.line([tuple(v) for v in (*t, t[0])], fill=c, width=u)
            for t in s.p(T[..., :2])
        ]

    def segs(s, A, c, u):
        [
            (
                s.d.line([tuple(a), tuple(b)], fill=c, width=u),
                s.d.ellipse((*(a - u / 2 + 0.5), *(a + u / 2 - 0.5)), fill=c),
                s.d.ellipse((*(b - u / 2 + 0.5), *(b + u / 2 - 0.5)), fill=c),
            )
            for a, b in s.p(A)
        ]

    def way(s, L, c, u):
        s.segs(np.stack([L[:-1], L[1:]], 1), c, u)

    def gold(s, n, u=7, r=11):
        S, I = chart(n)
        s.segs(s.near(I[:, :4].reshape(-1, 2, 2)), C["charted"], u)
        [
            dot(s.d, *q, r)
            for q in s.p(S[:, :2])
            if -r < q[0] < w + r and -r < q[1] < h + r
        ]


def dot(d, x, y, r=13):
    d.ellipse(
        (x - r, y - r, x + r, y + r), fill=C["charted"], outline=C["ink"], width=4
    )


def shaded(T, deep, lift):  # water colour by depth with a light from the north-west
    n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]) * [1, 1, 1.0]
    n[n[:, 2] < 0] *= -1
    g = n[:, :2] / np.maximum(n[:, 2:], 1e-9) * lift  # depth is positive down
    s = 1 + 0.55 * np.clip(
        (g @ np.array([-0.7, 0.7])) / np.sqrt(1 + (g**2).sum(1)), -0.6, 0.6
    )
    return np.clip(ramp(DEPTH, T[..., 2].mean(1) / deep) * s[:, None], 0, 255)


def cut(T, l):  # an isobath from triangles
    z = T[..., 2] - l
    o = []
    for i in range(3):
        a, b, c = T[:, i], T[:, (i + 1) % 3], T[:, (i + 2) % 3]
        za, zb, zc = z[:, i], z[:, (i + 1) % 3], z[:, (i + 2) % 3]
        k = ((za > 0) != (zb > 0)) & ((za > 0) != (zc > 0))
        a, b, c, za, zb, zc = (v[k] for v in (a, b, c, za, zb, zc))
        o.append(
            np.stack(
                [
                    a + (b - a) * (za / (za - zb))[:, None],
                    a + (c - a) * (za / (za - zc))[:, None],
                ],
                1,
            )[..., :2]
        )
    return np.concatenate(o)


def section(
    on, off, pts, top=54, foot=0.9, left=0
):  # sky, water, sand; the line with the method and without it
    on, off = np.array(on), np.array(off)
    deep = max(on[:, 1].max(), off[:, 1].max())
    L0, L1 = on[0, 0], on[-1, 0]
    X = lambda v: 22 + (np.asarray(v) - L0) / (L1 - L0) * (w - 44)
    Y = lambda z: top + np.asarray(z) / deep * (h * foot - top)
    y = np.arange(h)[:, None]
    g = np.where(
        y[..., None] < top,
        ramp([(0, C["sky0"]), (1, C["sky1"])], y[:, 0] / top)[:, None],
        ramp([(0, DEPTH[2][1]), (1, DEPTH[5][1])], (y[:, 0] - top) / (h - top))[
            :, None
        ],
    )
    im = Image.fromarray(np.broadcast_to(g, (h, w, 3)).astype("u1"))
    d = ImageDraw.Draw(im)
    A = list(zip(X(on[:, 0]), Y(on[:, 1])))
    B = list(zip(X(off[:, 0]), Y(off[:, 1])))
    A = [(0, A[0][1])] + A if left else A
    d.polygon([(A[0][0], h)] + A + [(w, h)], fill=C["sand0"])
    m = Image.new("L", (w, h))
    ImageDraw.Draw(m).polygon(B + A[::-1] if not left else B + A[:0:-1], fill=135)
    im.paste(Image.new("RGB", (w, h), C["closed"]), (0, 0), m)
    d = ImageDraw.Draw(im)
    d.line([(0, top), (w, top)], fill=C["text"], width=4)
    q = np.array(B)
    s = np.r_[0, np.cumsum(np.hypot(*np.diff(q, axis=0).T))]
    for a in np.arange(0, s[-1], 34):
        t = np.linspace(a, min(a + 21, s[-1]), 5)
        d.line(
            list(zip(np.interp(t, s, q[:, 0]), np.interp(t, s, q[:, 1]))),
            fill=C["without"],
            width=8,
        )
    d.line(A, fill=C["text"], width=11, joint="curve")
    [dot(d, X(a), Y(z), 15) for a, z in pts]
    return im


V0 = dict(
    x0=3300, y0=5040, wide=950
)  # the place in Lituya Bay of the squares about triangles


def lit(k):
    return np.array(L_[k])


def triangles():
    p = Plan(**V0)
    T = p.near(lit("chart"))
    p.mesh(T, C["iso"], 3)
    p.gold("lituya.chart")
    NOTE["Charted lines kept"] = dict(
        faces=len(T), chart="US5AK1NB", probe="met/lituya.json"
    )
    return p.im


def finer():
    p = Plan(**V0)
    T = p.near(lit("mesh"))
    p.mesh(T, C["iso"], 2)
    p.gold("lituya.chart")
    NOTE["Finer triangles"] = dict(
        faces=len(T), chart="US5AK1NB", probe="met/lituya.json"
    )
    return p.im


def sheet():
    D = np.load("sheet.npz")
    azimuth, elevation, exaggeration = METHODS_CAMERA
    R = np.radians(azimuth)
    r = np.array([[np.cos(R), np.sin(R)], [-np.sin(R), np.cos(R)]])
    el = np.radians(elevation)

    def project(q, z):
        u = np.asarray(q) @ r
        return np.stack(
            [
                u[..., 0],
                -u[..., 1] * np.sin(el) + np.asarray(z) * exaggeration * np.cos(el),
            ],
            -1,
        )

    projected = project(D["P"], D["b"])
    low = projected.min(0)
    high = projected.max(0)
    scale = min((w - 70) / (high[0] - low[0]), (h - 60) / (high[1] - low[1]))

    def P(q, z):
        return (project(q, z) - (low + high) / 2) * scale + [w / 2, h / 2]

    im = Image.new("RGB", (w, h), C["table"])
    d = ImageDraw.Draw(im)
    F, XY, z = D["F"], D["P"], D["b"]
    T = np.concatenate([XY[F], z[F][..., None]], -1)
    o = np.argsort(-(T[..., :2].mean(1) @ r)[:, 1])
    c = shaded(T, 46, 16)
    [
        d.polygon(
            [tuple(v) for v in P(T[i][:, :2], T[i][:, 2])],
            fill=tuple(int(v) for v in c[i]),
        )
        for i in o
    ]
    A = [(l * FT, cut(T, l * FT)) for l in range(40, 131, 10)]
    [
        d.line([tuple(v) for v in P(s, np.full(2, l))], fill=C["iso"], width=5)
        for l, S in A
        for s in S
    ]
    [dot(d, *P(v[:2], v[2]), 19) for v in D["fix"]]
    NOTE["Elastic sheet"] = dict(
        source="sheet.npz", charted_depths_m=D["fix"][:, 2].tolist()
    )
    return im


def diagram():
    image = Image.new("RGB", (w, h), C["blank"])
    return image, ImageDraw.Draw(image)


def flips():
    image, draw = diagram()
    # The fourth vertex lies inside ABC's circumcircle and outside ABC.
    # Flipping AC to BD restores the local Delaunay criterion.
    quad = np.array([(0, 100), (30, 0), (125, 25), (90, 90)])
    for offset, (start, finish), color in (
        (0.07, (0, 2), C["without"]),
        (0.57, (1, 3), C["iso"]),
    ):
        scale = min(w * 0.36 / 125, h * 0.73 / 100)
        points = quad * scale + [w * offset, (h - 100 * scale) / 2]
        draw.line([tuple(v) for v in (*points, points[0])], fill=C["curve"], width=5)
        draw.line([tuple(points[start]), tuple(points[finish])], fill=color, width=10)
        for x, y in points:
            dot(draw, x, y)
    x, y = w * 0.5, h * 0.5
    draw.line([(x - 21, y), (x + 18, y)], fill=C["iso"], width=5)
    draw.line([(x + 4, y - 12), (x + 18, y), (x + 4, y + 12)], fill=C["iso"], width=5)
    NOTE["Edge flips"] = (
        "Exact local Delaunay construction: positive in-circle determinant for the left diagonal."
    )
    return image


def predicates():
    image, draw = diagram()
    # These three integer offsets have radius 5. The candidate (1, -1)
    # is strictly inside the circle, so the exact in-circle sign is positive in CCW order.
    center = np.array([w * 0.50, h * 0.50])
    scale = h * 0.080
    radius = scale * 5
    draw.ellipse((*(center - radius), *(center + radius)), outline=C["curve"], width=6)
    points = center + scale * np.array([(-4, 3), (0, -5), (5, 0)])
    draw.line([tuple(v) for v in (*points, points[0])], fill=C["iso"], width=6)
    for x, y in points:
        dot(draw, x, y)
    x, y = center + scale * np.array([1, -1])
    draw.ellipse((x - 13, y - 13, x + 13, y + 13), fill=C["iso"])
    NOTE["Exact predicates"] = (
        "Exact circle construction. The product uses wide integer signs, with a signed 256-bit fallback for inCircle."
    )
    return image


def patches():
    image, draw = diagram()
    corners = np.array(
        [[w * 0.14, h * 0.84], [w * 0.47, h * 0.12], [w * 0.86, h * 0.84]]
    )
    center = corners.mean(axis=0)
    for index, tone in enumerate(("open", "blank", "side")):
        first, second = corners[index], corners[(index + 1) % 3]
        draw.polygon([tuple(first), tuple(second), tuple(center)], fill=C[tone])
    # Contours of the same cubic on all three subtriangles show continuity at the splits.
    mask = Image.new("L", image.size)
    ImageDraw.Draw(mask).polygon([tuple(v) for v in corners], fill=255)
    contours = image.copy()
    pen = ImageDraw.Draw(contours)
    x = np.linspace(0, 1, 240)
    for level in (0.39, 0.53, 0.67, 0.81):
        y = level + 5.0 * (x - 0.50) ** 3
        pen.line(list(zip(x * w, y * h)), fill=C["iso"], width=6)
    image.paste(contours, mask=mask)
    draw.line([tuple(v) for v in (*corners, corners[0])], fill=C["curve"], width=5)
    for corner in corners:
        draw.line([tuple(corner), tuple(center)], fill=C["curve"], width=5)
        dot(draw, *corner)
    NOTE["Cubic patches"] = (
        "Exact barycentre split and continuous cubic example across the three subtriangles."
    )
    draw.ellipse(
        (center[0] - 8, center[1] - 8, center[0] + 8, center[1] + 8), fill=C["iso"]
    )
    return image


def slope():
    D = J("slope")
    NOTE["Monotone slope"] = dict(
        input_m=D["given"],
        peak_difference_m=float(np.abs(np.array(D["on"]) - D["off"])[:, 1].max()),
    )
    return section(D["on"], D["off"], D["given"])


def shore():
    D = J("shore")
    on, of = (np.array(D[k]) for k in ("on", "off"))
    k = on[:, 0] <= 2150
    NOTE["Shore profile"] = dict(
        input_m=D["given"],
        depth_power=D["power"],
        peak_difference_m=float(np.abs(on - of)[:, 1].max()),
    )
    return section(
        on[k], of[k], [p for p in D["given"] if p[0] <= on[k][-1, 0]], foot=0.86
    )


def land(p, n):
    D = np.load(n + ".npz")
    X, Y, Z = D["X"], D["Y"], D["Z"]
    gx, gy = (p.x0 + np.arange(w) / p.k), (p.y0 + (h - np.arange(h)) / p.k)
    i = np.clip(np.searchsorted(X, gx), 1, len(X) - 1)
    j = np.clip(np.searchsorted(Y, gy), 1, len(Y) - 1)
    dy, dx = np.gradient(Z, Y[1] - Y[0], X[1] - X[0])
    s = 1 + 0.7 * np.clip(dx * 0.7 - dy * 0.7, -0.6, 0.6)
    c = np.clip(ramp(LAND, Z / PLACE[n]["hmax"]) * s[..., None], 0, 255)[np.ix_(j, i)]
    p.im.paste(Image.fromarray(c.astype("u1")))


def strike():
    image, draw = diagram()
    # For a symmetric TIN star between straight parallel isobaths the diffused
    # unit direction is horizontal. The boost is 1 + gain*cos(angle)^2, and
    # opposite edge offsets cancel in the plane-preserving correction.
    for y in (h * 0.15, h * 0.85):
        draw.line([(w * 0.10, y), (w * 0.90, y)], fill=C["charted"], width=7)
        for x in (w * 0.10, w * 0.90):
            dot(draw, x, y)
    x, y = w / 2, h / 2
    reach = h * 0.22
    for dx, dy, weight in ((1, 0, 2), (-1, 0, 2), (0, 1, 1), (0, -1, 1)):
        tip = x + reach * dx, y + reach * dy
        shaft = (x, y), tip
        back_x, back_y = tip[0] - 21 * dx, tip[1] - 21 * dy
        arrow = [
            (back_x - 13 * dy, back_y + 13 * dx),
            tip,
            (back_x + 13 * dy, back_y - 13 * dx),
        ]
        draw.line(shaft, fill=C["iso"], width=5 * weight)
        draw.line(arrow, fill=C["iso"], width=5 * weight, joint="curve")
    NOTE["Along the shore"] = (
        "Exact symmetric TIN construction: at unit gain, the along-contour conductance is doubled and the across-contour conductance is unchanged."
    )
    return image


def channel():
    D = J("lmoee")
    p = Plan(2900, 4560, 1750)
    T = p.near(np.array(D["chart"]))
    p.fill(T, shaded(T, 6.5, 20))
    best = max([c for c in D["channels"] if c["deeper"]], key=lambda c: c["lengthM"])
    p.mesh(T, C["curve"], 3)
    m = np.array(best["middle"])
    p.way(m, C["ink"], 19)
    p.way(m, C["iso"], 12)
    p.gold("lmoee.chart")
    NOTE["Channel axis"] = dict(
        chart="US5LMOEE",
        level_m=best["level"],
        length_m=best["lengthM"],
        mean_width_m=best["widthM"],
        probe="met/lmoee.json",
    )
    return p.im


def pit():
    S, I = chart("lituya.chart")
    q = [
        np.array(v, float)
        for v in ((7191, 5271), (7184, 5605), (7230, 6397), (7293, 6713), (7256, 6938))
    ]
    q = [S[np.hypot(*(S[:, :2] - v).T).argmin()] for v in q]
    legs = [line(a[:2], b[:2], 3.0) for a, b in zip(q, q[1:])]
    o = np.r_[0, np.cumsum([l[1][-1] for l in legs])]
    P = np.concatenate([l[0] for l in legs])
    s = np.concatenate([l[1] + k for l, k in zip(legs, o)])
    a, b = (along(load(g), P) for g in ("lituya.l6.surface.glb", "lituya.surface.glb"))
    k = np.isfinite(a) & np.isfinite(b)
    NOTE["No invented pit"] = dict(
        chart="US5AK1NB",
        product="lituya.surface.glb",
        without="lituya.l6.surface.glb",
        peak_difference_m=float(np.abs(a - b)[k].max()),
    )
    return section(np.c_[s, b][k], np.c_[s, a][k], [(d, z[2]) for d, z in zip(o, q)])


def confidence():
    D = np.load("cooper.npz")
    p = Plan(1180, 4780, 2100)
    land(p, "cooper")
    V, F, c = D["V"], D["F"], D["cs"]
    T = np.concatenate([V[F][..., :2], c[F][..., None]], -1)
    T = p.near(T)
    x = np.concatenate(
        [
            [
                (t[0], (t[0] + t[1]) / 2, (t[0] + t[2]) / 2),
                (t[1], (t[0] + t[1]) / 2, (t[1] + t[2]) / 2),
                (t[2], (t[0] + t[2]) / 2, (t[1] + t[2]) / 2),
                ((t[0] + t[1]) / 2, (t[1] + t[2]) / 2, (t[0] + t[2]) / 2),
            ]
            for t in T
        ]
    )
    p.fill(x, ramp(CONF, x[..., 2].mean(1)))
    p.gold("cooper.chart", 6, 10)
    NOTE["Confidence"] = dict(chart="US5SC1LO", source="cooper.npz: cs (_SUPPORT)")
    return p.im


DRAW = [
    triangles,
    flips,
    predicates,
    finer,
    sheet,
    patches,
    slope,
    shore,
    strike,
    channel,
    pit,
    confidence,
]


def cells():
    global L_
    L_ = {
        key: np.array(value)
        for key, value in J("lituya").items()
        if key in ("chart", "mesh")
    }
    result = []
    for draw, (name, source, *_) in zip(DRAW, SHEET, strict=True):
        card = Image.new("RGB", (CW * Q, CH * Q), C["shade"])
        card.paste(draw(), (0, 0))
        canvas = ImageDraw.Draw(card)
        for label, y, font, color in (
            (name, PH + 8, f(33 * Q), C["text"]),
            (source, PH + 53, f(25 * Q, "Regular"), C["label"]),
        ):
            if canvas.textlength(label, font=font) >= (CW - 24) * Q:
                raise ValueError(f"Label does not fit: {label}")
            canvas.text((CW * Q / 2, y * Q), label, anchor="mt", font=font, fill=color)
        mask = Image.new("L", card.size)
        ImageDraw.Draw(mask).rounded_rectangle(
            (0, 0, card.width - 1, card.height - 1), 14 * Q, fill=255
        )
        result.append(
            (
                card.resize((CW, CH), Image.Resampling.LANCZOS),
                mask.resize((CW, CH), Image.Resampling.LANCZOS),
            )
        )
    return result


def ease(t):
    t = max(0.0, min(1.0, t))
    return t * t * (3 - 2 * t)


STEP, FADE = 0.36, 0.28


def frame(cards, time):
    image = Image.new("RGB", (W, H), C["table"])
    dim = Image.new("RGB", (CW, CH), C["side"])
    for i, (card, mask) in enumerate(cards):
        position = MX + i % 4 * (CW + GAP), TOP + i // 4 * (CH + GAP)
        image.paste(
            Image.blend(dim, card, ease((time - i * STEP) / FADE)), position, mask
        )
    ImageDraw.Draw(image).text(
        (W / 2, 45), SAYS, anchor="mt", font=f(55), fill=C["text"]
    )
    return image


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=("still", "frames"))
    parser.add_argument("output", type=Path)
    parser.add_argument("fps", nargs="?", type=int, default=30)
    args = parser.parse_args()
    if args.fps <= 0:
        parser.error("fps must be positive")
    cards = cells()
    end = (len(cards) - 1) * STEP + FADE
    final = frame(cards, end)
    if args.mode == "still":
        final.save(args.output)
        squares = [
            dict(
                name=name,
                source=credit,
                code=code,
                published=publication,
                reference=reference,
                drawn=NOTE[name],
            )
            for name, credit, code, publication, reference in SHEET
        ]
        args.output.with_suffix(".json").write_text(
            json.dumps(dict(line=SAYS, squares=squares), indent=2, ensure_ascii=False)
            + "\n"
        )
    else:
        args.output.mkdir(parents=True, exist_ok=True)
        # Each card finishes lighting before the next one starts. Hold the finished sheet for five seconds.
        for index in range(int(np.ceil((end + 5) * args.fps))):
            t = index / args.fps
            image = frame(cards, t) if t < end else final
            image.save(args.output / f"{index:04d}.png", compress_level=1)


if __name__ == "__main__":
    main()
