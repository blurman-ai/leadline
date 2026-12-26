"""One still of a place in Blender (EEVEE): the bottom as exported, isobaths cut from the same triangles, water.

Chosen here: camera, light, colours, vertical scale. The land is flat (a chart has no heights); the sides of the block
are drawn plain down to its foot. Faces are shaded flat, for both surfaces alike.

usage: blender -b -P render_still.py -- EXPORT.txt SURFACE OUT.png CONFIG.json [PERCENT] [SAMPLES]
       SURFACE is naive or on
"""
import json
import math
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector

export, which, out, config, *more = sys.argv[sys.argv.index("--") + 1:]
C = json.load(open(config))
percent, samples = int(more[0]) if more else 100, int(more[1]) if len(more) > 1 else 64
V = C["vscale"]


def read(path, name):
    with open(path) as f:
        for line in f:
            w = line.split()
            if w[0] != "SURFACE":
                continue
            n = list(map(int, w[2:]))
            blocks = [np.array([f.readline().split() for _ in range(k)], float) for k in n]
            if w[1] == name:
                return blocks[0], blocks[1].astype(int)
    sys.exit("no surface " + name)


v, f = read(export, which)
wet, dry = f[f[:, 3] == 0][:, :3], f[f[:, 3] == 1][:, :3]
centre = np.array(C["centre"], float)
top = C.get("deepest", float(v[np.unique(wet), 2].max()))


def place(p):
    return np.stack([p[..., 0] - centre[0], p[..., 1] - centre[1], -p[..., 2] * V], -1)


def ccw(t):
    a, b, c = (v[t[:, i], :2] for i in range(3))
    s = (b[:, 0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (c[:, 0] - a[:, 0])
    t = t.copy()
    t[s < 0] = t[s < 0][:, ::-1]
    return t


RAMP = [(0, (.50, .47, .36)), (.012, (.52, .66, .55)), (.05, (.36, .60, .56)), (.15, (.10, .42, .50)), (.4, (.025, .20, .38)), (1, (.012, .045, .17))]


def colour(z):
    x = np.clip(z / top, 0, 1)
    return np.stack([np.interp(x, [a for a, _ in RAMP], [c[i] for _, c in RAMP]) for i in range(3)], -1)


def material(name, kind, rgb=None):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    n, link = m.node_tree.nodes, m.node_tree.links.new
    n.clear()
    end = n.new("ShaderNodeOutputMaterial")
    if kind == "line":
        b = n.new("ShaderNodeEmission")
        b.inputs[0].default_value = (*rgb, 1)
    elif kind == "water":
        clear, shine, fres, b = (n.new("ShaderNode" + k) for k in ("BsdfTransparent", "Emission", "Fresnel", "AddShader"))
        clear.inputs[0].default_value = (.84, .94, .97, 1)
        shine.inputs[0].default_value = (.35, .55, .75, 1)  # the sky in it; no random choice, no noise
        fres.inputs["IOR"].default_value = 1.33
        link(fres.outputs[0], shine.inputs[1]), link(clear.outputs[0], b.inputs[0]), link(shine.outputs[0], b.inputs[1])
    else:
        b = n.new("ShaderNodeBsdfPrincipled")
        b.inputs["Roughness"].default_value = .75
        b.inputs["Specular IOR Level"].default_value = .25
        if rgb:
            b.inputs["Base Color"].default_value = (*rgb, 1)
        else:
            col = n.new("ShaderNodeVertexColor")
            col.layer_name = "Col"
            link(col.outputs[0], b.inputs["Base Color"])
    link(b.outputs[0], end.inputs[0])
    return m


def add(name, co, faces, mat, rgb=None):
    me = bpy.data.meshes.new(name)
    me.from_pydata(co.tolist(), [], faces.tolist())
    if rgb is not None:
        a = me.color_attributes.new("Col", "FLOAT_COLOR", "POINT")
        a.data.foreach_set("color", np.column_stack([rgb, np.ones(len(rgb))]).astype(np.float32).ravel())
    me.materials.append(mat)
    ob = bpy.data.objects.new(name, me)
    bpy.context.collection.objects.link(ob)
    return ob


def rim(t):
    e = np.concatenate([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]])
    _, first, n = np.unique(np.sort(e, 1), axis=0, return_index=True, return_counts=True)
    return e[first[n == 1]]


def cut(level):
    """Isobath of the triangles themselves: straight in each of them."""
    z = v[wet, 2] - level + 1e-7
    out = []
    for i in range(3):  # the corner alone on its side
        j, k = (i + 1) % 3, (i + 2) % 3
        on = ((z[:, i] > 0) != (z[:, j] > 0)) & ((z[:, i] > 0) != (z[:, k] > 0))
        a, b, c = (v[wet[on, q], :2] for q in (i, j, k))
        za, zb, zc = (z[on, q][:, None] for q in (i, j, k))
        out.append(np.stack([a + (b - a) * za / (za - zb), a + (c - a) * za / (za - zc)], 1))
    p = np.concatenate(out)
    return np.concatenate([p, np.full(p.shape[:2] + (1,), level)], -1)


scene = bpy.context.scene
for ob in list(bpy.data.objects):
    bpy.data.objects.remove(ob)
r = scene.render
r.engine, r.resolution_x, r.resolution_y, r.resolution_percentage = "BLENDER_EEVEE", 1920, 1080, percent
r.threads_mode, r.threads = "FIXED", 2
ee = scene.eevee  # on the GPU; Cycles of the distribution build can only use the processor
ee.taa_render_samples, ee.use_shadows, ee.shadow_ray_count, ee.shadow_step_count = samples, True, 3, 12
ee.use_raytracing, ee.ray_tracing_method = True, "SCREEN"
scene.view_settings.view_transform = "Standard"
scene.view_settings.look = "None"

az, el, dist = math.radians(C["azimuth"]), math.radians(C["elevation"]), C["distance"]
look = Vector((0, 0, -C.get("look_depth", 0) * V))
back = Vector((-math.sin(az) * math.cos(el), -math.cos(az) * math.cos(el), math.sin(el)))
up = Vector((math.sin(az) * math.sin(el), math.cos(az) * math.sin(el), math.cos(el)))
right = up.cross(back)
eye = look + back * dist
cam = bpy.data.cameras.new("cam")
cam.angle, cam.clip_end = math.radians(C.get("lens", 36)), 1e5
cam_ob = bpy.data.objects.new("cam", cam)
cam_ob.matrix_world = Matrix.Translation(eye) @ Matrix((right, up, back)).transposed().to_4x4()
bpy.context.collection.objects.link(cam_ob)
scene.camera = cam_ob
pixel = 2 * math.tan(cam.angle / 2) / 1920


def ribbon(seg, px, lift=1.0):
    ray = np.array(eye) - seg
    dist_ = np.linalg.norm(ray, axis=2, keepdims=True)
    seg = seg + ray / dist_ * dist_ * 4e-3 * lift
    side = np.cross(seg[:, 1] - seg[:, 0], ray.mean(1))
    side /= np.maximum(np.linalg.norm(side, axis=1, keepdims=True), 1e-9)
    h = px * .5 * pixel * dist_ * side[:, None]
    q = np.stack([seg[:, 0] - h[:, 0], seg[:, 1] - h[:, 1], seg[:, 1] + h[:, 1], seg[:, 0] + h[:, 0]], 1)
    return q.reshape(-1, 3), np.arange(4 * len(q)).reshape(-1, 4)


def draw(name, seg, px, rgb, lift=1.0):
    ob = add(name, *ribbon(place(seg), px, lift), material(name, "line", rgb))
    ob.visible_shadow = ob.visible_diffuse = ob.visible_glossy = False


add("bottom", place(v), ccw(wet), material("bottom", "body"), colour(v[:, 2]))
flat = v * [1, 1, 0]
LAND = 6.0  # the slab stands a little over the water so that the shore reads; metres of the scene
if len(dry):
    land = place(flat) + [0, 0, LAND]
    add("land", land, ccw(dry), material("land", "body", (.085, .085, .08)))
    e = rim(ccw(dry))
    n = len(v)
    add("bank", np.concatenate([land, place(flat) - [0, 0, 2]]), np.stack([e[:, 0], e[:, 0] + n, e[:, 1] + n, e[:, 1]], 1),
        material("bank", "body", (.085, .085, .08)))
e, n = rim(ccw(f[:, :3])), len(v)  # sides of the block
foot = place(np.column_stack([v[:, :2], np.full(n, top * 1.12)]))
surf = v.copy()
surf[np.unique(dry), 2] = 0
add("sides", np.concatenate([place(surf), foot]), np.stack([e[:, 0], e[:, 0] + n, e[:, 1] + n, e[:, 1]], 1),
    material("sides", "body", (.055, .065, .08)))
water = add("water", place(flat), ccw(wet[v[wet, 2].max(1) > .01]), material("water", "water"))  # not over the drying shore
water.visible_shadow = False

step = C["step"]
for i, lv in enumerate(np.arange(step, top, step), 1):
    s = cut(lv)
    if len(s):
        draw(f"iso{i}", s, 2.0 if i % 5 == 0 else 1.0, (.80, .93, .95) if i % 5 == 0 else (.30, .55, .62))
shore = rim(ccw(wet))
seg = flat[shore]
draw("shore", seg, 1.6, (.85, .82, .70), 1.6)

if C.get("lines"):  # expected bottom lines of #118, laid on the surface shown: "x y width source" from the head down
    corner = v[ccw(wet)]
    a, b, c = corner[:, 0], corner[:, 1], corner[:, 2]
    det = (b[:, 0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (c[:, 0] - a[:, 0])
    good = np.abs(det) > 1e-6
    a, b, c, det = a[good], b[good], c[good], det[good]

    def drape(p):
        s = ((p[0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (p[1] - a[:, 1]) * (c[:, 0] - a[:, 0])) / det
        t = ((b[:, 0] - a[:, 0]) * (p[1] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (p[0] - a[:, 0])) / det
        k = int(np.argmax(np.minimum(np.minimum(s, t), 1 - s - t)))
        if min(s[k], t[k], 1 - s[k] - t[k]) < -1e-3:
            return None
        return a[k, 2] + s[k] * (b[k, 2] - a[k, 2]) + t[k] * (c[k, 2] - a[k, 2])

    rows = [w.split() for w in open(C["lines"]) if not w.startswith("#")]
    segs, i, off = {"main": [], "branch": []}, 0, 0
    while i < len(rows):
        n_pts, rank, joins = map(int, rows[i][1:4])
        kind = "main" if rank == 0 and joins < 0 else "branch"  # a channel line that ends on another one is an arm
        p = np.array(rows[i + 1:i + 1 + n_pts], float)
        i += 1 + n_pts
        q = []
        for j in range(len(p) - 1):
            m = max(1, int(np.ceil(np.hypot(*(p[j + 1, :2] - p[j, :2])) / 15)))
            q += [p[j, :2] + (p[j + 1, :2] - p[j, :2]) * h / m for h in range(m)]
        q = [(*x, drape(x)) for x in q + [p[-1, :2]]]
        off += sum(x[2] is None for x in q)
        d = [x[2] for x in q if x[2] is not None]
        print("LINE", kind, rank, joins, "source", sorted(set(p[:, 3].astype(int))), "from", p[0, :2].round(), "to", p[-1, :2].round(),
              "depth %.0f to %.0f, climbs %.1f m" % (d[0], d[-1], sum(max(0, y - z) for y, z in zip(d, d[1:]))))
        segs[kind] += [(x, y) for x, y in zip(q, q[1:]) if x[2] is not None and y[2] is not None]
    print("points off the water", off)
    for kind, px, rgb in (("main", 5.0, (1., .55, .08)), ("branch", 2.8, (1., .74, .30))):
        if segs[kind]:
            draw(kind, np.array(segs[kind], float), px, rgb, 2.0)

sun = bpy.data.lights.new("sun", "SUN")
sun.energy, sun.angle, sun.color = C.get("sun", 4.2), math.radians(1.5), (1.0, .93, .82)
sun.use_shadow = C.get("cast_shadows", True)  # off: slopes are still shaded by the sun, nothing throws a shadow
sun_ob = bpy.data.objects.new("sun", sun)
sun_ob.rotation_euler = Vector([math.sin(math.radians(C["sun_from"])) * math.cos(math.radians(C.get("sun_height", 32))),
                               math.cos(math.radians(C["sun_from"])) * math.cos(math.radians(C.get("sun_height", 32))),
                               math.sin(math.radians(C.get("sun_height", 32)))]).to_track_quat("Z", "Y").to_euler()
bpy.context.collection.objects.link(sun_ob)
world = bpy.data.worlds.new("w")
scene.world = world
world.use_nodes = True
n_, l_ = world.node_tree.nodes, world.node_tree.links.new
n_.clear()
seen, lamp, path, mix, end = (n_.new("ShaderNode" + k) for k in ("Background", "Background", "LightPath", "MixShader", "OutputWorld"))
seen.inputs[0].default_value = (.012, .017, .025, 1)
lamp.inputs[0].default_value, lamp.inputs[1].default_value = (.55, .75, 1., 1), .55
l_(path.outputs["Is Camera Ray"], mix.inputs[0])
l_(lamp.outputs[0], mix.inputs[1]), l_(seen.outputs[0], mix.inputs[2]), l_(mix.outputs[0], end.inputs[0])
r.image_settings.file_format, r.filepath = "PNG", out
bpy.ops.render.render(write_still=True)
