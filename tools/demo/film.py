"""Frames of the Lituya Bay film in Blender (EEVEE). Reads the .npz of film_prep.py.

One clock for stills and film: a still is a frame of the film. Chosen by hand: camera, light, colours (land: by height
and slope), order of appearance, the two vertical scales. Depths are the program's, the chart's or the survey's.

usage: blender -b -P film.py -- SCENE.npz OUTDIR TIMES [PERCENT] [SAMPLES]
       TIMES is t0:t1:n (n frames spread evenly) or a list of seconds 3,10.5; files are named by number
"""
import math
import os
import sys
import time

import bpy
import numpy as np
from mathutils import Matrix, Vector

path, outdir, times, *more = sys.argv[sys.argv.index("--") + 1:]
D = np.load(path)
SEA, LAND = 7.0, 2.0  # vertical scales
CX, CY, TOP = 4800., 6000., 150.
SWEEP = np.array([.94, .34])  # way of the two wipes over the chart
S0, S1 = 1800., 11000.  # where a wipe begins and ends along it

# time, look-at x, y, depth on screen, distance, heading, elevation above the horizon
CAMERA = np.array([
    [0.0, 5000, 5300, 0, 15500, 0, 88],
    [4.2, 5000, 5450, 0, 14300, 2, 80],
    [8.6, 5250, 6500, 60, 10900, 26, 36],
    [12.5, 5350, 6600, 60, 10300, 31, 32],
    [17.5, 5350, 6600, 60, 9900, 27, 34],
    [23.0, 5850, 6900, 50, 10900, 43, 24],
    [26.6, 4300, 6250, 60, 8200, 9, 42],
    [29.5, 4350, 6250, 60, 8200, 8, 43],
    [35.5, 5250, 6600, 60, 10000, 28, 33],
    [40.0, 6300, 7600, 0, 14500, 49, 15]])


def ease(t, a, b):
    x = np.clip((t - a) / (b - a), 0, 1)
    return x * x * (3 - 2 * x)


def state(t):
    """What is on the screen at a time."""
    return dict(
        rise=ease(t, 4.6, 7.6),  # the flat chart goes down to its depths, the land up to its heights
        digits=1 - ease(t, 4.2, 5.4),
        edges=ease(t, 6.6, 8.0) * (1 - ease(t, 18.2, 19.8)),
        rebuilt=S0 + (S1 - S0) * np.clip((t - 13.0) / 5.0, 0, 1) if t > 13 else -1e5,
        iso=ease(t, 18.6, 20.2),
        line=ease(t, 24.2, 28.0) if t < 30 else 1 - ease(t, 30, 30.8),
        line_on=1 - ease(t, 30, 30.8),
        survey=S0 + (S1 - S0) * np.clip((t - 31.0) / 5.0, 0, 1) if t > 31 else -1e5)


def camera(t):
    c = CAMERA
    i = int(np.clip(np.searchsorted(c[:, 0], t, "right") - 1, 0, len(c) - 2))
    m = np.gradient(c[:, 1:], c[:, 0], axis=0)
    m[0] = m[-1] = 0
    h = c[i + 1, 0] - c[i, 0]
    u = min(max((t - c[i, 0]) / h, 0), 1)
    v = ((2 * u**3 - 3 * u**2 + 1) * c[i, 1:] + (u**3 - 2 * u**2 + u) * h * m[i] + (3 * u**2 - 2 * u**3) * c[i + 1, 1:]
         + (u**3 - u**2) * h * m[i + 1])
    if os.environ.get("LOOK"):  # to try a view: x,y,depth,distance,heading,elevation by time, views parted by /
        v = [float(x) for x in os.environ["LOOK"].split("/")[int(t * 100) % 10].split(",")]
    look, az, el = Vector((v[0] - CX, v[1] - CY, -v[2] * SEA)), math.radians(v[4]), math.radians(v[5])
    back = Vector((-math.sin(az) * math.cos(el), -math.cos(az) * math.cos(el), math.sin(el)))
    up = Vector((math.sin(az) * math.sin(el), math.cos(az) * math.sin(el), math.cos(el)))
    return look + back * v[3], Matrix((up.cross(back), up, back)).transposed()


RAMP = [(0, (.56, .52, .38)), (.012, (.48, .66, .52)), (.05, (.24, .56, .50)), (.15, (.06, .36, .43)), (.4, (.015, .16, .32)), (1, (.008, .035, .14))]
CHART = [(-9, (.42, .55, .42)), (.05, (.30, .52, .66)), (5.4, (.43, .63, .74)), (9.1, (.56, .72, .80)), (18.2, (.70, .80, .85)), (36.5, (.78, .85, .88))]
SKY_LOW, SKY_HIGH, HAZE = (.62, .70, .76), (.10, .22, .42), (.50, .61, .70)
values = {}


def deep(z):
    x = np.clip(z / TOP, 0, 1)
    return np.stack([np.interp(x, [a for a, _ in RAMP], [c[i] for _, c in RAMP]) for i in range(3)], -1)


class Nodes:
    def __init__(self, name):
        self.m = bpy.data.materials.new(name)
        self.m.use_nodes = True
        self.t = self.m.node_tree
        self.t.nodes.clear()

    def __call__(self, kind, *ins, out=0, **props):
        n = self.t.nodes.new("ShaderNode" + kind)
        for a, b in props.items():
            setattr(n, a, b)
        for s, x in zip(n.inputs, ins):
            if isinstance(x, bpy.types.NodeSocket):
                self.t.links.new(x, s)
            elif x is not None:
                s.default_value = x
        return n.outputs[out] if n.outputs else None

    def math(self, op, a, b=None):
        return self("Math", a, b, operation=op)

    def value(self, key):
        s = self("Value")
        values.setdefault(key, []).append(s)
        return s

    def attribute(self, name, out="Color"):
        n = self.t.nodes.new("ShaderNodeAttribute")
        n.attribute_name = name
        return n.outputs[out]

    def blend(self, f, a, b):
        n = self.t.nodes.new("ShaderNodeMix")
        n.data_type = "RGBA"
        for s, x in zip((n.inputs[0], n.inputs[6], n.inputs[7]), (f, a, b)):
            if isinstance(x, bpy.types.NodeSocket):
                self.t.links.new(x, s)
            else:
                s.default_value = x
        return n.outputs[2]

    def haze(self, body):
        d = self.t.nodes.new("ShaderNodeCameraData").outputs["View Distance"]
        far = self.math("SUBTRACT", 1., self.math("EXPONENT", self.math("DIVIDE", self.math("MAXIMUM", self.math("SUBTRACT", d, 11000.), 0.), -42000.)))
        air = self("Emission", (*HAZE, 1), .9)
        return self("MixShader", self.math("MULTIPLY", far, self.value("rise")), body, air)

    def end(self, body, blended=False):
        self("OutputMaterial", body)
        self.m.surface_render_method = "BLENDED" if blended else "DITHERED"
        return self.m


def body(n, colour, rough=.8, normal=None):
    p = n.t.nodes.new("ShaderNodeBsdfPrincipled")
    if isinstance(colour, tuple):
        p.inputs["Base Color"].default_value = colour
    else:
        n.t.links.new(colour, p.inputs["Base Color"])
    p.inputs["Roughness"].default_value, p.inputs["Specular IOR Level"].default_value = rough, .2
    if normal:
        n.t.links.new(normal, p.inputs["Normal"])
    return p.outputs[0]


def seabed(name, before=None, after=None, mask=False):
    """Shown where the front `after` has passed and the front `before` has not; a thin light runs on the front."""
    n = Nodes(name)
    flat = n("Emission", n.attribute("Chart"), 1.15)
    lit = body(n, n.attribute("Col"))
    look = n("MixShader", n.value("rise"), flat, lit)
    s = n.attribute("s", "Fac")
    show = 1.
    for key, op in ((after, "LESS_THAN"), (before, "GREATER_THAN")):
        if key:
            front = n.value(key)
            show = n.math("MULTIPLY", show, n.math(op, s, front))
            glow = n.math("LESS_THAN", n.math("ABSOLUTE", n.math("SUBTRACT", s, front)), 14.)
            look = n("MixShader", glow, look, n("Emission", (1., .86, .55, 1), 1.6))
    if mask:  # where the survey has passed: grey, and nothing at all where there is a survey
        front = n.value("survey")
        passed = n.math("LESS_THAN", s, front)
        im = bpy.data.images.new("cover", *mask_px.shape[::-1], float_buffer=True, is_data=True)
        im.pixels.foreach_set(np.repeat(mask_px.astype(np.float32).ravel(), 4))
        covered = n("TexImage", n.attribute("uv", "Vector"), image=im, interpolation="Closest", extension="EXTEND")
        look = n("MixShader", n.math("MULTIPLY", passed, .8), look, body(n, (.10, .13, .16, 1)))
        show = n.math("MULTIPLY", show, n.math("SUBTRACT", 1., n.math("MULTIPLY", passed, covered)))
    return n.end(n("MixShader", show, n("BsdfTransparent"), look))


def emission(name):
    n = Nodes(name)
    c = n.attribute("Col")
    return n.end(n("MixShader", n.attribute("Col", "Alpha"), n("BsdfTransparent"), n("Emission", c, 1.)))


def mesh(me, co, faces, **attrs):
    k = faces.shape[1]
    me.vertices.add(len(co))
    me.vertices.foreach_set("co", co.astype(np.float32).ravel())
    me.loops.add(faces.size)
    me.loops.foreach_set("vertex_index", faces.astype(np.int32).ravel())
    me.polygons.add(len(faces))
    me.polygons.foreach_set("loop_start", np.arange(0, faces.size, k, dtype=np.int32))
    for name, a in attrs.items():
        where = "FACE" if len(a) == len(faces) and len(a) != len(co) else "POINT"
        if a.ndim == 1:
            me.attributes.new(name, "FLOAT", where).data.foreach_set("value", a.astype(np.float32))
        else:
            if a.shape[1] == 3:
                a = np.column_stack([a, np.ones(len(a))])
            me.attributes.new(name, "FLOAT_COLOR", where).data.foreach_set("color", a.astype(np.float32).ravel())
    me.update(calc_edges=True)
    return me


def add(name, co, faces, mat, smooth=False, **attrs):
    me = mesh(bpy.data.meshes.new(name), co, faces, **attrs)
    me.polygons.foreach_set("use_smooth", np.full(len(faces), smooth))
    me.materials.append(mat)
    ob = bpy.data.objects.new(name, me)
    bpy.context.collection.objects.link(ob)
    ob.visible_shadow = False  # nothing throws a shadow, slopes are still shaded
    return ob


def ccw(v, t):
    a, b, c = (v[t[:, i], :2] for i in range(3))
    s = (b[:, 0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (c[:, 0] - a[:, 0])
    t = t.copy()
    t[s < 0] = t[s < 0][:, ::-1]
    return t[np.abs(s) > 1e-6]


def place(p, scale):
    return np.stack([p[..., 0] - CX, p[..., 1] - CY, p[..., 2] * scale], -1)


def along(p):
    return p[..., :2] @ SWEEP


scene = bpy.context.scene
for ob in list(bpy.data.objects):
    bpy.data.objects.remove(ob)
r = scene.render
r.engine, r.resolution_x, r.resolution_y = "BLENDER_EEVEE", 1920, 1080
r.resolution_percentage = int(more[0]) if more else 100
r.threads_mode, r.threads = "FIXED", 3
r.image_settings.file_format, r.image_settings.compression = "PNG", 20
ee = scene.eevee
ee.taa_render_samples = int(more[1]) if len(more) > 1 else 48
ee.use_raytracing, ee.use_shadows = True, False
scene.view_settings.view_transform = "AgX"
scene.view_settings.look = "AgX - Medium High Contrast"
scene.view_settings.exposure = .35

# the bottom
z = D["survey"]
gy, gx = z.shape
cell = ~(np.isnan(z[:-1, :-1]) | np.isnan(z[1:, :-1]) | np.isnan(z[:-1, 1:]) | np.isnan(z[1:, 1:]))
mask_px = cell
beds = []
for name, args in (("naive", dict(before="rebuilt")), ("on", dict(after="rebuilt", mask=True))):
    v, f = D["v_" + name], ccw(D["v_" + name], D["f_" + name])
    mean = D["v_" + name][f, 2].mean(1)
    band = np.array([c for _, c in CHART])[np.searchsorted([a for a, _ in CHART], mean, "right") - 1]
    uv = np.column_stack([v[:, 0] / ((gx - 1) * 10), v[:, 1] / ((gy - 1) * 10), np.zeros(len(v))])
    beds.append(add(name, place(v * [1, 1, -1], SEA), f, seabed(name, **args), bool(os.environ.get("SMOOTH")), Col=deep(v[:, 2]), Chart=band, s=along(v), uv=uv))
j, i = np.nonzero(cell)
a = j * gx + i
q = np.stack([a, a + 1, a + gx + 1, a + gx], 1)
used, q = np.unique(q, return_inverse=True)
p = np.column_stack([used % gx * 10., used // gx * 10., z.ravel()[used]])
beds.append(add("survey", place(p * [1, 1, -1], SEA), q.reshape(-1, 4), seabed("survey", after="survey"), True, Col=deep(p[:, 2]),
                Chart=deep(p[:, 2]), s=along(p)))

# cut of the block at the border of the chart
v, f = D["v_on"], ccw(D["v_on"], D["f_on"])
e = np.concatenate([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]])
_, first, count = np.unique(np.sort(e, 1), axis=0, return_index=True, return_counts=True)
e = e[first[count == 1]]
e = e[v[e, 2].max(1) > .01]
n_ = Nodes("cut")
cut = n_.end(body(n_, (.02, .05, .08, 1)))
low, n = place(np.column_stack([v[:, :2], np.full(len(v), -TOP * 1.1)]), SEA), len(v)
beds.append(add("cut", np.concatenate([place(v * [1, 1, 0], 1), low]), np.stack([e[:, 0], e[:, 0] + n, e[:, 1] + n, e[:, 1]], 1), cut))

# land
n_ = Nodes("land")
grain = n_("TexNoise", n_("NewGeometry"), None, .02, 6., .6)
bump = n_("Bump", .25, 6., None, grain)
lit = body(n_, n_.attribute("Col"), .9, bump)
stuff = n_.end(n_.haze(n_("MixShader", n_.value("rise"), n_("Emission", n_.attribute("Chart"), 1.), lit)))
grounds = []
PAPER = (.05, .075, .10)


def on_chart(x, y):
    w = D["whole"]
    a, b = w[:-1], w[1:]
    side = (b[:, 0] - a[:, 0]) * (y[:, None] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (x[:, None] - a[:, 0])
    return (side >= -1).all(1) | (side <= 1).all(1)


for i in range(3):
    x, y, h, slope, hollow = D[f"land{i}"].astype(float).T
    mix = lambda a, b, w: np.array(a) * (1 - w[:, None]) + np.array(b) * w[:, None]
    c = mix((.045, .085, .040), (.095, .125, .055), ease(h, 60, 500))
    c = c * (1 - ease(slope, .55, .95)[:, None]) + np.array((.15, .14, .125)) * ease(slope, .55, .95)[:, None]
    c = c * (1 - ease(h, 550, 850)[:, None]) + np.array((.17, .155, .135)) * ease(h, 550, 850)[:, None]
    snow = ease(h, 900, 1350) * (1 - .75 * ease(slope, .8, 1.3))
    c = c * (1 - snow[:, None]) + np.array((.74, .78, .83)) * snow[:, None]
    beach = (1 - ease(h, 1.5, 4.5)) * (1 - ease(slope, .1, .3))
    c = c * (1 - beach[:, None]) + np.array((.30, .27, .20)) * beach[:, None]
    c = c * np.clip(1 + hollow / 45, .55, 1.35)[:, None]
    t = ccw(D[f"land{i}"], D[f"land_f{i}"])
    grounds.append(add(f"land{i}", place(np.column_stack([x, y, h - 4 * i]), LAND), t, stuff, True, Col=np.clip(c, 0, .9),
                       Chart=np.where(on_chart(x, y)[:, None], (.72, .62, .40), PAPER)))

# water: clear over the chart, closed outside it, where nothing is known here
for name, tint in (("water", (.80, .93, .97, 1)), ("ocean", None)):
    n_ = Nodes(name)
    where = n_("NewGeometry")
    wave = n_("TexNoise", where, None, .012, 5., .62)
    b = n_.t.nodes.new("ShaderNodeBump")
    b.inputs["Strength"].default_value, b.inputs["Distance"].default_value = .22, 9.
    n_.t.links.new(wave, b.inputs["Height"])
    fres = n_.t.nodes.new("ShaderNodeFresnel")
    fres.inputs["IOR"].default_value = 1.5  # a little more than water, so that the surface is seen
    n_.t.links.new(b.outputs[0], fres.inputs["Normal"])
    gloss = n_.t.nodes.new("ShaderNodeBsdfAnisotropic")
    gloss.inputs["Roughness"].default_value = .10
    n_.t.links.new(b.outputs[0], gloss.inputs["Normal"])
    if tint:
        under = n_("BsdfTransparent", tint)
        wet = n_("MixShader", fres.outputs[0], under, gloss.outputs[0])
        water = add(name, place(D["v_on"] * [1, 1, 0], 1), ccw(v, D["f_on"][v[D["f_on"], 2].max(1) > .01]),
                    n_.end(n_("MixShader", n_.value("rise"), n_("BsdfTransparent"), wet), True))
    else:
        dark = body(n_, (.012, .060, .095, 1))
        wet = n_("MixShader", fres.outputs[0], dark, gloss.outputs[0])
        paper = n_("Emission", (*PAPER, 1), 1.)
        p = np.concatenate([D["ocean"], np.zeros(D["ocean"].shape[:2] + (1,))], -1).reshape(-1, 3)
        add(name, place(p, 1), ccw(p, np.arange(len(p)).reshape(-1, 3)), n_.end(n_.haze(n_("MixShader", n_.value("rise"), paper, wet))))

sun = bpy.data.lights.new("sun", "SUN")
sun.energy, sun.angle, sun.color = 5.4, math.radians(1.5), (1.0, .90, .76)
sun_ob = bpy.data.objects.new("sun", sun)
sa, sh = math.radians(292), math.radians(30)
sun_ob.rotation_euler = Vector((math.sin(sa) * math.cos(sh), math.cos(sa) * math.cos(sh), math.sin(sh))).to_track_quat("Z", "Y").to_euler()
bpy.context.collection.objects.link(sun_ob)
world = bpy.data.worlds.new("w")
scene.world = world
world.use_nodes = True
wt = world.node_tree
wt.nodes.clear()
geo, sep, ramp, bg, end = (wt.nodes.new("ShaderNode" + k) for k in ("TexCoord", "SeparateXYZ", "ValToRGB", "Background", "OutputWorld"))
wt.links.new(geo.outputs["Generated"], sep.inputs[0])
wt.links.new(sep.outputs[2], ramp.inputs[0])
ramp.color_ramp.elements[0].color, ramp.color_ramp.elements[1].color = (*SKY_LOW, 1), (*SKY_HIGH, 1)
ramp.color_ramp.elements[1].position = .45
wt.links.new(ramp.outputs[0], bg.inputs[0]), wt.links.new(bg.outputs[0], end.inputs[0])
bg.inputs[1].default_value = .75

cam = bpy.data.cameras.new("cam")
cam.angle, cam.clip_start, cam.clip_end = math.radians(38), 50, 2e5
cam_ob = bpy.data.objects.new("cam", cam)
bpy.context.collection.objects.link(cam_ob)
scene.camera = cam_ob
PIXEL = 2 * math.tan(cam.angle / 2) / 1920

inks = bpy.data.objects.new("inks", bpy.data.meshes.new("inks"))
ink = emission("inks")
bpy.context.collection.objects.link(inks)
inks.visible_shadow = inks.visible_glossy = inks.visible_diffuse = False


def ribbon(seg, px, eye, lift):
    ray = eye - seg
    dist = np.linalg.norm(ray, axis=2, keepdims=True)
    seg = seg + ray * lift
    side = np.cross(seg[:, 1] - seg[:, 0], ray.mean(1))
    side /= np.maximum(np.linalg.norm(side, axis=1, keepdims=True), 1e-9)
    h = px * .5 * PIXEL * dist * side[:, None]
    return np.stack([seg[:, 0] - h[:, 0], seg[:, 1] - h[:, 1], seg[:, 1] + h[:, 1], seg[:, 0] + h[:, 0]], 1)


def isobath(level):
    v, f = D["v_on"], D["f_on"]
    z = v[f, 2] - level + 1e-7
    out = []
    for i in range(3):
        j, k = (i + 1) % 3, (i + 2) % 3
        on = ((z[:, i] > 0) != (z[:, j] > 0)) & ((z[:, i] > 0) != (z[:, k] > 0))
        a, b, c = (v[f[on, q], :2] for q in (i, j, k))
        za, zb, zc = (z[on, q][:, None] for q in (i, j, k))
        out.append(np.stack([a + (b - a) * za / (za - zb), a + (c - a) * za / (za - zc)], 1))
    p = np.concatenate(out)
    return np.concatenate([p, np.full(p.shape[:2] + (1,), -level)], -1)


def drape(p):
    """Depth of the product under points of a line."""
    v, f = D["v_on"], ccw(D["v_on"], D["f_on"])
    a, b, c = (v[f[:, i]] for i in range(3))
    det = (b[:, 0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (c[:, 0] - a[:, 0])
    out = []
    for x, y in p:
        s = ((x - a[:, 0]) * (c[:, 1] - a[:, 1]) - (y - a[:, 1]) * (c[:, 0] - a[:, 0])) / det
        t = ((b[:, 0] - a[:, 0]) * (y - a[:, 1]) - (b[:, 1] - a[:, 1]) * (x - a[:, 0])) / det
        k = int(np.argmax(np.minimum(np.minimum(s, t), 1 - s - t)))
        out.append(a[k, 2] + s[k] * (b[k, 2] - a[k, 2]) + t[k] * (c[k, 2] - a[k, 2]))
    return np.array(out)


ISO = [(lv, isobath(lv)) for lv in range(10, 150, 10)]
q = D["main0"]
q = np.concatenate([np.linspace(a, b, max(2, int(np.hypot(*(b - a)) / 12)), endpoint=False) for a, b in zip(q, q[1:])] + [q[-1:]])
q = np.column_stack([q, -drape(q)])
LINE = np.stack([q[:-1], q[1:]], 1)
EDGE = {k: D["v_" + k][D["e_" + k]] * [1, 1, -1] for k in ("naive", "on")}
SHORE = np.concatenate([D["shore"], np.zeros((len(D["shore"]), 2, 1))], -1)
FLAT_ISO = np.concatenate([D["iso"], np.zeros((len(D["iso"]), 2, 1))], -1)
GLYPH = {}
for text in {f"{x:g}" for x in D["snd"][:, 2]}:
    cu = bpy.data.curves.new("t", "FONT")
    cu.body, cu.align_x, cu.align_y, cu.resolution_u = text, "CENTER", "CENTER", 2
    ob = bpy.data.objects.new("t", cu)
    scene.collection.objects.link(ob)
    bpy.context.view_layer.update()
    me = ob.to_mesh()
    me.calc_loop_triangles()
    GLYPH[text] = np.array([v.co[:] for v in me.vertices])[np.array([t.vertices[:] for t in me.loop_triangles])]
    bpy.data.objects.remove(ob)


def frame(t):
    s = state(t)
    eye, rot = camera(t)
    cam_ob.matrix_world = Matrix.Translation(eye) @ rot.to_4x4()
    eye = np.array(eye)
    for key, sockets in values.items():
        for x in sockets:
            x.default_value = float(s[key])
    rise = max(s["rise"], 1e-4)
    for ob in beds + grounds:
        ob.scale.z = rise
    for i, ob in enumerate(grounds):  # still flat: land over the sheet, not in it
        ob.location.z = (12 - 4 * i) * (1 - rise)
    # where the two surfaces are the same, one must lie under the other for the renderer: a metre of depth, in the wipe only
    beds[1].location.z = -SEA if s["rebuilt"] < S1 else 0
    water.hide_render = bool(s["rise"] == 0)
    beds[3].hide_render = bool(s["rise"] == 0)
    beds[0].hide_render, beds[1].hide_render, beds[2].hide_render = map(bool, (s["rebuilt"] >= S1, s["rebuilt"] < S0, s["survey"] < S0))
    quads, paints = [], []

    def draw(seg, px, rgb, alpha, lift=.004, scale=SEA):
        if len(seg) and np.max(alpha) > .01:
            quads.append(ribbon(place(seg, scale * rise), px, eye, lift))
            paints.append(np.column_stack([np.broadcast_to(rgb, (len(seg), 3)), np.broadcast_to(alpha, len(seg))]))

    keep = lambda seg, a, b: seg[(along(seg.mean(1)) > a) & (along(seg.mean(1)) < b)]
    flat = 1 - s["rise"]
    draw(FLAT_ISO, 1.3, (.10, .22, .34), .9 * flat)
    draw(SHORE, 1.4 + flat, np.array((.75, .72, .60)) * (1 - flat) + np.array((.03, .04, .05)) * flat, .75 + .25 * flat, .002)
    draw(keep(EDGE["naive"], s["rebuilt"], 1e9), .9, (.80, .92, .95), .30 * s["edges"], .003)
    draw(keep(EDGE["on"], -1e9, s["rebuilt"]), .8, (.80, .92, .95), .22 * s["edges"], .003)
    for lv, seg in ISO:
        big = lv % 50 == 0
        draw(keep(seg, s["survey"], 1e9), 2.0 if big else 1.1, (.80, .93, .95) if big else (.42, .68, .74), s["iso"] * (.95 if big else .75))
    if s["line_on"] > 0:
        draw(LINE[::-1][:int(len(LINE) * ease(t, 24.2, 28.0))], 5., (1., .22, .0), s["line_on"], .006)
    if s["digits"] > 0:
        for x, y, d in D["snd"]:
            g = GLYPH[f"{d:g}"] * 118 + [x - CX, y - CY, 25]
            g = np.concatenate([g, g[:, 2:]], 1)
            quads.append(g)
            paints.append(np.column_stack([np.tile((.02, .05, .10), (len(g), 1)), np.full(len(g), s["digits"])]))
    quads, paints = np.concatenate(quads), np.concatenate(paints)
    old = inks.data
    inks.data = mesh(bpy.data.meshes.new("inks"), quads.reshape(-1, 3), np.arange(4 * len(quads)).reshape(-1, 4), Col=paints)
    inks.data.materials.append(ink)
    bpy.data.meshes.remove(old)


os.makedirs(outdir, exist_ok=True)
if ":" in times:
    a, b, n = times.split(":")
    todo = np.linspace(float(a), float(b), int(n))
else:
    todo = np.array(times.split(","), float)
for i, t in enumerate(todo):
    r.filepath = os.path.join(outdir, f"{i:04d}.png")
    if os.path.exists(r.filepath):
        continue
    t0 = time.time()
    frame(t)
    t1 = time.time()
    bpy.ops.render.render(write_still=True)
    print(f"FRAME {i} t {t:.2f} build {t1 - t0:.1f} s, render {time.time() - t1:.1f} s", flush=True)
