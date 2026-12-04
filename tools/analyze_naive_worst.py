#!/usr/bin/env python3
"""Decomposition analysis of naive_worst_probe per-sample rows (#157).

Reads the SAMPLE rows emitted by tools/naive_worst_probe.cpp and produces the worst-case
decomposition tables: population x count x mean/p95/max deviation, binned by the measurable
situational features of each sample location, plus the tail-concentration ratios that decide
whether the p95+ tail is one morphological population or proportional noise. Statistics over
emitted measurements only — no pipeline geometry.

--verify-chart CHART independently recomputes width/u/snd for a few probe rows straight from
the chart file (brute-force nearest-point scan, no shared code with the C++ probe) and prints
the side-by-side comparison. This is the implementation spot-check, not an analysis input.

Usage: analyze_naive_worst.py PROBE_TXT [--verify-chart CHART]
"""

import math
import sys


def parse(path):
    meta = {}
    samples = []
    for line in open(path):
        tok = line.split()
        if not tok:
            continue
        if tok[0] == "META":
            for i in range(1, len(tok) - 1, 2):
                meta[tok[i]] = tok[i + 1]
        elif tok[0] == "SAMPLE":
            row = {}
            for i in range(1, len(tok) - 1, 2):
                row[tok[i]] = float(tok[i + 1])
            row["dir"] = int(row["dir"])
            row["br"] = int(row["br"])
            row["brsh"] = int(row["brsh"])
            row["brdp"] = int(row["brdp"])
            row["refcomp"] = int(row["refcomp"])
            samples.append(row)
    return meta, samples


def percentile(vals, pct):
    if not vals:
        return 0.0
    s = sorted(vals)
    rank = max(0, int(math.ceil(pct / 100.0 * len(s))) - 1)
    return s[min(rank, len(s) - 1)]


def stats(vals):
    if not vals:
        return (0, 0.0, 0.0, 0.0)
    return (len(vals), sum(vals) / len(vals), percentile(vals, 95), max(vals))


def binned(samples, keyfn):
    out = {}
    for s in samples:
        out.setdefault(keyfn(s), []).append(s["dev"])
    return out


def fmt_row(label, vals):
    n, mean, p95, mx = stats(vals)
    if n == 0:
        return None
    return "| %s | %d | %.1f | %.1f | %.1f |" % (label, n, mean, p95, mx)


def bin_of(v, cuts):
    for c in cuts:
        if v < c:
            return "<%g" % c
    return ">=%g" % cuts[-1]


def width_bin(s):
    return bin_of(s["width"], [500, 1000, 1500, 2000, 3000])


def snd_bin(s):
    return bin_of(s["snd"], [100, 250, 500, 1000, 2000])


def bend_bin(s):
    return bin_of(s["bend"], [5, 15, 30, 60, 120])


def wig_bin(s):
    return bin_of(s["wig"], [30, 60, 120, 240, 480])


def end_bin(s):
    if s["end"] < 0:
        return "closed"
    return bin_of(s["end"], [250, 500, 1000, 2500])


def brsh_bin(s):
    return str(min(s["brsh"], 3)) + ("+" if s["brsh"] > 3 else "")


def brdp_bin(s):
    return str(min(s["brdp"], 3)) + ("+" if s["brdp"] > 3 else "")


def u_bin(s):
    return bin_of(s["u"], [0.2, 0.4, 0.6, 0.8])


def ordered_keys(keys):
    def key_rank(k):
        if k == "closed":
            return (-1, 0.0)
        for prefix, val in (("<", 1.0), (">=", 2.0)):
            if k.startswith(prefix):
                return (1, val * float(k[len(prefix):].rstrip("+")))
        try:
            return (0, float(k.rstrip("+")))
        except ValueError:
            return (0, 0.0)

    return sorted(keys, key=key_rank)


FEATURES = [
    ("width (local strip width, m)", width_bin),
    ("snd (distance to nearest strip sounding, m)", snd_bin),
    ("bend (net heading change of nearest rung over +/-250 m, deg)", bend_bin),
    ("wig (total |turning| over +/-250 m — contour roughness, deg)", wig_bin),
    ("end (arc distance to contour endpoint, m)", end_bin),
    ("brsh (shallow components within 500 m of shallow hit)", brsh_bin),
    ("brdp (deep components within 500 m of deep hit)", brdp_bin),
    ("u (cross-strip position 0=shallow 1=deep)", u_bin),
]

BINNERS = {
    "width": width_bin,
    "snd": snd_bin,
    "bend": bend_bin,
    "wig": wig_bin,
    "end": end_bin,
    "brsh": brsh_bin,
    "brdp": brdp_bin,
    "u": u_bin,
}

DIRNAME = {0: "recon->ref (placement)", 1: "ref->recon (coverage-included)"}


def decomposition_tables(br):
    out = []
    for direction in (0, 1):
        pop = [s for s in br if s["dir"] == direction]
        out.append("### Direction %d: %s — %d bracketed samples\n" % (direction, DIRNAME[direction], len(pop)))
        for title, keyfn in FEATURES:
            out.append("**%s**\n" % title)
            out.append("| bin | n | mean | p95 | max |")
            out.append("|---|---:|---:|---:|---:|")
            groups = binned(pop, keyfn)
            for k in ordered_keys(groups.keys()):
                row = fmt_row(k, groups[k])
                if row:
                    out.append(row)
            out.append("")
    return out


def tail_analysis(br):
    out = ["## Tail concentration (bracketed population)\n"]
    for direction in (0, 1):
        pop = [s for s in br if s["dir"] == direction]
        devs = [s["dev"] for s in pop]
        cut = percentile(devs, 95)
        tail = [s for s in pop if s["dev"] >= cut]
        out.append("### Direction %d: p95 cutoff %.1f m, tail n=%d of %d\n" % (direction, cut, len(tail), len(pop)))
        out.append("| feature bin | pop share % | tail share % | concentration | tail mean |")
        out.append("|---|---:|---:|---:|---:|")
        for fname in ("width", "snd", "bend", "wig", "end", "brsh", "brdp"):
            keyfn = BINNERS[fname]
            popgroups = binned(pop, keyfn)
            tailgroups = binned(tail, keyfn)
            for k in ordered_keys(popgroups.keys()):
                ps = 100.0 * len(popgroups[k]) / max(1, len(pop))
                ts = 100.0 * len(tailgroups.get(k, [])) / max(1, len(tail))
                ratio = ts / ps if ps > 0 else 0.0
                tmean = sum(tailgroups.get(k, [0.0])) / max(1, len(tailgroups.get(k, [])))
                out.append("| %s %s | %.1f | %.1f | %.2f | %.1f |" % (fname, k, ps, ts, ratio, tmean))
            out.append("")
        rows = []
        for s in tail:
            dev = max(s["dev"], 1e-9)
            rows.append((abs(s["cross"]) / dev, abs(s["along"]) / dev, s["cross"], s["dev"]))
        if rows:
            mc = sum(r[0] for r in rows) / len(rows)
            ma = sum(r[1] for r in rows) / len(rows)
            posfrac = sum(1 for r in rows if r[2] > 0) / len(rows)
            out.append("Tail deviation decomposition: mean |cross|/dev=%.2f, mean |along|/dev=%.2f, "
                       "cross>0 (deep-ward) fraction %.2f "
                       "(isotropic direction would give ~0.64/0.64 and 0.50)\n" % (mc, ma, posfrac))
    return out


def joint_table(br):
    out = ["## Joint width x snd decomposition (mean dev, m; n in parentheses)\n"]
    for direction in (0, 1):
        pop = [s for s in br if s["dir"] == direction]
        out.append("### Direction %d\n" % direction)
        snds = ["<100", "<250", "<500", "<1000", ">=1000"]

        def snd5(s):
            b = snd_bin(s)
            return b if b in snds else ">=1000"

        out.append("| width \\ snd | " + " | ".join(snds) + " |")
        out.append("|" + "---|" * (len(snds) + 1))
        for wcut in (["<500", "<1000", "<1500", "<2000", "<3000", ">=3000"]):
            cells = []
            for sb in snds:
                vals = [s["dev"] for s in pop if width_bin(s) == wcut and snd5(s) == sb]
                if vals:
                    cells.append("%.0f (%d)" % (sum(vals) / len(vals), len(vals)))
                else:
                    cells.append("-")
            out.append("| %s | %s |" % (wcut, " | ".join(cells)))
        out.append("")
    return out


def rule_coverage(br):
    """The decisive table: simple interpretable rules, their population share, the share of the
    p95+ tail they capture, and the mean deviation inside vs outside the rule. If a small-share
    rule captures most of the tail AND the outside mean drops to the noise floor, the tail is one
    morphological population; if capture stays proportional, the tail is spread noise."""
    rules = [
        ("snd>=500 (sounding-sparse)", lambda s: s["snd"] >= 500),
        ("width>=2000 (wide)", lambda s: s["width"] >= 2000),
        ("snd>=500 AND width>=1500", lambda s: s["snd"] >= 500 and s["width"] >= 1500),
        ("snd>=500 OR width>=2000", lambda s: s["snd"] >= 500 or s["width"] >= 2000),
        ("closed nearest rung", lambda s: s["end"] < 0),
        ("bend>=120 (tight bend)", lambda s: s["bend"] >= 120),
        ("bend>=60", lambda s: s["bend"] >= 60),
        ("snd>=500 OR width>=2000 OR closed", lambda s: s["snd"] >= 500 or s["width"] >= 2000 or s["end"] < 0),
        ("snd>=250 AND width>=1500", lambda s: s["snd"] >= 250 and s["width"] >= 1500),
    ]
    out = ["## Rule coverage of the tail (bracketed population)\n"]
    for direction in (0, 1):
        pop = [s for s in br if s["dir"] == direction]
        devs = [s["dev"] for s in pop]
        cut = percentile(devs, 95)
        tail = [s for s in pop if s["dev"] >= cut]
        out.append("### Direction %d (p95 cutoff %.1f m, tail n=%d of %d)\n" % (direction, cut, len(tail), len(pop)))
        out.append("| rule | pop % | tail capture % | concentration | mean in | mean out | p95 out | max out |")
        out.append("|---|---:|---:|---:|---:|---:|---:|---:|")
        for name, rule in rules:
            inside = [s["dev"] for s in pop if rule(s)]
            outside = [s["dev"] for s in pop if not rule(s)]
            tailin = sum(1 for s in tail if rule(s))
            ps = 100.0 * len(inside) / max(1, len(pop))
            ts = 100.0 * tailin / max(1, len(tail))
            conc = ts / ps if ps > 0 else 0.0
            mi = sum(inside) / len(inside) if inside else 0.0
            mo = sum(outside) / len(outside) if outside else 0.0
            po = percentile(outside, 95)
            xo = max(outside) if outside else 0.0
            out.append("| %s | %.1f | %.1f | %.2f | %.0f | %.0f | %.0f | %.0f |" % (name, ps, ts, conc, mi, mo, po, xo))
        out.append("")
    return out


def truth_position_analysis(br):
    """Where the true hidden rung sits inside the strip (dir-1 samples measure truth's own u) and
    what deviation costs at each position. The hugging asymmetry is exam-data diagnosis, not a
    prediction input — it says WHETHER systematic structure exists for morphology to exploit."""
    out = ["## Truth cross-strip position vs deviation (dir 1, bracketed)\n"]
    pop = [s for s in br if s["dir"] == 1]
    hug = [s for s in pop if s["u"] < 0.2]
    mid = [s for s in pop if 0.3 <= s["u"] <= 0.7]
    deep = [s for s in pop if s["u"] > 0.8]
    out.append("truth arc fraction u<0.2 (hugging shallow): %.3f;  mid-strip 0.3-0.7: %.3f;  u>0.8: %.3f\n" %
               (len(hug) / len(pop), len(mid) / len(pop), len(deep) / len(pop)))
    out.append("| population | n | mean dev | p95 |")
    out.append("|---|---:|---:|---:|")
    for label, group in (("u<0.2 hugging", hug), ("0.3-0.7 mid-strip", mid), ("u>0.8 hugging deep", deep)):
        n, mean, p95, _ = stats([s["dev"] for s in group])
        out.append("| %s | %d | %.1f | %.1f |" % (label, n, mean, p95))
    out.append("")
    out.append("Split by width:\n")
    out.append("| width | u<0.2 mean (n) | mid-strip mean (n) |")
    out.append("|---|---:|---:|")
    for wname, wtest in (("<1500", lambda s: s["width"] < 1500), (">=1500", lambda s: s["width"] >= 1500)):
        a = [s["dev"] for s in hug if wtest(s)]
        b = [s["dev"] for s in mid if wtest(s)]
        out.append("| %s | %.0f (%d) | %.0f (%d) |" %
                   (wname, sum(a) / max(1, len(a)), len(a), sum(b) / max(1, len(b)), len(b)))
    out.append("")
    return out


def refcomp_table(br):
    out = ["## Per-reference-component (dir 1, bracketed)\n",
           "| refcomp | n | mean | p95 | max |", "|---:|---:|---:|---:|---:|"]
    pop = [s for s in br if s["dir"] == 1]
    groups = {}
    for s in pop:
        groups.setdefault(s["refcomp"], []).append(s["dev"])
    for comp in sorted(groups):
        row = fmt_row(str(comp), groups[comp])
        if row:
            out.append(row)
    out.append("")
    return out


# ---- independent verification: brute-force width/u/snd straight from the chart file ----

def nearest_on_segs(segsw, p):
    best = None
    bp = None
    for (ax, ay, bx, by) in segsw:
        ex, ey = bx - ax, by - ay
        len2 = ex * ex + ey * ey
        t = 0.0
        if len2 > 0.0:
            t = max(0.0, min(1.0, ((p[0] - ax) * ex + (p[1] - ay) * ey) / len2))
        qx, qy = ax + t * ex, ay + t * ey
        d = math.hypot(qx - p[0], qy - p[1])
        if best is None or d < best:
            best = d
            bp = (qx, qy)
    return best, bp


def verify(chart_path, meta, samples):
    sys.path.insert(0, "tools")
    from chartio import parse_chart

    ch = parse_chart(chart_path)
    sx, sy = ch["scaleX"], ch["scaleY"]
    ox, oy = ch["ox"], ch["oy"]
    l1, l2 = float(meta["l1"]), float(meta["l2"])

    def world_segments(level):
        out = []
        for lv, ss in ch["contours"]:
            if abs(lv - level) < 1e-9:
                for (ax, ay, bx, by) in ss:
                    out.append((ox + ax / sx, oy + ay / sy, ox + bx / sx, oy + by / sy))
        return out

    l1w = world_segments(l1)
    l2w = world_segments(l2)

    def bracket(p):
        d1, q1 = nearest_on_segs(l1w, p)
        d2, q2 = nearest_on_segs(l2w, p)
        w = math.hypot(q2[0] - q1[0], q2[1] - q1[1])
        return d1, d2, q1, q2, w

    def inside(p, d1, d2, q1, q2, w):
        if w <= 1e-9:
            return False
        t = ((p[0] - q1[0]) * (q2[0] - q1[0]) + (p[1] - q1[1]) * (q2[1] - q1[1])) / (w * w)
        if t < 0.0 or t > 1.0:
            return False
        return d1 + d2 <= 1.5 * w + 1e-9

    sndw = []
    for (gx, gy, depth) in ch["soundings"]:
        p = (ox + gx / sx, oy + gy / sy)
        d1, d2, q1, q2, w = bracket(p)
        if inside(p, d1, d2, q1, q2, w):
            sndw.append(p)

    # stitch the two rung levels into polylines (connectivity is unique up to reversal/rotation,
    # which bend/end are invariant to) for the independent bend/end check
    def stitch(level):
        segs = []
        for lv, ss in ch["contours"]:
            if abs(lv - level) < 1e-9:
                segs.extend(ss)
        adj = {}
        for i, (ax, ay, bx, by) in enumerate(segs):
            adj.setdefault((ax, ay), []).append(i)
            adj.setdefault((bx, by), []).append(i)
        used = [False] * len(segs)
        lines = []
        for i0 in range(len(segs)):
            if used[i0]:
                continue
            ax, ay, bx, by = segs[i0]
            chain = [(ax, ay), (bx, by)]
            used[i0] = True
            for backward in (True, False):
                while True:
                    endp = chain[0] if backward else chain[-1]
                    nxt = None
                    for ci in adj.get(endp, []):
                        if not used[ci]:
                            nxt = ci
                            break
                    if nxt is None:
                        break
                    used[nxt] = True
                    a2x, a2y, b2x, b2y = segs[nxt]
                    far = (b2x, b2y) if (a2x, a2y) == endp else (a2x, a2y)
                    if backward:
                        chain.insert(0, far)
                    else:
                        chain.append(far)
            lines.append(chain)
        return [[(ox + x / sx, oy + y / sy) for (x, y) in line] for line in lines]

    rung_lines = {l1: stitch(l1), l2: stitch(l2)}

    def line_arcs(pw):
        arc = [0.0]
        for k in range(1, len(pw)):
            arc.append(arc[-1] + math.hypot(pw[k][0] - pw[k - 1][0], pw[k][1] - pw[k - 1][1]))
        return arc

    def signed_turns(pw, closed):
        n = len(pw)
        out = [0.0] * n
        for i in range(n):
            interior = closed or (0 < i < n - 1)
            if not interior or n <= 2:
                continue
            pi = pw[i]
            pp = pw[(i + n - 1) % n]
            pn = pw[(i + 1) % n]
            a1 = math.atan2(pi[1] - pp[1], pi[0] - pp[0])
            a2 = math.atan2(pn[1] - pi[1], pn[0] - pi[0])
            d = a2 - a1
            while d > math.pi:
                d -= 2 * math.pi
            while d < -math.pi:
                d += 2 * math.pi
            out[i] = math.degrees(d)
        return out

    # replicate the C++ probe's bend/end feature: the nearer rung owns the sample, the window is
    # +/-250 m of arc along the owning polyline, net = |signed turning sum| inside the window
    def bend_end_at(p):
        d1, _ = nearest_on_segs(l1w, p)
        d2, _ = nearest_on_segs(l2w, p)
        level = l1 if d1 <= d2 else l2
        best = None
        for pw in rung_lines[level]:
            closed = len(pw) > 2 and pw[0] == pw[-1]
            pw2 = pw[:-1] if closed else pw
            segsw = []
            for k in range(len(pw2) - 1):
                segsw.append((pw2[k][0], pw2[k][1], pw2[k + 1][0], pw2[k + 1][1]))
            if closed:
                segsw.append((pw2[-1][0], pw2[-1][1], pw2[0][0], pw2[0][1]))
            if not segsw:
                continue
            dd, qq = nearest_on_segs(segsw, p)
            if best is None or dd < best[0]:
                best = (dd, pw2, closed, segsw, qq)
        if best is None:
            return None
        dd, pw2, closed, segsw, qq = best
        arc = line_arcs(pw2)
        total = arc[-1]
        if closed:
            total += math.hypot(pw2[0][0] - pw2[-1][0], pw2[0][1] - pw2[-1][1])
        # arc position of the nearest point: the segment whose projection matches qq
        arcp = None
        for k, (ax, ay, bx, by) in enumerate(segsw):
            ex, ey = bx - ax, by - ay
            len2 = ex * ex + ey * ey
            t = 0.0
            if len2 > 0.0:
                t = max(0.0, min(1.0, ((p[0] - ax) * ex + (p[1] - ay) * ey) / len2))
            qx, qy = ax + t * ex, ay + t * ey
            if math.hypot(qx - qq[0], qy - qq[1]) < 1e-6:
                arcp = arc[k] + t * math.sqrt(len2)
                break
        if arcp is None:
            return None
        turns = signed_turns(pw2, closed)
        hw = 250.0
        net = 0.0
        for i in range(len(pw2)):
            if turns[i] == 0.0:
                continue
            delta = arc[i] - arcp
            if closed and total > 1e-9:
                delta -= total * math.floor(delta / total + 0.5)
            if abs(delta) <= hw:
                net += turns[i]
        endd = -1.0 if closed else min(arcp, max(0.0, total - arcp))
        return abs(net), endd

    print("\n## Verification: probe rows vs independent brute force on the chart\n")
    print("strip soundings recomputed: %d\n" % len(sndw))
    print("| sample | width probe/brute | u probe/brute | snd probe/brute | bend probe/brute | end probe/brute |")
    print("|---|---:|---:|---:|---:|---:|")
    br0 = [s for s in samples if s["br"] == 1 and s["dir"] == 0]
    br1 = [s for s in samples if s["br"] == 1 and s["dir"] == 1]
    picks = br0[:2] + br1[:1]
    worst0 = max(br0, key=lambda s: s["dev"])
    worst1 = max(br1, key=lambda s: s["dev"])
    picks += [worst0, worst1]
    for s in picks:
        p = (s["x"], s["y"])
        d1, d2, q1, q2, w = bracket(p)
        u = d1 / (d1 + d2) if d1 + d2 > 1e-9 else 0.0
        snd = min((math.hypot(q[0] - p[0], q[1] - p[1]) for q in sndw), default=float("inf"))
        be = bend_end_at(p)
        bendtxt = "%.1f/%s" % (s["bend"], "%.1f" % be[0] if be else "?")
        endtxt = "%.0f/%s" % (s["end"], "%.0f" % be[1] if be else "?")
        print("| dir%d (%.0f,%.0f) dev %.0f | %.1f/%.1f | %.4f/%.4f | %.1f/%.1f | %s | %s |" %
              (s["dir"], p[0], p[1], s["dev"], s["width"], w, s["u"], u, s["snd"], snd, bendtxt, endtxt))


# ---- uniform-resample look comparison (Q2): turning at fixed arc density, comparable across arms ----

def parse_plan_rows(path):
    segs = {"NAIVE": [], "FUSED": [], "REF": []}
    for line in open(path):
        tok = line.split()
        if tok and tok[0] == "PLAN" and tok[1] in segs:
            segs[tok[1]].append(tuple(float(v) for v in tok[2:6]))
    return segs


def stitch_world(segs):
    def key(p):
        return (round(p[0], 3), round(p[1], 3))

    adj = {}
    for i, (ax, ay, bx, by) in enumerate(segs):
        adj.setdefault(key((ax, ay)), []).append(i)
        adj.setdefault(key((bx, by)), []).append(i)
    used = [False] * len(segs)
    lines = []
    for i0 in range(len(segs)):
        if used[i0]:
            continue
        ax, ay, bx, by = segs[i0]
        chain = [(ax, ay), (bx, by)]
        used[i0] = True
        for backward in (True, False):
            while True:
                endp = chain[0] if backward else chain[-1]
                nxt = None
                for ci in adj.get(key(endp), []):
                    if not used[ci]:
                        nxt = ci
                        break
                if nxt is None:
                    break
                used[nxt] = True
                a2, b2, c2, d2 = segs[nxt]
                far = (c2, d2) if key((a2, b2)) == key(endp) else (a2, b2)
                if backward:
                    chain.insert(0, far)
                else:
                    chain.append(far)
        lines.append(chain)
    return lines


def resample_arc(pw, step):
    out = [pw[0]]
    acc = 0.0
    i = 0
    cur = list(pw[0])
    while i + 1 < len(pw):
        x0, y0 = cur
        x1, y1 = pw[i + 1]
        seg = math.hypot(x1 - x0, y1 - y0)
        if seg <= 0.0:
            i += 1
            continue
        if acc + seg >= step:
            t = (step - acc) / seg
            cur = [x0 + t * (x1 - x0), y0 + t * (y1 - y0)]
            out.append(tuple(cur))
            acc = 0.0
        else:
            acc += seg
            cur = [x1, y1]
            i += 1
    return out


def resample_turning(lines, step):
    tot_turn = 0.0
    tot_n = 0
    tot_len = 0.0
    for pw in lines:
        rs = resample_arc(pw, step)
        if len(rs) < 3:
            continue
        tot_len += sum(math.hypot(rs[k + 1][0] - rs[k][0], rs[k + 1][1] - rs[k][1]) for k in range(len(rs) - 1))
        for k in range(1, len(rs) - 1):
            a1 = math.atan2(rs[k][1] - rs[k - 1][1], rs[k][0] - rs[k - 1][0])
            a2 = math.atan2(rs[k + 1][1] - rs[k][1], rs[k + 1][0] - rs[k][0])
            d = abs(a2 - a1)
            if d > math.pi:
                d = 2 * math.pi - d
            tot_turn += math.degrees(d)
            tot_n += 1
    mean_turn = tot_turn / tot_n if tot_n else 0.0
    per_km = tot_turn / (tot_len / 1000.0) if tot_len else 0.0
    return mean_turn, per_km


def isoeye_table(path):
    """Q2 fair look comparison: raw isoStats mean turning is vertex-density confounded, so the
    stitched polylines are resampled to uniform 100/250 m arc vertices before measuring turning."""
    segs = parse_plan_rows(path)
    out = ["## Uniform-resample look comparison (Q2)\n",
           "| arm | comps | mean turn deg @100 m | turn deg/km @100 m | mean turn deg @250 m | turn deg/km @250 m |",
           "|---|---:|---:|---:|---:|---:|"]
    for tag, name in (("NAIVE", "naive"), ("FUSED", "fused"), ("REF", "truth")):
        if not segs[tag]:
            continue
        lines = stitch_world(segs[tag])
        mt1, pk1 = resample_turning(lines, 100.0)
        mt2, pk2 = resample_turning(lines, 250.0)
        out.append("| %s | %d | %.2f | %.0f | %.2f | %.0f |" % (name, len(lines), mt1, pk1, mt2, pk2))
    out.append("")
    return out


def main():
    if len(sys.argv) < 2:
        sys.stderr.write("usage: analyze_naive_worst.py PROBE_TXT [--verify-chart CHART]\n")
        return 1
    meta, samples = parse(sys.argv[1])
    br = [s for s in samples if s["br"] == 1]
    unb = [s for s in samples if s["br"] == 0]
    print("# Naive worst-case decomposition\n")
    print("chart %s holdout %s, bracket %s..%s, reach %s m" %
          (meta.get("chart", "?"), meta.get("holdout", "?"), meta.get("l1", "?"), meta.get("l2", "?"),
           float(meta.get("bracket_reach_m", "0"))))
    print("\n## Reproduction check (probe rows vs bench summary in META)\n")
    print("| direction | probe n | probe mean | META mean | probe p95 | META p95 |")
    print("|---|---:|---:|---:|---:|---:|")
    for direction, prefix in ((0, "recon"), (1, "ref")):
        pop = [s["dev"] for s in br if s["dir"] == direction]
        n, mean, p95, _ = stats(pop)
        print("| %d | %d | %.3f | %s | %.3f | %s |" %
              (direction, n, mean, meta.get(prefix + "_br_mean", "?"), p95, meta.get(prefix + "_br_p95", "?")))
    print("\nBracketed %d samples, unbounded %d (unbounded not decomposed).\n" % (len(br), len(unb)))
    print("\n".join(decomposition_tables(br)))
    print("\n".join(joint_table(br)))
    print("\n".join(tail_analysis(br)))
    print("\n".join(rule_coverage(br)))
    print("\n".join(truth_position_analysis(br)))
    print("\n".join(refcomp_table(br)))
    print("\n".join(isoeye_table(sys.argv[1])))
    if "--verify-chart" in sys.argv:
        idx = sys.argv.index("--verify-chart")
        verify(sys.argv[idx + 1], meta, samples)
    return 0


if __name__ == "__main__":
    sys.exit(main())
