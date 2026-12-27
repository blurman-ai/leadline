"""Frames of the Lituya Bay film in Blender (EEVEE). Reads the .npz of film_prep.py and of film_forms.py.

One clock for stills and film: a still is a frame of the film. Chosen by hand: camera, light, colours (land: by height
and slope), order of appearance, the two vertical scales. Depths, forms and confidence are the program's or the chart's.
OUTDIR/labels.json tells captions.py where the pins of the forms are on the screen.

usage: blender -b -P film.py -- SCENE.npz FORMS.npz OUTDIR TIMES [PERCENT] [SAMPLES]
       TIMES is t0:t1:n (n frames spread evenly) or a list of seconds 3,10.5; files are named by number
"""
import json
import math
import os
import sys
import time

import bpy
import numpy as np
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Matrix, Vector

path, forms, outdir, times, *more = sys.argv[sys.argv.index("--") + 1:]
D, F = np.load(path), np.load(forms)
SEA, LAND = 7.0, 2.0  # vertical scales
CX, CY, TOP = 4800., 6000., 150.
SWEEP = np.array([.94, .34])  # way of the wipes over the chart
S0, S1 = 1800., 11000.  # where a wipe begins and ends along it

# time, look-at x, y, depth on screen, distance, heading, elevation above the horizon
CAMERA = np.array([
    [0.0, 3300, 4100, 0, 23800, 0, 89],
    [7.8, 3350, 4150, 0, 23000, 0, 87],
    [11.5, 5000, 6400, 30, 11500, 14, 50],
    [15.5, 5000, 6500, 30, 10800, 18, 46],
    [19.5, 6300, 6700, 40, 10200, 4, 52],
    [22.5, 6300, 6700, 40, 9900, 1, 52],
    [26.0, 4950, 6400, 30, 10900, 14, 50],
    [31.0, 5350, 6600, 60, 10300, 31, 32],
    [41.0, 5350, 6600, 60, 9900, 27, 34],
    [48.0, 5850, 6900, 50, 10900, 43, 24],
    [53.0, 4300, 6250, 60, 8200, 9, 42],
    [60.0, 5000, 6450, 60, 10300, 16, 46],
    [68.0, 5000, 6450, 60, 10300, 20, 44],
    [78.0, 6300, 7600, 0, 14500, 49, 15]])


def ease(t, a, b):
    x = np.clip((t - a) / (b - a), 0, 1)
    return x * x * (3 - 2 * x)


def state(t):
    """What is on the screen at a time."""
    wipe = lambda a, b: S0 + (S1 - S0) * np.clip((t - a) / (b - a), 0, 1) if t > a else -1e5
    return dict(
        rise=ease(t, 8, 11.5),  # the flat chart goes down to its depths, the land up to its heights
        points=ease(t, .4, 2.8) * 1.02,  # what the chart gives comes from left to right: soundings, then its isobaths
        lines=ease(t, 3.0, 5.6) * 1.02,
        digits=1 - ease(t, 28, 29.5),
        channel=ease(t, 11, 12.5) * (1 - ease(t, 28, 29.5)) * (1 - .75 * ease(t, 16, 17.5) * (1 - ease(t, 23, 24.5))),
        course=ease(t, 11.2, 13.5),
        bank=ease(t, 17, 18.2) * (1 - ease(t, 28, 29.5)),
        pit=ease(t, 19.5, 20.7) * (1 - ease(t, 28, 29.5)),
        real=ease(t, 28, 30),  # from the coloured sheet of the chart to a lit bottom under water
        edges=ease(t, 28.5, 29.5) * (1 - ease(t, 40.5, 42.5)),
        rebuilt=wipe(30.5, 40),
        iso=ease(t, 42, 45),
        conf=wipe(58, 64) if t < 69 else S1 - (S1 - S0 + 100) * ease(t, 69, 73))  # and back to blue for the end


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
CHART = [(-9, (.034, .090, .132))]  # bright, plain chart water
SOUNDING, ISOBATH = (1.25, .72, -.42), (.95, -.08, .20)  # charted data, the same in every scene; below 0: the film curve of the renderer washes bright colours out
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


PAINT = dict(channel=(.02, .30, .80), bank=(1., .50, .04), pit=(.05, .62, .50))
SURE = [(0, (.16, .22, .32)), (1 / 3, (.50, .48, .38)), (2 / 3, (.76, .62, .26)), (1, (.04, .66, .34))]


def seabed(name, before=None, after=None):
    """Shown where the front `after` has passed and the front `before` has not; a thin light runs on the front."""
    n = Nodes(name)
    paper, col = n.attribute("Chart"), n.attribute("Col")
    s = n.attribute("s", "Fac")
    if before:  # the sheet of the chart, with the forms painted on it
        for key, colour in PAINT.items():
            paper = n.blend(n.math("MULTIPLY", n.attribute("is_" + key, "Fac"), n.value(key)), paper, (*colour, 1))
    else:
        col = n.blend(n.math("LESS_THAN", s, n.value("conf")), col, n.attribute("Sure"))
    sheet = n("MixShader", n.math("MULTIPLY", n.value("rise"), .5), n("Emission", paper, 1.15), body(n, paper))
    lit = body(n, col)
    if not before:  # confidence is read by its colour: a third of it does not depend on the light
        lit = n("MixShader", n.math("MULTIPLY", n.math("LESS_THAN", s, n.value("conf")), .35), lit, n("Emission", col, 1.))
    look = n("MixShader", n.value("real"), sheet, lit)
    show = 1.
    for key, op in ((after, "LESS_THAN"), (before, "GREATER_THAN"), (None if before else "conf", None)):
        if key:
            front = n.value(key)
            if op:
                show = n.math("MULTIPLY", show, n.math(op, s, front))
            glow = n.math("LESS_THAN", n.math("ABSOLUTE", n.math("SUBTRACT", s, front)), 14.)
            look = n("MixShader", glow, look, n("Emission", (1., .86, .55, 1), 1.6))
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


def turned(v, t):
    """The same triangles in the same order, all counter-clockwise."""
    a, b, c = (v[t[:, i], :2] for i in range(3))
    s = (b[:, 0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (c[:, 0] - a[:, 0])
    return np.where(s[:, None] < 0, t[:, ::-1], t)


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
beds = []
for name, args in (("naive", dict(before="rebuilt")), ("on", dict(after="rebuilt"))):
    v, f = D["v_" + name], turned(D["v_" + name], D["f_" + name])
    mean = v[f, 2].mean(1)
    if name == "naive":
        more_ = {"is_" + key: F["tint"][:, i] for i, key in enumerate(PAINT)}
    else:
        more_ = dict(Sure=np.stack([np.interp(F["conf"], [a for a, _ in SURE], [c[i] for _, c in SURE]) for i in range(3)], -1))
    band = np.array([c for _, c in CHART])[np.searchsorted([a for a, _ in CHART], mean, "right") - 1]
    beds.append(add(name, place(v * [1, 1, -1], SEA), f, seabed(name, **args), name == "naive" or bool(os.environ.get("SMOOTH")), Col=deep(v[:, 2]),
                    Chart=band, s=along(v), **more_))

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
PAPER = (.008, .012, .017)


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
                       Chart=np.where(on_chart(x, y)[:, None], (.045, .046, .038), PAPER)))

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
                    n_.end(n_("MixShader", n_.value("real"), n_("BsdfTransparent"), wet), True))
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
    """Depth of the sheet of the chart under points of a line."""
    v, f = D["v_naive"], ccw(D["v_naive"], D["f_naive"])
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


def course(weak):
    """The lines of the channels on the sheet, in pieces of 12 m."""
    out = []
    for x0, y0, x1, y1, w in F["path"]:
        if w == weak:
            u = np.linspace(0, 1, max(2, int(math.hypot(x1 - x0, y1 - y0) / 12)))[:, None]
            q = np.array([x0, y0]) * (1 - u) + np.array([x1, y1]) * u
            out.append(np.stack([q[:-1], q[1:]], 1))
    q = np.concatenate(out)
    z = -drape(q.reshape(-1, 2)).reshape(-1, 2, 1)
    return np.concatenate([q, z], -1)


COURSE = {w: course(w) for w in (0, 1)}
PIN = 32.  # metres of depth scale over the water
EDGE = {k: D["edge_" + k] * [1, 1, -1] for k in ("naive", "on")}
SHORE = np.concatenate([D["shore"], np.zeros((len(D["shore"]), 2, 1))], -1)
CHARTED = np.concatenate([D["iso"], -drape(D["iso"].reshape(-1, 2)).reshape(-1, 2, 1)], -1)
LEVEL = D["contours"][np.abs(-CHARTED[:, 0, 2:] - D["contours"]).argmin(1)]
PX_TEXT, X_END = 21., D["v_on"][:, 0].max()
GLYPH = {}
for text in {f"{x:g}" for x in [*D["snd"][:, 2], *D["contours"]]}:
    cu = bpy.data.curves.new("t", "FONT")
    cu.body, cu.align_x, cu.align_y, cu.resolution_u = text, "CENTER", "CENTER", 2
    ob = bpy.data.objects.new("t", cu)
    scene.collection.objects.link(ob)
    bpy.context.view_layer.update()
    me = ob.to_mesh()
    me.calc_loop_triangles()
    GLYPH[text] = np.array([v.co[:] for v in me.vertices])[np.array([t.vertices[:] for t in me.loop_triangles])]
    bpy.data.objects.remove(ob)


def view(t):
    """Eye, axes of the camera and rise at a time."""
    eye, rot = camera(t)
    return np.array(eye), np.array(rot), max(state(t)["rise"], 1e-4)


def pixels(p, v):
    q = (p - v[0]) @ v[1]
    return np.stack([960 - q[..., 0] / q[..., 2] / PIXEL, 540 + q[..., 1] / q[..., 2] / PIXEL], -1)


def chains():
    """The charted isobaths as polylines: the segments joined at their ends."""
    key = lambda p: (round(p[0], 2), round(p[1], 2))
    out = []
    for lv in D["contours"]:
        at, segs = {}, CHARTED[LEVEL == lv][:, :, :2]
        for i, g in enumerate(segs):
            for p in g:
                at.setdefault(key(p), []).append(i)
        left = set(range(len(segs)))
        while left:
            i = min(left)
            left.remove(i)
            line = [segs[i][0], segs[i][1]]
            for _ in range(2):
                while True:
                    j = next((j for j in at[key(line[-1])] if j in left), None)
                    if j is None:
                        break
                    left.remove(j)
                    line.append(segs[j][1] if key(segs[j][0]) == key(line[-1]) else segs[j][0])
                line.reverse()
            out.append((lv, np.array(line)))
    return out


def boxes(at, shift, size, v):
    """Screen rectangle of a text of `size` (em) put `shift` (em) beside the places, lying on the chart."""
    w = place(at, SEA * v[2])
    em = PX_TEXT * PIXEL * np.linalg.norm(v[0] - w, axis=-1)[:, None, None]
    c = np.array([[-1, -1], [1, -1], [1, 1], [-1, 1]]) * .5
    q = np.repeat(w[:, None], 4, 1)
    q[..., :2] += (shift[:, None] + c * size[:, None]) * em
    q = pixels(q, v)
    return np.concatenate([q.min(1) - 2, q.max(1) + 2], -1)


def lettering():
    """Which soundings get a number, and where: the shallowest first, then what fits; no number on another one, on a
    point or on an isobath. The first set holds in all views of scene 2, the second adds to it in scene 1."""
    snd = D["snd"] * [1, 1, -1]
    views = [view(t) for t in (6.5, 10.8, 13, 15.5, 19.5, 22.5, 26, 28)]
    size = np.array([[np.ptp(GLYPH[f"{d:g}"][..., 0]), .75] for d in D["snd"][:, 2]])
    lines, taken = [], [[] for _ in views]
    for lv, c in CHAINS:  # the depth on the line, every 9 km, where it runs straightest
        long = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(c, axis=0).T))])
        if long[-1] < 1300:
            continue
        for k in range(max(1, int(long[-1] / 9000))):
            n = max(1, int(long[-1] / 9000))
            best = None
            for m in np.linspace((k + .15) / n, (k + .85) / n, 25) * long[-1]:
                a, o, b = (np.array([np.interp(m + h, long, c[:, i]) for i in (0, 1)]) for h in (-170, 0, 170))
                chord = np.hypot(*(b - a))
                box = [boxes(np.array([[*o, -lv]]), np.zeros((1, 2)), np.array([[1.9, 1.5]]), v)[0] for v in views[:1]][0]
                clash = any(box[0] < q[2] and q[0] < box[2] and box[1] < q[3] and q[1] < box[3] for q in taken[0])
                if not clash and (best is None or chord > best[0]):
                    best = chord, o, math.atan2(*(b - a)[::-1])
            if best:
                turn = (best[2] + math.pi / 2) % math.pi - math.pi / 2
                lines.append((lv, *best[1], turn))
                for i, v in enumerate(views):
                    taken[i].append(boxes(np.array([[*best[1], -lv]]), np.zeros((1, 2)), np.array([[1.9, 1.5]]), v)[0])
    dots = [pixels(place(snd, SEA * v[2]), v) for v in views]
    w = size[:, 0] / 2 + .32
    sides = [np.column_stack([w, 0 * w]), np.column_stack([-w, 0 * w]), np.column_stack([0 * w, 0 * w + .72]), np.column_stack([0 * w, 0 * w - .72])]
    rect = [[boxes(snd, sh, size, v) for v in views] for sh in sides]
    ink = pixels(place(np.concatenate([CHARTED[:, 0] * (1 - q) + CHARTED[:, 1] * q for q in np.linspace(0, 1, 9)]), SEA * views[0][2]), views[0])
    crossed = [[((ink[:, 0] > b[0]) & (ink[:, 0] < b[2]) & (ink[:, 1] > b[1]) & (ink[:, 1] < b[3])).any() for b in rect[side][0]] for side in range(4)]
    chosen = {}
    for part in (range(len(views)), range(1)):
        for i in np.argsort(D["snd"][:, 2], kind="stable"):
            if i in chosen:
                continue
            for side in range(4):
                free = not crossed[side][i]
                for q in part:
                    b, t = rect[side][q][i], np.array(taken[q])
                    d = dots[q]
                    on = (d[:, 0] > b[0] - 2) & (d[:, 0] < b[2] + 2) & (d[:, 1] > b[1] - 2) & (d[:, 1] < b[3] + 2)
                    on[i] = False
                    if on.any() or ((t[:, 0] < b[2]) & (t[:, 2] > b[0]) & (t[:, 1] < b[3]) & (t[:, 3] > b[1])).any():
                        free = False
                        break
                if free:
                    chosen[i] = (sides[side][i], len(part) > 1)
                    for q in range(len(views)):
                        if q in part:
                            taken[q].append(rect[side][q][i])
                    break
    return lines, chosen


CHAINS = chains()
NAMES, NUMBERS = lettering()
# the line leaves room for its depth
ROOM = np.zeros(len(CHARTED), bool)
for lv, x, y, _ in NAMES:
    ROOM |= (LEVEL == lv) & (np.hypot(*(CHARTED[:, :, :2].mean(1) - [x, y]).T) < 200)
print("CHARTED soundings", len(D["snd"]), "numbers scene 1", len(NUMBERS), "scene 2", sum(k for _, k in NUMBERS.values()), "isobath levels", len(D["contours"]), "lines", len(CHAINS), "depths on lines", len(NAMES), flush=True)
DISK = np.array([[math.cos(a), math.sin(a)] for a in np.arange(12) * math.pi / 6])[[[0, 1, 2, 3], [0, 3, 4, 11], [4, 5, 10, 11], [5, 6, 9, 10], [6, 7, 8, 9]]]


def frame(t):
    s = state(t)
    eye, rot = camera(t)
    cam_ob.matrix_world = Matrix.Translation(eye) @ rot.to_4x4()
    bpy.context.view_layer.update()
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
    water.hide_render = bool(s["real"] == 0)
    beds[2].hide_render = bool(s["rise"] == 0)
    beds[0].hide_render, beds[1].hide_render = map(bool, (s["rebuilt"] >= S1, s["rebuilt"] < S0))
    quads, paints = [], []

    def draw(seg, px, rgb, alpha, lift=.004, scale=SEA):
        if len(seg) and np.max(alpha) > .01:
            quads.append(ribbon(place(seg, scale * rise), px, eye, lift))
            paints.append(np.column_stack([np.broadcast_to(rgb, (len(seg), 3)), np.broadcast_to(alpha, len(seg))]))

    keep = lambda seg, a, b: seg[(along(seg.mean(1)) > a) & (along(seg.mean(1)) < b)]
    flat = 1 - s["rise"]
    thin = s["rise"]
    here = CHARTED[:, 0, 0] < s["lines"] * X_END
    names = max(0, 1 - 2 * thin)
    draw(CHARTED[here & ~ROOM], 3. - 1. * thin, ISOBATH, 1., .005)
    draw(CHARTED[here & ROOM], 3. - 1. * thin, ISOBATH, 1 - names, .005)
    draw(SHORE, 1.4 + flat, np.array((.75, .72, .60)) * (1 - flat) + np.array((.16, .17, .16)) * flat, .75 - .15 * flat, .002)
    draw(keep(EDGE["naive"], s["rebuilt"], 1e9), .9, (.80, .92, .95), .30 * s["edges"], .003)
    draw(keep(EDGE["on"], -1e9, s["rebuilt"]), .8, (.80, .92, .95), .22 * s["edges"], .003)
    for lv, seg in ISO:
        big = lv % 50 == 0
        draw(seg, 1.3 if big else .9, (.62, .78, .82), s["iso"] * (.75 if big else .5))
    if s["channel"] > .01:
        line = COURSE[0]
        draw(line[: int(len(line) * s["course"])], 5.5, (.92, .98, 1.), s["channel"], .006)
        line = COURSE[1]
        gap = np.arange(len(line)) % 10 < 6  # dashes of 72 m
        draw(line[gap], 2.8, (.92, .98, 1.), s["channel"] * s["course"], .006)
    labels = []
    for i, (x, y, z, pit, weak) in enumerate(F["spots"]):
        on, rgb = (s["pit"], (.10, .90, .70)) if pit else (s["bank"], (1.0, .42, .04))
        if on < .01:
            continue
        ring = F["ring"][F["owner"] == i]
        u, top = np.linspace(0, 1, 25), PIN * (.4 if weak else 1)
        pin = np.column_stack([np.full(25, x), np.full(25, y), -z + (z + top) * u])
        pin = np.stack([pin[:-1], pin[1:]], 1)
        if weak:
            long = np.repeat(ring, 4, 0)
            u = np.tile(np.arange(4) / 4, len(ring))[:, None]
            a, b = long[:, 0], long[:, 1]
            ring = np.stack([a + (b - a) * u, a + (b - a) * (u + .25)], 1)[::2]
            pin = pin[::2]
        draw(ring, 2. if weak else 4.5, rgb, on, .006)
        draw(pin, 1.6 if weak else 3.2, rgb, on, .0)
        head = Vector((x - CX, y - CY, top * SEA * rise))
        way = head - Vector(eye)
        hit = scene.ray_cast(bpy.context.evaluated_depsgraph_get(), Vector(eye), way.normalized(), distance=way.length)
        uv = world_to_camera_view(scene, cam_ob, head)
        if 0 < uv.x < 1 and 0 < uv.y < 1 and not (hit[0] and hit[4].name.startswith("land")):
            labels.append([uv.x, 1 - uv.y, "Pit" if pit else "Bank", bool(weak), float(on)])
    line = COURSE[0]
    if s["channel"] > .5 and s["course"] == 1:
        x, y, z = line[len(line) // 4, 0]
        uv = world_to_camera_view(scene, cam_ob, Vector((x - CX, y - CY, z * SEA * rise)))
        labels.append([uv.x, 1 - uv.y, "Channel", False, float(s["channel"])])
    pts = place(D["snd"] * [1, 1, -1], SEA * rise)
    pts = pts[D["snd"][:, 0] < s["points"] * X_END]
    if len(pts):
        far = np.linalg.norm(eye - pts, axis=1)[:, None, None, None]
        axes = np.array(rot)[:, :2]
        q = (pts + (eye - pts) * .008)[:, None, None] + (DISK @ axes.T)[None] * far * PIXEL * (4.6 - 1.7 * thin)
        quads.append(q.reshape(-1, 4, 3))
        paints.append(np.tile((*SOUNDING, 1.), (len(quads[-1]), 1)))

    def write(text, at, shift, turn, rgb, alpha):
        g = GLYPH[text][..., :2]
        g = np.stack([g[..., 0] * math.cos(turn) - g[..., 1] * math.sin(turn), g[..., 0] * math.sin(turn) + g[..., 1] * math.cos(turn)], -1)
        w = place(np.array(at), SEA * rise)
        w = np.concatenate([w[:2] + (g + shift) * PX_TEXT * PIXEL * np.linalg.norm(eye - w), np.full((*g.shape[:2], 1), w[2])], -1)
        w = w + (eye - w) * .012
        quads.append(np.concatenate([w, w[:, 2:]], 1))
        paints.append(np.tile((*rgb, alpha), (len(g), 1)))

    for i, (shift, stays) in NUMBERS.items():
        x, y, d = D["snd"][i]
        on = s["digits"] * (1 if stays else max(0, 1 - 4 * thin))
        if on > .01 and x < s["points"] * X_END:
            write(f"{d:g}", (x, y, -d), shift, 0, (1., .74, .20), on)
    if names > .01:
        for lv, x, y, turn in NAMES:
            if x < s["lines"] * X_END:
                write(f"{lv:g}", (x, y, -lv), 0, turn, (1., .16, .36), names)
    quads, paints = np.concatenate(quads), np.concatenate(paints)
    old = inks.data
    inks.data = mesh(bpy.data.meshes.new("inks"), quads.reshape(-1, 3), np.arange(4 * len(quads)).reshape(-1, 4), Col=paints)
    inks.data.materials.append(ink)
    bpy.data.meshes.remove(old)
    return labels


os.makedirs(outdir, exist_ok=True)
if ":" in times:
    a, b, n = times.split(":")
    todo = np.linspace(float(a), float(b), int(n))
else:
    todo = np.array(times.split(","), float)
labels = dict(counts=dict(soundings=len(D["snd"]), levels=len(D["contours"]), lines=len(CHAINS)))
for i, t in enumerate(todo):
    r.filepath = os.path.join(outdir, f"{i:04d}.png")
    if os.path.exists(r.filepath):
        continue
    t0 = time.time()
    labels[i] = frame(t)
    json.dump(labels, open(os.path.join(outdir, "labels.json"), "w"))
    t1 = time.time()
    bpy.ops.render.render(write_still=True)
    print(f"FRAME {i} t {t:.2f} build {t1 - t0:.1f} s, render {time.time() - t1:.1f} s", flush=True)
