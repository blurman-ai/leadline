"""Render Must-Have Demo 1: Membrane ('rubber sheet', Laplacian) vs Thin-Plate ('metal plate',
Leadline tensioned biharmonic) on the exact same Lituya Bay TIN and pinned chart points.

Usage:
    PATH=/usr/bin:/bin blender -b -P tools/demo/render_demo_membrane_vs_plate.py -- \
        SCENE.npz MEMBRANE_VS_PLATE.npz OUTDIR
"""
import math
import os
import sys
import time

import bpy
import numpy as np
from mathutils import Matrix, Vector

scene_path, mv_path, outdir = sys.argv[sys.argv.index("--") + 1:]
D = np.load(scene_path)
M = np.load(mv_path)

SEA, LAND = 7.0, 2.0
CX, CY, TOP = 4800.0, 6000.0, 150.0
SWEEP = np.array([0.92, 0.39])
SWEEP /= np.linalg.norm(SWEEP)
CUT_S = 7000.0

BAND_LEVELS = [0.0, 5.4, 9.1, 18.2, 36.5, 54.8, 73.1, 100.0, 200.0]
BAND_COLORS = [
    (0.56, 0.72, 0.68),
    (0.38, 0.63, 0.68),
    (0.24, 0.52, 0.64),
    (0.14, 0.40, 0.56),
    (0.08, 0.30, 0.48),
    (0.045, 0.21, 0.39),
    (0.025, 0.14, 0.30),
    (0.016, 0.085, 0.21),
]
ISO_RGB = (0.86, 0.94, 1.0)
SOUNDING_RGB = (1.35, 0.85, 0.15)
SKY_LOW, SKY_HIGH, HAZE = (0.62, 0.71, 0.79), (0.11, 0.23, 0.42), (0.50, 0.62, 0.72)


def ease(x, a, b):
    u = np.clip((x - a) / (b - a), 0.0, 1.0)
    return u * u * (3.0 - 2.0 * u)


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
        far = self.math(
            "SUBTRACT", 1.0,
            self.math("EXPONENT", self.math("DIVIDE", self.math("MAXIMUM", self.math("SUBTRACT", d, 11500.0), 0.0), -42000.0)),
        )
        return self("MixShader", self.math("MULTIPLY", far, 0.85), body, self("Emission", (*HAZE, 1.0), 0.85))

    def end(self, body, blended=False):
        self("OutputMaterial", body)
        self.m.surface_render_method = "BLENDED" if blended else "DITHERED"
        return self.m


def principled(n, col, rough=0.72, spec=0.26, normal=None):
    p = n.t.nodes.new("ShaderNodeBsdfPrincipled")
    if isinstance(col, tuple):
        p.inputs["Base Color"].default_value = col
    else:
        n.t.links.new(col, p.inputs["Base Color"])
    p.inputs["Roughness"].default_value = rough
    p.inputs["Specular IOR Level"].default_value = spec
    if normal:
        n.t.links.new(normal, p.inputs["Normal"])
    return p.outputs[0]


def make_band_mat(name, side="all"):
    n = Nodes(name)
    depth = n.attribute("Depth", "Fac")
    col = (*BAND_COLORS[0], 1.0)
    for idx in range(1, len(BAND_COLORS)):
        col = n.blend(n.math("GREATER_THAN", depth, BAND_LEVELS[idx]), col, (*BAND_COLORS[idx], 1.0))
    lit = principled(n, col, rough=0.70, spec=0.28)
    body = n("MixShader", 0.22, lit, n("Emission", col, 0.95))
    if side == "all":
        return n.end(body)
    s = n.attribute("s", "Fac")
    show = n.math("LESS_THAN", s, CUT_S) if side == "mem" else n.math("GREATER_THAN", s, CUT_S)
    glow = n.math("LESS_THAN", n.math("ABSOLUTE", n.math("SUBTRACT", s, CUT_S)), 36.0)
    body = n("MixShader", glow, body, n("Emission", (1.0, 0.88, 0.42, 1.0), 3.0))
    return n.end(n("MixShader", show, n("BsdfTransparent"), body), blended=False)


def emission_mat(name):
    n = Nodes(name)
    return n.end(n("MixShader", n.attribute("Col", "Alpha"), n("BsdfTransparent"), n("Emission", n.attribute("Col"), 1.0)))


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


def add_obj(name, co, faces, mat, smooth=True, **attrs):
    me = mesh(bpy.data.meshes.new(name), co, faces, **attrs)
    me.polygons.foreach_set("use_smooth", np.full(len(faces), smooth))
    me.materials.append(mat)
    ob = bpy.data.objects.new(name, me)
    bpy.context.collection.objects.link(ob)
    ob.visible_shadow = False
    return ob


def ccw(v, t):
    a, b, c = (v[t[:, i], :2] for i in range(3))
    s = (b[:, 0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (c[:, 0] - a[:, 0])
    t = t.copy()
    t[s < 0] = t[s < 0][:, ::-1]
    return t[np.abs(s) > 1e-6]


def turned(v, t):
    a, b, c = (v[t[:, i], :2] for i in range(3))
    s = (b[:, 0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (c[:, 0] - a[:, 0])
    return np.where(s[:, None] < 0, t[:, ::-1], t)


def place(p, scale):
    return np.stack([p[..., 0] - CX, p[..., 1] - CY, p[..., 2] * scale], -1)


def isobath(v, f, level):
    z = v[f, 2] - level + 1e-7
    out = []
    for i in range(3):
        j, k = (i + 1) % 3, (i + 2) % 3
        on = ((z[:, i] > 0) != (z[:, j] > 0)) & ((z[:, i] > 0) != (z[:, k] > 0))
        if not np.any(on):
            continue
        a, b, c = (v[f[on, q], :2] for q in (i, j, k))
        za, zb, zc = (z[on, q][:, None] for q in (i, j, k))
        out.append(np.stack([a + (b - a) * za / (za - zb), a + (c - a) * za / (za - zc)], 1))
    if not out:
        return np.zeros((0, 2, 3))
    p = np.concatenate(out)
    return np.concatenate([p, np.full(p.shape[:2] + (1,), -level)], -1)


def ribbon(seg, px, eye, lift, pixel_size):
    if len(seg) == 0:
        return np.zeros((0, 4, 3))
    ray = eye - seg
    dist = np.linalg.norm(ray, axis=2, keepdims=True)
    seg = seg + ray * lift
    side = np.cross(seg[:, 1] - seg[:, 0], ray.mean(1))
    side /= np.maximum(np.linalg.norm(side, axis=1, keepdims=True), 1e-9)
    h = px * 0.5 * pixel_size * dist * side[:, None]
    return np.stack([seg[:, 0] - h[:, 0], seg[:, 1] - h[:, 1], seg[:, 1] + h[:, 1], seg[:, 0] + h[:, 0]], 1)


def cam_matrix(look_xy_d, dist, heading_deg, elev_deg):
    lx, ly, ld = look_xy_d
    look = Vector((lx - CX, ly - CY, -ld * SEA))
    az, el = math.radians(heading_deg), math.radians(elev_deg)
    back = Vector((-math.sin(az) * math.cos(el), -math.cos(az) * math.cos(el), math.sin(el)))
    up = Vector((math.sin(az) * math.sin(el), math.cos(az) * math.sin(el), math.cos(el)))
    return look + back * dist, Matrix((up.cross(back), up, back)).transposed()


scene = bpy.context.scene
for ob in list(bpy.data.objects):
    bpy.data.objects.remove(ob)

r = scene.render
r.engine = "BLENDER_EEVEE"
r.resolution_x, r.resolution_y = 1920, 1080
r.resolution_percentage = 100
r.threads_mode, r.threads = "FIXED", 4
r.image_settings.file_format, r.image_settings.compression = "PNG", 15
scene.eevee.taa_render_samples = 32
scene.eevee.use_raytracing, scene.eevee.use_shadows = True, False
scene.view_settings.view_transform = "AgX"
scene.view_settings.look = "AgX - Medium High Contrast"
scene.view_settings.exposure = 0.42

world = bpy.data.worlds.new("w")
scene.world = world
world.use_nodes = True
wt = world.node_tree
wt.nodes.clear()
geo, sep, ramp, bg, end = (wt.nodes.new("ShaderNode" + k) for k in ("TexCoord", "SeparateXYZ", "ValToRGB", "Background", "OutputWorld"))
wt.links.new(geo.outputs["Generated"], sep.inputs[0])
wt.links.new(sep.outputs[2], ramp.inputs[0])
ramp.color_ramp.elements[0].color = (*SKY_LOW, 1.0)
ramp.color_ramp.elements[1].color = (*SKY_HIGH, 1.0)
ramp.color_ramp.elements[1].position = 0.45
wt.links.new(ramp.outputs[0], bg.inputs[0])
wt.links.new(bg.outputs[0], end.inputs[0])
bg.inputs[1].default_value = 0.80

sun = bpy.data.lights.new("sun", "SUN")
sun.energy, sun.angle, sun.color = 6.0, math.radians(1.5), (1.0, 0.91, 0.78)
sun_ob = bpy.data.objects.new("sun", sun)
sa, sh = math.radians(285), math.radians(28)  # lower grazing sun accentuates cones vs smooth plate
sun_ob.rotation_euler = Vector((math.sin(sa) * math.cos(sh), math.cos(sa) * math.cos(sh), math.sin(sh))).to_track_quat("Z", "Y").to_euler()
bpy.context.collection.objects.link(sun_ob)

cam = bpy.data.cameras.new("cam")
cam.angle, cam.clip_start, cam.clip_end = math.radians(36), 50, 2e5
cam_ob = bpy.data.objects.new("cam", cam)
bpy.context.collection.objects.link(cam_ob)
scene.camera = cam_ob
PIXEL = 2.0 * math.tan(cam.angle / 2.0) / 1920.0

f = turned(M["v_plate"], D["f_on"])
v_mem = M["v_mem"]
v_plate = M["v_plate"]
s_mem = v_mem[:, :2] @ SWEEP
s_plate = v_plate[:, :2] @ SWEEP

ob_mem = add_obj("mem_full", place(v_mem * [1, 1, -1], SEA), f, make_band_mat("mem_full_mat", "all"), True, Depth=v_mem[:, 2], s=s_mem)
ob_plate = add_obj("plate_full", place(v_plate * [1, 1, -1], SEA), f, make_band_mat("plate_full_mat", "all"), True, Depth=v_plate[:, 2], s=s_plate)
ob_mem_s = add_obj("mem_split", place(v_mem * [1, 1, -1], SEA), f, make_band_mat("mem_split_mat", "mem"), True, Depth=v_mem[:, 2], s=s_mem)
ob_plate_s = add_obj("plate_split", place(v_plate * [1, 1, -1], SEA), f, make_band_mat("plate_split_mat", "plate"), True, Depth=v_plate[:, 2], s=s_plate)

# Land
n_land = Nodes("land")
grain = n_land("TexNoise", n_land("NewGeometry"), None, 0.02, 6.0, 0.6)
bump_l = n_land("Bump", 0.25, 6.0, None, grain)
land_mat = n_land.end(n_land.haze(principled(n_land, n_land.attribute("Col"), 0.9, 0.15, bump_l)))
for i in range(3):
    x, y, h, slope, hollow = D[f"land{i}"].astype(float).T
    mix = lambda a, b, w: np.array(a) * (1.0 - w[:, None]) + np.array(b) * w[:, None]
    c = mix((0.048, 0.090, 0.042), (0.098, 0.130, 0.058), ease(h, 60, 500))
    c = c * (1.0 - ease(slope, 0.55, 0.95)[:, None]) + np.array((0.15, 0.14, 0.125)) * ease(slope, 0.55, 0.95)[:, None]
    c = c * (1.0 - ease(h, 550, 850)[:, None]) + np.array((0.17, 0.155, 0.135)) * ease(h, 550, 850)[:, None]
    snow = ease(h, 900, 1350) * (1.0 - 0.75 * ease(slope, 0.8, 1.3))
    c = c * (1.0 - snow[:, None]) + np.array((0.75, 0.79, 0.84)) * snow[:, None]
    beach = (1.0 - ease(h, 1.5, 4.5)) * (1.0 - ease(slope, 0.1, 0.3))
    c = c * (1.0 - beach[:, None]) + np.array((0.30, 0.27, 0.20)) * beach[:, None]
    c = c * np.clip(1.0 + hollow / 45.0, 0.55, 1.35)[:, None]
    t = ccw(D[f"land{i}"], D[f"land_f{i}"])
    add_obj(f"land{i}", place(np.column_stack([x, y, h - 4.0 * i]), LAND), t, land_mat, True, Col=np.clip(c, 0.0, 0.9))

# Precompute 10 m isobaths for both surfaces
ISO_MEM = [(lv, isobath(v_mem, f, lv)) for lv in range(10, 150, 10)]
ISO_PLATE = [(lv, isobath(v_plate, f, lv)) for lv in range(10, 150, 10)]
SND = D["snd"] * [1, 1, -1]
DISK = np.array([[math.cos(a), math.sin(a)] for a in np.arange(12) * math.pi / 6])[
    [[0, 1, 2, 3], [0, 3, 4, 11], [4, 5, 10, 11], [5, 6, 9, 10], [6, 7, 8, 9]]
]

inks = bpy.data.objects.new("inks", bpy.data.meshes.new("inks"))
ink_mat = emission_mat("inks")
bpy.context.collection.objects.link(inks)
inks.visible_shadow = inks.visible_glossy = inks.visible_diffuse = False


def render_mode(filename, mode):
    eye, rot = cam_matrix((5450, 6500, 48), 8600, 22, 31)
    cam_ob.matrix_world = Matrix.Translation(eye) @ rot.to_4x4()
    bpy.context.view_layer.update()
    eye_np = np.array(eye)

    ob_mem.hide_render = mode != "mem"
    ob_plate.hide_render = mode != "plate"
    ob_mem_s.hide_render = mode != "split"
    ob_plate_s.hide_render = mode != "split"

    quads, paints = [], []

    def add_seg(seg, px, rgb, alpha, lift=0.004):
        if len(seg):
            quads.append(ribbon(place(seg, SEA), px, eye_np, lift, PIXEL))
            paints.append(np.column_stack([np.broadcast_to(rgb, (len(seg), 3)), np.broadcast_to(alpha, len(seg))]))

    if mode == "mem":
        for lv, seg in ISO_MEM:
            add_seg(seg, 1.5 if lv % 50 == 0 else 1.0, ISO_RGB, 0.78 if lv % 50 == 0 else 0.50)
    elif mode == "plate":
        for lv, seg in ISO_PLATE:
            add_seg(seg, 1.5 if lv % 50 == 0 else 1.0, ISO_RGB, 0.78 if lv % 50 == 0 else 0.50)
    else:
        for lv, seg in ISO_MEM:
            m = (seg.mean(1)[:, :2] @ SWEEP) < CUT_S
            add_seg(seg[m], 1.5 if lv % 50 == 0 else 1.0, ISO_RGB, 0.78 if lv % 50 == 0 else 0.50)
        for lv, seg in ISO_PLATE:
            m = (seg.mean(1)[:, :2] @ SWEEP) >= CUT_S
            add_seg(seg[m], 1.5 if lv % 50 == 0 else 1.0, ISO_RGB, 0.78 if lv % 50 == 0 else 0.50)

    pts = place(SND, SEA)
    far = np.linalg.norm(eye_np - pts, axis=1)[:, None, None, None]
    axes = np.array(rot)[:, :2]
    q = (pts + (eye_np - pts) * 0.010)[:, None, None] + (DISK @ axes.T)[None] * far * PIXEL * 2.8
    quads.append(q.reshape(-1, 4, 3))
    paints.append(np.tile((*SOUNDING_RGB, 0.96), (len(quads[-1]), 1)))

    quads_np, paints_np = np.concatenate(quads), np.concatenate(paints)
    old = inks.data
    inks.data = mesh(bpy.data.meshes.new("inks"), quads_np.reshape(-1, 3), np.arange(4 * len(quads_np)).reshape(-1, 4), Col=paints_np)
    inks.data.materials.append(ink_mat)
    bpy.data.meshes.remove(old)

    out_path = os.path.join(outdir, filename)
    r.filepath = out_path
    t0 = time.time()
    bpy.ops.render.render(write_still=True)
    print(f"DEMO1 {mode}: {out_path} ({time.time() - t0:.1f} s)", flush=True)


os.makedirs(outdir, exist_ok=True)
render_mode("raw_demo1_membrane.png", "mem")
render_mode("raw_demo1_plate.png", "plate")
render_mode("raw_demo1_split.png", "split")
