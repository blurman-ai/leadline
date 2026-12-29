"""Render the three must-land static frames for ticket #259 (Lituya Bay, US5AK1NB).

All geometry, depths, soundings, charted contours and computed isobaths come directly from
data/demo259/film4/{scene.npz,forms.npz}. Uses classified bathymetric bands per surface location
(see gates/259_film_handoff/CARTOGRAPHIC_RESEARCH.md) instead of a continuous shader wash.

Usage:
    blender -b -P tools/demo/render_259_stills.py -- SCENE.npz FORMS.npz OUTDIR [PERCENT] [SAMPLES]
"""
import math
import os
import sys
import time

import bpy
import numpy as np
from mathutils import Matrix, Vector

argv = sys.argv[sys.argv.index("--") + 1:]
scene_path, forms_path, outdir = argv[0], argv[1], argv[2]
pct = int(argv[3]) if len(argv) > 3 else 100
spp = int(argv[4]) if len(argv) > 4 else 48
only = set(argv[5].split(",")) if len(argv) > 5 else {"0", "1", "2", "3"}
ENC_TEX_PATH = os.path.join(outdir, "lituya_enc_map.png")
TEX_X0, TEX_X1 = -400.0, 9200.0
TEX_Y0, TEX_Y1 = -400.0, 8800.0

D = np.load(scene_path)
F = np.load(forms_path)

SEA, LAND = 7.0, 2.0
CX, CY, TOP = 4800.0, 6000.0, 150.0
# Cutting plane sweep direction (roughly along the bay axis)
SWEEP = np.array([0.92, 0.39])
SWEEP /= np.linalg.norm(SWEEP)
CUT_S = 7200.0  # mid-bay cut plane position along SWEEP
WATER_DROP_M = 40.0  # Shot 3 waterline depth

# Classified bathymetric bands (depth in metres, linear RGB)
# Shallow -> deep, distinct cartographic intervals with clear contrast and no near-black floor.
BAND_LEVELS = [0.0, 5.4, 9.1, 18.2, 36.5, 54.8, 73.1, 100.0, 200.0]
BAND_COLORS = [
    (0.56, 0.72, 0.68),  # 0 - 5.4 m
    (0.38, 0.63, 0.68),  # 5.4 - 9.1 m
    (0.24, 0.52, 0.64),  # 9.1 - 18.2 m
    (0.14, 0.40, 0.56),  # 18.2 - 36.5 m
    (0.08, 0.30, 0.48),  # 36.5 - 54.8 m
    (0.045, 0.21, 0.39),  # 54.8 - 73.1 m
    (0.025, 0.14, 0.30),  # 73.1 - 100 m
    (0.016, 0.085, 0.21),  # 100+ m
]

SOUNDING_RGB = (1.35, 0.85, 0.15)
CONTOUR_RGB = (1.15, 0.22, 0.36)
NAIVE_WIRE_RGB = (0.85, 0.94, 1.0)
REBUILT_ISO_RGB = (0.82, 0.92, 0.98)
SHORELINE_RGB = (1.55, 0.95, 0.22)
SKY_LOW, SKY_HIGH, HAZE = (0.62, 0.71, 0.79), (0.11, 0.23, 0.42), (0.50, 0.62, 0.72)

values = {}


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

    def value(self, key, default=0.0):
        s = self("Value")
        s.default_value = default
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

    def mix_rgba(self, blend_type, f, a, b):
        n = self.t.nodes.new("ShaderNodeMix")
        n.data_type = "RGBA"
        n.blend_type = blend_type
        for s, x in zip((n.inputs[0], n.inputs[6], n.inputs[7]), (f, a, b)):
            if isinstance(x, bpy.types.NodeSocket):
                self.t.links.new(x, s)
            else:
                s.default_value = x
        return n.outputs[2]

    def map_range(self, x, from_min, from_max, to_min, to_max):
        n = self.t.nodes.new("ShaderNodeMapRange")
        n.clamp = True
        for s, val in zip((n.inputs[0], n.inputs[1], n.inputs[2], n.inputs[3], n.inputs[4]),
                          (x, from_min, from_max, to_min, to_max)):
            if isinstance(val, bpy.types.NodeSocket):
                self.t.links.new(val, s)
            else:
                s.default_value = val
        return n.outputs[0]

    def haze(self, body):
        d = self.t.nodes.new("ShaderNodeCameraData").outputs["View Distance"]
        far = self.math(
            "SUBTRACT",
            1.0,
            self.math("EXPONENT", self.math("DIVIDE", self.math("MAXIMUM", self.math("SUBTRACT", d, 11500.0), 0.0), -42000.0)),
        )
        air = self("Emission", (*HAZE, 1.0), 0.85)
        return self("MixShader", self.math("MULTIPLY", far, 0.85), body, air)

    def end(self, body, blended=False):
        self("OutputMaterial", body)
        self.m.surface_render_method = "BLENDED" if blended else "DITHERED"
        return self.m


def principled(n, colour, rough=0.78, spec=0.2, normal=None):
    p = n.t.nodes.new("ShaderNodeBsdfPrincipled")
    if isinstance(colour, tuple):
        p.inputs["Base Color"].default_value = colour
    else:
        n.t.links.new(colour, p.inputs["Base Color"])
    p.inputs["Roughness"].default_value = rough
    p.inputs["Specular IOR Level"].default_value = spec
    if normal:
        n.t.links.new(normal, p.inputs["Normal"])
    return p.outputs[0]


def make_classified_seabed_mat(name, side="all"):
    """Classified bathymetric bands computed per fragment from interpolated physical depth."""
    n = Nodes(name)
    depth = n.attribute("Depth", "Fac")
    # Build stepped constant band colour from interpolated Depth (never vertex RGB!)
    col = None
    for idx, rgb in enumerate(BAND_COLORS):
        if idx == 0:
            col = (*rgb, 1.0)
        else:
            lo = BAND_LEVELS[idx]
            mask = n.math("GREATER_THAN", depth, lo)
            col = n.blend(mask, col, (*rgb, 1.0))

    lit = principled(n, col, rough=0.76, spec=0.22)
    # Soft emissive lift so deep classes remain legible without crushing to black
    lit = n("MixShader", 0.24, lit, n("Emission", col, 0.95))

    if side == "all":
        return n.end(lit)

    s = n.attribute("s", "Fac")
    cut = n.value("cut_s", CUT_S)
    if side == "naive":
        # Naive shown ahead of the cut plane (s >= cut_s)
        show = n.math("GREATER_THAN", s, cut)
        # Mute naive slightly so the transition across the cutting plane pops
        muted = n.blend(0.35, col, (0.28, 0.34, 0.39, 1.0))
        body = principled(n, muted, rough=0.86, spec=0.14)
        body = n("MixShader", 0.14, body, n("Emission", muted, 0.85))
    else:
        # Reconstructed shown behind the cut plane (s < cut_s)
        show = n.math("LESS_THAN", s, cut)
        body = lit

    glow = n.math("LESS_THAN", n.math("ABSOLUTE", n.math("SUBTRACT", s, cut)), 36.0)
    body = n("MixShader", glow, body, n("Emission", (1.0, 0.88, 0.42, 1.0), 3.0))
    return n.end(n("MixShader", show, n("BsdfTransparent"), body), blended=False)


def emission_mat(name):
    n = Nodes(name)
    c = n.attribute("Col")
    return n.end(n("MixShader", n.attribute("Col", "Alpha"), n("BsdfTransparent"), n("Emission", c, 1.0)))


def make_enc_drape_mat(name, image_path, relief_shading=0.55):
    """Project the real NOAA ENC chart texture onto the 3D mesh via exact world UV."""
    n = Nodes(name)
    uv = n.t.nodes.new("ShaderNodeUVMap")
    tex = n.t.nodes.new("ShaderNodeTexImage")
    img = bpy.data.images.load(image_path, check_existing=True)
    img.colorspace_settings.name = "sRGB"
    tex.image = img
    tex.extension = "EXTEND"
    n.t.links.new(uv.outputs["UV"], tex.inputs["Vector"])
    # Blend unlit authentic chart paper with shaded Principled BSDF so relief form reads clearly
    em = n("Emission", tex.outputs["Color"], 0.92)
    lit = principled(n, tex.outputs["Color"], rough=0.80, spec=0.18)
    return n.end(n("MixShader", relief_shading, em, lit))


def make_enc_over_bands_mat(name, image_path):
    """Depth-driven reveal: flat chart paper on the shallows dissolves as depth drops,
    revealing crisp classified 3D bathymetric bands underneath while keeping dark chart ink legible."""
    n = Nodes(name)
    depth = n.attribute("Depth", "Fac")
    band_col = None
    for idx, rgb in enumerate(BAND_COLORS):
        if idx == 0:
            band_col = (*rgb, 1.0)
        else:
            band_col = n.blend(n.math("GREATER_THAN", depth, BAND_LEVELS[idx]), band_col, (*rgb, 1.0))

    uv = n.t.nodes.new("ShaderNodeUVMap")
    tex = n.t.nodes.new("ShaderNodeTexImage")
    img = bpy.data.images.load(image_path, check_existing=True)
    img.colorspace_settings.name = "sRGB"
    tex.image = img
    tex.extension = "EXTEND"
    n.t.links.new(uv.outputs["UV"], tex.inputs["Vector"])

    # In MULTIPLY mode, white chart paper disappears while dark numerals/contours stay crisp on the 3D bands.
    ink_on_bands = n.mix_rgba("MULTIPLY", 0.90, band_col, tex.outputs["Color"])
    # As depth increases (0 -> 55 m), the opaque paper chart smoothly gives way to the relief bands.
    reveal = n.map_range(depth, 4.0, 48.0, 0.22, 1.0)
    mixed_col = n.blend(reveal, tex.outputs["Color"], ink_on_bands)
    lit = principled(n, mixed_col, rough=0.72, spec=0.24)
    em = n("Emission", mixed_col, 1.02)
    return n.end(n("MixShader", 0.34, lit, em))


def mesh(me, co, faces, uv_xy=None, **attrs):
    k = faces.shape[1]
    me.vertices.add(len(co))
    me.vertices.foreach_set("co", co.astype(np.float32).ravel())
    me.loops.add(faces.size)
    me.loops.foreach_set("vertex_index", faces.astype(np.int32).ravel())
    me.polygons.add(len(faces))
    me.polygons.foreach_set("loop_start", np.arange(0, faces.size, k, dtype=np.int32))
    if uv_xy is not None:
        uv_layer = me.uv_layers.new(name="UVMap")
        u = (uv_xy[:, 0] - TEX_X0) / (TEX_X1 - TEX_X0)
        v = (uv_xy[:, 1] - TEX_Y0) / (TEX_Y1 - TEX_Y0)
        uv_per_vert = np.column_stack([u, v]).astype(np.float32)
        uv_loops = uv_per_vert[faces.ravel()].ravel()
        uv_layer.data.foreach_set("uv", uv_loops)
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


def add_obj(name, co, faces, mat, smooth=False, uv_xy=None, **attrs):
    me = mesh(bpy.data.meshes.new(name), co, faces, uv_xy=uv_xy, **attrs)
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


def along(p):
    return p[..., :2] @ SWEEP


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


def drape(p, v, f):
    f_ccw = ccw(v, f)
    a, b, c = (v[f_ccw[:, i]] for i in range(3))
    det = (b[:, 0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (c[:, 0] - a[:, 0])
    out = []
    for x, y in p:
        s = ((x - a[:, 0]) * (c[:, 1] - a[:, 1]) - (y - a[:, 1]) * (c[:, 0] - a[:, 0])) / det
        t = ((b[:, 0] - a[:, 0]) * (y - a[:, 1]) - (b[:, 1] - a[:, 1]) * (x - a[:, 0])) / det
        k = int(np.argmax(np.minimum(np.minimum(s, t), 1.0 - s - t)))
        out.append(a[k, 2] + s[k] * (b[k, 2] - a[k, 2]) + t[k] * (c[k, 2] - a[k, 2]))
    return np.array(out)


def cam_matrix(look_xy_d, dist, heading_deg, elev_deg):
    lx, ly, ld = look_xy_d
    look = Vector((lx - CX, ly - CY, -ld * SEA))
    az, el = math.radians(heading_deg), math.radians(elev_deg)
    back = Vector((-math.sin(az) * math.cos(el), -math.cos(az) * math.cos(el), math.sin(el)))
    up = Vector((math.sin(az) * math.sin(el), math.cos(az) * math.sin(el), math.cos(el)))
    eye = look + back * dist
    rot = Matrix((up.cross(back), up, back)).transposed()
    return eye, rot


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


# --- Scene setup ---
scene = bpy.context.scene
for ob in list(bpy.data.objects):
    bpy.data.objects.remove(ob)

r = scene.render
r.engine = "BLENDER_EEVEE"
r.resolution_x, r.resolution_y = 1920, 1080
r.resolution_percentage = pct
r.threads_mode, r.threads = "FIXED", 4
r.image_settings.file_format, r.image_settings.compression = "PNG", 15
ee = scene.eevee
ee.taa_render_samples = spp
ee.use_raytracing, ee.use_shadows = True, False
scene.view_settings.view_transform = "AgX"
scene.view_settings.look = "AgX - Medium High Contrast"
scene.view_settings.exposure = 0.40

# World sky gradient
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

# Sun
sun = bpy.data.lights.new("sun", "SUN")
sun.energy, sun.angle, sun.color = 5.6, math.radians(1.5), (1.0, 0.91, 0.78)
sun_ob = bpy.data.objects.new("sun", sun)
sa, sh = math.radians(292), math.radians(32)
sun_ob.rotation_euler = Vector((math.sin(sa) * math.cos(sh), math.cos(sa) * math.cos(sh), math.sin(sh))).to_track_quat("Z", "Y").to_euler()
bpy.context.collection.objects.link(sun_ob)

# Camera
cam = bpy.data.cameras.new("cam")
cam.angle, cam.clip_start, cam.clip_end = math.radians(38), 50, 2e5
cam_ob = bpy.data.objects.new("cam", cam)
bpy.context.collection.objects.link(cam_ob)
scene.camera = cam_ob
PIXEL = 2.0 * math.tan(cam.angle / 2.0) / 1920.0

# Seabed meshes
v_naive, f_naive = D["v_naive"], turned(D["v_naive"], D["f_naive"])
v_on, f_on = D["v_on"], turned(D["v_on"], D["f_on"])

ob_on_full = add_obj("on_full", place(v_on * [1, 1, -1], SEA), f_on, make_classified_seabed_mat("on_full_mat", "all"), True,
                     Depth=v_on[:, 2], s=along(v_on))
ob_on_enc = add_obj("on_enc", place(v_on * [1, 1, -1], SEA), f_on,
                    make_enc_over_bands_mat("on_enc_mat", ENC_TEX_PATH), True,
                    uv_xy=v_on[:, :2], Depth=v_on[:, 2])
ob_flat_enc = add_obj("flat_enc", place(np.column_stack([v_on[:, :2], np.zeros(len(v_on))]), 1.0), f_on,
                      make_enc_drape_mat("flat_enc_mat", ENC_TEX_PATH, relief_shading=0.05), False, uv_xy=v_on[:, :2])
ob_on_cut = add_obj("on_cut", place(v_on * [1, 1, -1], SEA), f_on, make_classified_seabed_mat("on_cut_mat", "rebuilt"), True,
                    Depth=v_on[:, 2], s=along(v_on))
ob_naive_cut = add_obj("naive_cut", place(v_naive * [1, 1, -1], SEA), f_naive, make_classified_seabed_mat("naive_cut_mat", "naive"), False,
                       Depth=v_naive[:, 2], s=along(v_naive))

# Block rim cut at chart border
f_border = ccw(v_on, f_on)
e_all = np.concatenate([f_border[:, [0, 1]], f_border[:, [1, 2]], f_border[:, [2, 0]]])
_, first, count = np.unique(np.sort(e_all, 1), axis=0, return_index=True, return_counts=True)
e_all = e_all[first[count == 1]]
e_all = e_all[v_on[e_all, 2].max(1) > 0.01]
n_cut = Nodes("cut_border")
cut_mat = n_cut.end(principled(n_cut, (0.025, 0.055, 0.09, 1.0), rough=0.85, spec=0.1))
low = place(np.column_stack([v_on[:, :2], np.full(len(v_on), -TOP * 1.1)]), SEA)
nv = len(v_on)
ob_rim = add_obj("rim", np.concatenate([place(v_on * [1, 1, 0], 1.0), low]),
                 np.stack([e_all[:, 0], e_all[:, 0] + nv, e_all[:, 1] + nv, e_all[:, 1]], 1), cut_mat)

# Land (USGS 3DEP + ENC chart-paper version for Shot 0/1)
n_land = Nodes("land")
grain = n_land("TexNoise", n_land("NewGeometry"), None, 0.02, 6.0, 0.6)
bump_l = n_land("Bump", 0.25, 6.0, None, grain)
land_mat = n_land.end(n_land.haze(principled(n_land, n_land.attribute("Col"), 0.9, 0.15, bump_l)))
land_enc_mat = make_enc_drape_mat("land_enc_mat", ENC_TEX_PATH, relief_shading=0.32)
land_objs = []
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
    land_objs.append(add_obj(f"land{i}", place(np.column_stack([x, y, h - 4.0 * i]), LAND), t, land_mat, True,
                             uv_xy=np.column_stack([x, y]), Col=np.clip(c, 0.0, 0.9)))

# Outer ocean
n_oc = Nodes("ocean")
where_oc = n_oc("NewGeometry")
wave_oc = n_oc("TexNoise", where_oc, None, 0.012, 5.0, 0.62)
b_oc = n_oc.t.nodes.new("ShaderNodeBump")
b_oc.inputs["Strength"].default_value, b_oc.inputs["Distance"].default_value = 0.22, 9.0
n_oc.t.links.new(wave_oc, b_oc.inputs["Height"])
fres_oc = n_oc.t.nodes.new("ShaderNodeFresnel")
fres_oc.inputs["IOR"].default_value = 1.48
n_oc.t.links.new(b_oc.outputs[0], fres_oc.inputs["Normal"])
gloss_oc = n_oc.t.nodes.new("ShaderNodeBsdfAnisotropic")
gloss_oc.inputs["Roughness"].default_value = 0.11
n_oc.t.links.new(b_oc.outputs[0], gloss_oc.inputs["Normal"])
dark_oc = principled(n_oc, (0.014, 0.068, 0.105, 1.0), 0.78, 0.2)
p_oc = np.concatenate([D["ocean"], np.zeros(D["ocean"].shape[:2] + (1,))], -1).reshape(-1, 3)
add_obj("ocean", place(p_oc, 1.0), ccw(p_oc, np.arange(len(p_oc)).reshape(-1, 3)),
        n_oc.end(n_oc.haze(n_oc("MixShader", fres_oc.outputs[0], dark_oc, gloss_oc.outputs[0]))))

# Lowered water plane for Shot 3
n_w = Nodes("water_drop")
where_w = n_w("NewGeometry")
wave_w = n_w("TexNoise", where_w, None, 0.018, 5.0, 0.58)
b_w = n_w.t.nodes.new("ShaderNodeBump")
b_w.inputs["Strength"].default_value, b_w.inputs["Distance"].default_value = 0.16, 6.0
n_w.t.links.new(wave_w, b_w.inputs["Height"])
fres_w = n_w.t.nodes.new("ShaderNodeFresnel")
fres_w.inputs["IOR"].default_value = 1.45
n_w.t.links.new(b_w.outputs[0], fres_w.inputs["Normal"])
gloss_w = n_w.t.nodes.new("ShaderNodeBsdfAnisotropic")
gloss_w.inputs["Roughness"].default_value = 0.12
n_w.t.links.new(b_w.outputs[0], gloss_w.inputs["Normal"])
under_w = n_w("BsdfTransparent", (0.50, 0.80, 0.92, 1.0))
tint_w = n_w("MixShader", 0.42, under_w, n_w("Emission", (0.06, 0.30, 0.46, 1.0), 0.72))
wet_w = n_w("MixShader", fres_w.outputs[0], tint_w, gloss_w.outputs[0])
f_wet = ccw(v_on, f_on[v_on[f_on, 2].max(1) > 0.01])
ob_water_drop = add_obj("water_drop", place(np.column_stack([v_on[:, :2], np.full(len(v_on), -WATER_DROP_M)]), SEA),
                        f_wet, n_w.end(wet_w, blended=True))

# Translucent vertical cutting plane for Shot 2 (clipped inside water span, never cutting hills)
n_plane = Nodes("cut_plane")
plane_col = n_plane("Emission", (1.0, 0.86, 0.42, 1.0), 1.9)
plane_sh = n_plane("MixShader", 0.14, n_plane("BsdfTransparent"), plane_col)
# Build a vertical quad along the line x*nx + y*ny = CUT_S
nx, ny = SWEEP
tx, ty = -ny, nx
p0_xy = np.array([nx * CUT_S, ny * CUT_S])
span = 2600.0
z_lo, z_hi = -TOP * 1.02 * SEA, 0.0
q_plane = np.array([
    [p0_xy[0] - tx * span - CX, p0_xy[1] - ty * span - CY, z_lo],
    [p0_xy[0] + tx * span - CX, p0_xy[1] + ty * span - CY, z_lo],
    [p0_xy[0] + tx * span - CX, p0_xy[1] + ty * span - CY, z_hi],
    [p0_xy[0] - tx * span - CX, p0_xy[1] - ty * span - CY, z_hi],
])
ob_cut_plane = add_obj("cut_plane", q_plane, np.array([[0, 1, 2, 3]]), n_plane.end(plane_sh, blended=True))

# Precompute line sets
SHORE = np.concatenate([D["shore"], np.zeros((len(D["shore"]), 2, 1))], -1)
CHARTED = np.concatenate([D["iso"], -drape(D["iso"].reshape(-1, 2), v_naive, f_naive).reshape(-1, 2, 1)], -1)
EDGE_NAIVE = D["edge_naive"] * [1, 1, -1]
EDGE_ON = D["edge_on"] * [1, 1, -1]
ISO_10 = [(lv, isobath(v_on, f_on, lv)) for lv in range(10, 150, 10)]
ISO_DROP = isobath(v_on, f_on, WATER_DROP_M)
SND = D["snd"] * [1, 1, -1]

DISK = np.array([[math.cos(a), math.sin(a)] for a in np.arange(12) * math.pi / 6])[
    [[0, 1, 2, 3], [0, 3, 4, 11], [4, 5, 10, 11], [5, 6, 9, 10], [6, 7, 8, 9]]
]

inks = bpy.data.objects.new("inks", bpy.data.meshes.new("inks"))
ink_mat = emission_mat("inks")
bpy.context.collection.objects.link(inks)
inks.visible_shadow = inks.visible_glossy = inks.visible_diffuse = False


def set_inks(quads, paints):
    quads = np.concatenate(quads) if quads else np.zeros((0, 4, 3))
    paints = np.concatenate(paints) if paints else np.zeros((0, 4))
    old = inks.data
    inks.data = mesh(bpy.data.meshes.new("inks"), quads.reshape(-1, 3), np.arange(4 * len(quads)).reshape(-1, 4), Col=paints)
    inks.data.materials.append(ink_mat)
    bpy.data.meshes.remove(old)


def draw_seg(quads, paints, seg, px, rgb, alpha, eye, lift=0.005):
    if len(seg) == 0:
        return
    quads.append(ribbon(place(seg, SEA), px, eye, lift, PIXEL))
    paints.append(np.column_stack([np.broadcast_to(rgb, (len(seg), 3)), np.broadcast_to(alpha, len(seg))]))


def draw_dots(quads, paints, pts3, px, rgb, alpha, eye, rot):
    if len(pts3) == 0:
        return
    pts = place(pts3, SEA)
    far = np.linalg.norm(eye - pts, axis=1)[:, None, None, None]
    axes = np.array(rot)[:, :2]
    q = (pts + (eye - pts) * 0.010)[:, None, None] + (DISK @ axes.T)[None] * far * PIXEL * px
    quads.append(q.reshape(-1, 4, 3))
    paints.append(np.tile((*rgb, alpha), (len(quads[-1]), 1)))


def render_shot(tag, filename, look, dist, heading, elev, setup_fn):
    eye, rot = cam_matrix(look, dist, heading, elev)
    cam_ob.matrix_world = Matrix.Translation(eye) @ rot.to_4x4()
    bpy.context.view_layer.update()
    quads, paints = [], []
    setup_fn(np.array(eye), rot, quads, paints)
    set_inks(quads, paints)
    out_path = os.path.join(outdir, filename)
    r.filepath = out_path
    t0 = time.time()
    bpy.ops.render.render(write_still=True)
    print(f"SHOT {tag}: {out_path} ({time.time() - t0:.1f} s)", flush=True)


def set_land_enc(use_enc):
    for ob in land_objs:
        ob.data.materials[0] = land_enc_mat if use_enc else land_mat


def setup_shot0(eye, rot, quads, paints):
    """Shot 0: Flat authentic nautical chart lying flat before relief rises."""
    ob_on_full.hide_render = True
    ob_on_enc.hide_render = True
    ob_flat_enc.hide_render = False
    ob_on_cut.hide_render = True
    ob_naive_cut.hide_render = True
    ob_water_drop.hide_render = True
    ob_cut_plane.hide_render = True
    ob_rim.hide_render = True
    set_land_enc(True)
    for ob in land_objs:
        ob.scale.z = 0.001
        ob.location.z = -1.5


def setup_shot1(eye, rot, quads, paints):
    """Shot 1: The real nautical chart is pressed into 3D relief; soundings & contours glow."""
    ob_on_full.hide_render = True
    ob_on_enc.hide_render = False
    ob_flat_enc.hide_render = True
    ob_on_cut.hide_render = True
    ob_naive_cut.hide_render = True
    ob_water_drop.hide_render = True
    ob_cut_plane.hide_render = True
    ob_rim.hide_render = False
    set_land_enc(False)
    for ob in land_objs:
        ob.scale.z = 1.0
        ob.location.z = 0.0
    # Computed 10 m isobaths clearly reveal the 3D relief underneath the translucent chart ink
    for lv, seg in ISO_10:
        big = lv % 50 == 0
        draw_seg(quads, paints, seg, 1.5 if big else 1.0, REBUILT_ISO_RGB, 0.78 if big else 0.52, eye, 0.003)
    draw_seg(quads, paints, SHORE, 2.0, (0.16, 0.22, 0.26), 0.88, eye, 0.003)
    # Glowing charted contours + soft halo
    draw_seg(quads, paints, CHARTED, 5.2, (1.0, 0.28, 0.40), 0.24, eye, 0.005)
    draw_seg(quads, paints, CHARTED, 2.2, CONTOUR_RGB, 0.96, eye, 0.007)
    # Glowing charted soundings + soft halo
    draw_dots(quads, paints, SND, 5.4, (1.0, 0.72, 0.12), 0.24, eye, rot)
    draw_dots(quads, paints, SND, 2.7, SOUNDING_RGB, 0.98, eye, rot)


def setup_shot2(eye, rot, quads, paints):
    """Shot 2: Glowing cutting plane divides flat naive shelf from reconstructed channel."""
    ob_on_full.hide_render = True
    ob_on_enc.hide_render = True
    ob_flat_enc.hide_render = True
    ob_on_cut.hide_render = False
    ob_naive_cut.hide_render = False
    ob_water_drop.hide_render = True
    ob_rim.hide_render = False
    set_land_enc(False)
    for ob in land_objs:
        ob.scale.z = 1.0
        ob.location.z = 0.0
    # Cutting plane disabled as a giant quad — the glowing slice runs directly on the seabed itself.
    ob_cut_plane.hide_render = True
    for s in values["cut_s"]:
        s.default_value = CUT_S
    # Wireframe on the naive side (ahead of plane)
    m_naive = along(EDGE_NAIVE.mean(1)) >= CUT_S
    draw_seg(quads, paints, EDGE_NAIVE[m_naive], 1.1, NAIVE_WIRE_RGB, 0.36, eye, 0.004)
    # Computed isobaths on the reconstructed side (behind plane)
    for lv, seg in ISO_10:
        m = along(seg.mean(1)) < CUT_S
        big = lv % 50 == 0
        draw_seg(quads, paints, seg[m], 1.7 if big else 1.1, REBUILT_ISO_RGB, 0.82 if big else 0.56, eye, 0.004)
    # Highlighted charted contours softly on both sides
    draw_seg(quads, paints, CHARTED, 1.8, CONTOUR_RGB, 0.75, eye, 0.006)
    draw_seg(quads, paints, SHORE, 1.6, (0.85, 0.80, 0.66), 0.72, eye, 0.003)
    draw_dots(quads, paints, SND, 2.5, SOUNDING_RGB, 0.90, eye, rot)


def setup_shot3(eye, rot, quads, paints):
    """Shot 3: Water level drops to 40 m; the isobath is drawn as a glowing shoreline on the surface."""
    ob_on_full.hide_render = False
    ob_on_enc.hide_render = True
    ob_flat_enc.hide_render = True
    ob_on_cut.hide_render = True
    ob_naive_cut.hide_render = True
    ob_water_drop.hide_render = False
    ob_cut_plane.hide_render = True
    ob_rim.hide_render = False
    set_land_enc(False)
    for ob in land_objs:
        ob.scale.z = 1.0
        ob.location.z = 0.0
    # Background 10 m isobaths
    for lv, seg in ISO_10:
        if abs(lv - WATER_DROP_M) < 0.5:
            continue
        big = lv % 50 == 0
        draw_seg(quads, paints, seg, 1.2 if big else 0.8, REBUILT_ISO_RGB, 0.50 if big else 0.30, eye, 0.003)
    draw_seg(quads, paints, SHORE, 1.6, (0.85, 0.80, 0.66), 0.72, eye, 0.003)
    # Glowing shoreline at the lowered water level
    draw_seg(quads, paints, ISO_DROP, 6.2, (1.0, 0.78, 0.16), 0.28, eye, 0.006)
    draw_seg(quads, paints, ISO_DROP, 2.6, SHORELINE_RGB, 1.0, eye, 0.009)


os.makedirs(outdir, exist_ok=True)
if "0" in only:
    render_shot("0", "raw_shot0_flat_chart.png", (4400, 4300, 0), 17800, 0, 89, setup_shot0)
if "1" in only:
    render_shot("1", "raw_shot1_chart_rises.png", (5050, 6400, 35), 10800, 18, 40, setup_shot1)
if "2" in only:
    render_shot("2", "raw_shot2_cutting_plane.png", (5250, 6450, 48), 9500, 26, 33, setup_shot2)
if "3" in only:
    render_shot("3", "raw_shot3_waterline_drop.png", (5200, 6450, 42), 9700, 22, 34, setup_shot3)
