"""Frames of the demo film in Blender (EEVEE). Reads the .npz of prep.py; every position is the program's output.

Only the camera, colours, order of appearance and the vertical scale are chosen here. Lines are flat ribbons that
face the camera and keep their width in pixels, so thin ones do not flicker.

usage: blender -b -P render.py -- SCENE.npz OUTDIR STYLE FRAMES [SAMPLES]
       FRAMES is a:b (b not included) or a list 40,130,500
"""
import math
import os
import sys
import time

import bpy
import numpy as np
from mathutils import Matrix, Vector

scene_path, outdir, style, frames, *more = sys.argv[sys.argv.index("--") + 1:]
FPS, SECONDS, VSCALE, W, H = int(os.environ.get("FPS", 30)), 18.0, 10.0, 1920, 1080
REACH = 1700.0, 1700.0  # metres along the river: where the reach in view begins, and its length
D = np.load(scene_path)
CX, CY = 1700.0, 2050.0

STYLES = {
    "dark": dict(world=(.004, .006, .010), ambient=.42, sun=3.4, land=(.020, .024, .031), flat=(.020, .070, .105),
                 ramp=[(0, (.13, .23, .25)), (3.6, (.075, .25, .31)), (8, (.02, .11, .26)), (13.5, (.012, .04, .16))],
                 coast=(.45, .50, .55), iso=(.10, .50, .66), mesh=(.50, .72, .80), after=(.50, .76, .84),
                 text=(1., .80, .42), dam=(1., .10, .015), bed=(1., .62, .12), glow=1.5),
    "clean": dict(world=(.80, .81, .82), ambient=.55, sun=2.2, land=(.62, .61, .59), flat=(.50, .67, .77),
                  ramp=[(0, (.66, .76, .79)), (3.6, (.36, .58, .71)), (8, (.10, .30, .55)), (13.5, (.03, .11, .33))],
                  coast=(.06, .07, .08), iso=(.03, .20, .38), mesh=(.06, .10, .16), after=(.06, .10, .16),
                  text=(.40, .04, .08), dam=(.86, .02, .01), bed=(1., .40, .0), glow=1.),
}
S = STYLES[style]

# time, look-at x, y, z, distance, azimuth the camera looks to (0 = north, clockwise), elevation above the horizon
CAMERA = np.array([
    [0.0, 1740, 2030, 0, 3150, 0, 89.0],
    [2.8, 1740, 2030, 0, 2950, 0, 86.0],
    [5.4, 1720, 2000, -20, 2150, 14, 50.0],
    [8.4, 1720, 1880, -50, 1330, 22, 30.0],
    [11.2, 1740, 1850, -60, 1080, 4, 26.0],
    [14.2, 1690, 1900, -60, 1250, -16, 29.0],
    [18.0, 1700, 2020, -40, 2050, -6, 38.0]])


def smooth(t, a, b):
    x = np.clip((t - a) / (b - a), 0, 1)
    return x * x * (3 - 2 * x)


def camera(t):
    """Catmull-Rom through the keys: one flight without stops."""
    k = CAMERA
    i = int(np.clip(np.searchsorted(k[:, 0], t, "right") - 1, 0, len(k) - 2))
    m = np.gradient(k[:, 1:], k[:, 0], axis=0)
    m[0] = m[-1] = 0
    h = k[i + 1, 0] - k[i, 0]
    u = min(max((t - k[i, 0]) / h, 0), 1)
    v = ((2 * u**3 - 3 * u**2 + 1) * k[i, 1:] + (u**3 - 2 * u**2 + u) * h * m[i] + (3 * u**2 - 2 * u**3) * k[i + 1, 1:]
         + (u**3 - u**2) * h * m[i + 1])
    look, dist, az, el = Vector((v[0] - CX, v[1] - CY, v[2])), v[3], math.radians(v[4]), math.radians(v[5])
    back = Vector((-math.sin(az) * math.cos(el), -math.cos(az) * math.cos(el), math.sin(el)))
    up = Vector((math.sin(az) * math.sin(el), math.cos(az) * math.sin(el), math.cos(el)))
    right = up.cross(back)
    return look + back * dist, Matrix((right, up, back)).transposed()


def material(name, lit):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    n, link = m.node_tree.nodes, m.node_tree.links.new
    n.clear()
    col = n.new("ShaderNodeVertexColor")
    col.layer_name = "Col"
    if lit:
        body = n.new("ShaderNodeBsdfDiffuse")
    else:
        body = n.new("ShaderNodeEmission")
        body.inputs["Strength"].default_value = 1.0
    link(col.outputs["Color"], body.inputs["Color"])
    mix, clear, out = n.new("ShaderNodeMixShader"), n.new("ShaderNodeBsdfTransparent"), n.new("ShaderNodeOutputMaterial")
    link(col.outputs["Alpha"], mix.inputs[0])
    link(clear.outputs[0], mix.inputs[1])
    link(body.outputs[0], mix.inputs[2])
    # the chart fades into the background with distance, so its cut edges do not show
    view, far, haze, over = (n.new("ShaderNode" + k) for k in ("CameraData", "MapRange", "Emission", "MixShader"))
    far.inputs["From Min"].default_value, far.inputs["From Max"].default_value = 3300, 5600
    haze.inputs["Color"].default_value = S["world"] + (1,)
    link(view.outputs["View Distance"], far.inputs["Value"])
    link(col.outputs["Alpha"], n.new("ShaderNodeMath").inputs[0])
    fade = n[-1]
    fade.operation = "MULTIPLY"
    link(far.outputs["Result"], fade.inputs[1])
    link(fade.outputs[0], over.inputs[0])
    link(mix.outputs[0], over.inputs[1])
    link(haze.outputs[0], over.inputs[2])
    link(over.outputs[0], out.inputs[0])
    return m


class Soup:
    """Object whose separate faces are given anew for every frame."""

    def __init__(self, name, lit):
        self.ob = bpy.data.objects.new(name, bpy.data.meshes.new(name))
        self.mat = material(name, lit)
        bpy.context.collection.objects.link(self.ob)
        if not lit:
            self.ob.visible_shadow = self.ob.visible_diffuse = self.ob.visible_glossy = False

    def set(self, corners, rgba):
        """corners n x k x 3, rgba n x 4 or n x k x 4; clear faces are left out."""
        rgba = np.broadcast_to(rgba if rgba.ndim == 3 else rgba[:, None], corners.shape[:2] + (4,))
        keep = rgba[..., 3].max(1) > .004
        corners, rgba = corners[keep], rgba[keep]
        n, k = corners.shape[:2]
        old, me = self.ob.data, bpy.data.meshes.new(self.ob.name)
        me.vertices.add(n * k)
        me.vertices.foreach_set("co", corners.astype(np.float32).ravel())
        me.loops.add(n * k)
        me.loops.foreach_set("vertex_index", np.arange(n * k, dtype=np.int32))
        me.polygons.add(n)
        me.polygons.foreach_set("loop_start", np.arange(0, n * k, k, dtype=np.int32))
        me.color_attributes.new("Col", "FLOAT_COLOR", "POINT").data.foreach_set("color", rgba.astype(np.float32).ravel())
        me.materials.append(self.mat)
        me.update(calc_edges=True)
        self.ob.data = me
        bpy.data.meshes.remove(old)


def place(p, sink=1.0):
    """Chart metres and depth to the scene."""
    return np.stack([p[..., 0] - CX, p[..., 1] - CY, -p[..., 2] * VSCALE * sink], -1)


def ribbon(seg, px, cam, lift=2.0):
    """Segments n x 2 x 3 to quads that face the camera, px wide; lifted off the surface towards the eye."""
    eye, rot = np.array(cam[0]), np.array(cam[1])
    ray = eye - seg
    dist = np.linalg.norm(ray, axis=2, keepdims=True)
    seg = seg + ray / dist * lift
    side = np.cross(seg[:, 1] - seg[:, 0], ray.mean(1))
    side /= np.maximum(np.linalg.norm(side, axis=1, keepdims=True), 1e-9)
    half = np.reshape(px, (-1, 1, 1)) * .5 * (ray @ rot[:, 2])[..., None] * PIXEL * side[:, None]
    return np.stack([seg[:, 0] - half[:, 0], seg[:, 1] - half[:, 1], seg[:, 1] + half[:, 1], seg[:, 0] + half[:, 0]], 1)


def paint(rgb, alpha):
    return np.concatenate([np.broadcast_to(rgb, alpha.shape + (3,)), alpha[..., None]], -1)


def depth_colour(z):
    at = [k for k, _ in S["ramp"]]
    return np.stack([np.interp(z, at, [c[i] for _, c in S["ramp"]]) for i in range(3)], -1)


def glyphs():
    out = {}
    for text in {f"{z:g}" for z in D["snd"][:, 2]}:
        cu = bpy.data.curves.new("t", "FONT")
        cu.body, cu.align_x, cu.align_y, cu.resolution_u = text, "CENTER", "CENTER", 3
        ob = bpy.data.objects.new("t", cu)
        bpy.context.collection.objects.link(ob)
        bpy.context.view_layer.update()
        me = ob.to_mesh()
        me.calc_loop_triangles()
        co = np.array([v.co[:] for v in me.vertices])
        out[text] = co[np.array([t.vertices[:] for t in me.loop_triangles])]
        bpy.data.objects.remove(ob)
    return out


scene = bpy.context.scene
for ob in list(bpy.data.objects):
    bpy.data.objects.remove(ob)
r = scene.render
r.engine, r.resolution_x, r.resolution_y, r.resolution_percentage = "BLENDER_EEVEE", W, H, 100
r.image_settings.file_format, r.image_settings.compression = "PNG", 30
ee = scene.eevee  # Cycles of the distribution build has no GPU; EEVEE renders on it
ee.taa_render_samples = int(more[0]) if more else 64
ee.use_shadows, ee.shadow_ray_count, ee.shadow_step_count = True, 2, 8
ee.use_raytracing, ee.ray_tracing_method = True, "SCREEN"
scene.view_settings.view_transform = "Standard"
cam_data = bpy.data.cameras.new("cam")
cam_data.angle, cam_data.clip_end = math.radians(42), 30000
cam_data.shift_x = .12  # the model stands left, the captions right
PIXEL = 2 * math.tan(cam_data.angle / 2) / W
cam_ob = bpy.data.objects.new("cam", cam_data)
bpy.context.collection.objects.link(cam_ob)
scene.camera = cam_ob
sun = bpy.data.lights.new("sun", "SUN")
sun.energy, sun.angle, sun.color = S["sun"], math.radians(2.5), (1.0, .95, .88)
sun_ob = bpy.data.objects.new("sun", sun)
sun_ob.rotation_euler = (math.radians(52), 0, math.radians(-62))
bpy.context.collection.objects.link(sun_ob)
world = bpy.data.worlds.new("w")
scene.world = world
world.use_nodes = True
wn, wl = world.node_tree.nodes, world.node_tree.links.new
wn.clear()  # what the camera sees behind the model and what lights it are two colours
seen, lamp, path, mix, out = (wn.new("ShaderNode" + k) for k in
                              ("Background", "Background", "LightPath", "MixShader", "OutputWorld"))
seen.inputs[0].default_value = S["world"] + (1,)
lamp.inputs[0].default_value, lamp.inputs[1].default_value = (.75, .87, 1., 1), S["ambient"]
wl(path.outputs["Is Camera Ray"], mix.inputs[0])
wl(lamp.outputs[0], mix.inputs[1]), wl(seen.outputs[0], mix.inputs[2]), wl(mix.outputs[0], out.inputs[0])

ground, bottom, lines, words, curtain = Soup("land", True), Soup("bottom", True), Soup("lines", False), Soup("words", False), Soup("curtain", False)
land = np.concatenate([D["land"], np.zeros(D["land"].shape[:2] + (1,))], -1)
GLYPHS = glyphs()


def run(s):
    """Place of a wave in the reach: 0 where it enters, 1 where it leaves."""
    return np.clip((s - REACH[0]) / REACH[1], -.15, 1.25)


def grown(seg, g):
    """Segments shot from the first end to the second, g = 0..1."""
    return np.stack([seg[:, 0], seg[:, 0] + (seg[:, 1] - seg[:, 0]) * g[:, None]], 1)


def frame(t):
    cam = camera(t)
    cam_ob.matrix_world = Matrix.Translation(cam[0]) @ cam[1].to_4x4()
    sink, fill = smooth(t, 3.0, 5.4), 1 - smooth(t, 2.9, 4.4)
    shot = lambda s, lag=0.: 5.4 + 2.6 * run(s) + lag  # when the plain mesh reaches a place
    wave = lambda s, lag=0.: 11.0 + 3.0 * run(s) + lag  # when the bed does

    ground.set(place(land), paint(S["land"], np.ones(len(land))))

    skin, w = smooth(t, shot(D["s"], .35), shot(D["s"], .9)), smooth(t, wave(D["s"]), wave(D["s"], .55))
    z = D["z0"] * (1 - w) + D["z1"] * w
    if fill > 0:
        flat = np.concatenate([D["tri"], np.zeros(z.shape + (1,))], -1)
        bottom.set(place(flat), paint(S["flat"], np.full(len(flat), fill)))
    else:
        rgba = np.concatenate([depth_colour(z), np.broadcast_to(skin.min(1)[:, None, None], z.shape + (1,))], -1)
        bottom.set(place(np.concatenate([D["tri"], z[..., None]], -1)), rgba)

    quads, colours = [], []

    def draw(seg, px, rgb, alpha, lift):
        alpha = np.broadcast_to(np.asarray(alpha, float), len(seg))
        keep = alpha > .004
        if keep.any():
            quads.append(ribbon(seg[keep], np.broadcast_to(px, len(seg))[keep], cam, lift))
            colours.append(paint(np.array(rgb), alpha[keep]))

    coast = np.concatenate([D["coast"], np.zeros(D["coast"].shape[:2] + (1,))], -1)
    draw(place(coast), 2.2, S["coast"], .95, 2.5)
    draw(place(D["iso"], sink), 2.0, S["iso"], 1., 2.5)
    s = D["s_naive"]
    draw(grown(place(D["e_naive"]), smooth(t, shot(s), shot(s, .45))), 1.1, S["mesh"],
         .38 * smooth(t, shot(s), shot(s, .1)) * (1 - smooth(t, wave(s), wave(s, .3))), 1.6)
    s = D["s_on"]
    draw(place(D["e_on"]), 1.0, S["after"], .30 * smooth(t, wave(s, .25), wave(s, .7)), 1.6)
    s, dams = D["s_dams"], place(D["dams"])
    hot = 1 + S["glow"] * np.exp(-((t - shot(s, .45)) / .25) ** 2)
    broken = smooth(t, wave(s), wave(s, .4))
    alive = smooth(t, shot(s), shot(s, .05))
    full, mid = grown(dams, smooth(t, shot(s), shot(s, .45))), dams.mean(1)
    for end in (0, 1):  # a dam breaks in the middle and draws back to its two banks
        half = np.stack([full[:, end], full[:, end] + (np.where(broken[:, None] > 0, mid, full.mean(1)) - full[:, end])
                         * (1 - broken[:, None])], 1)
        draw(half, 2.6 + 1.2 * (hot - 1), S["dam"], alive * (broken < 1), 3.5)
    s = D["s_bed"]
    draw(place(D["bed"]), 3.2, S["bed"], smooth(t, wave(s, -.1), wave(s, .1)) * (1 - .55 * smooth(t, 15.2, 16.6)), 4.)
    # while there is no surface yet, plumb lines and curtains tie each depth to the water level above it
    air = smooth(t, 3.0, 4.0) * (1 - smooth(t, 5.9, 6.8))
    p = place(D["snd"], sink)
    top = p * [1, 1, 0]
    draw(np.stack([top, p], 1), 1.8, S["text"], .8 * air, 0.)
    draw(np.stack([p - [0, 0, 3], p + [0, 0, 3]], 1), 9., S["text"], air, 0.)
    lines.set(np.concatenate(quads), np.concatenate(colours))

    iso = place(D["iso"], sink)
    curtain.set(np.concatenate([iso, iso[:, ::-1] * [1, 1, 0]], 1), paint(np.array(S["iso"]), np.full(len(iso), .22 * air)))

    rot = np.array(cam[1])
    tris, tint = [], []
    for q, depth in zip(top + [0, 0, 1], D["snd"][:, 2]):
        ray = np.array(cam[0]) - q
        far = ray @ rot[:, 2]
        if far < 100:
            continue
        g = GLYPHS[f"{depth:g}"] * 25 * PIXEL * far
        tris.append(q + ray / np.linalg.norm(ray) * 14 + (g + np.array([0, 16 * PIXEL * far, 0]) * smooth(t, 3., 4.5)) @ rot.T)
        tint.append(np.full(len(g), .95 * (1 - smooth(t, 5.6, 6.4))))
    words.set(np.concatenate(tris), paint(np.array(S["text"]), np.concatenate(tint)))


os.makedirs(outdir, exist_ok=True)
if ":" in frames:
    a, b = map(int, frames.split(":"))
    todo = range(a, min(b, int(FPS * SECONDS)))
else:
    todo = map(int, frames.split(","))
for i in todo:
    path = os.path.join(outdir, f"{i:04d}.png")
    if os.path.exists(path):
        continue
    began = time.time()
    frame(i / FPS)
    built = time.time()
    r.filepath = path
    bpy.ops.render.render(write_still=True)
    print(f"FRAME {i} build {built - began:.1f} s, render {time.time() - built:.1f} s", flush=True)
