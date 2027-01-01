"""One 3D world for the navigation film: a charted place as a flat S-52 map that becomes a seabed.

Run inside Blender 5 (EEVEE). A shot script builds a Place, then for every frame sets heights, colours, lines and the camera.
Lines and dots are camera-facing meshes, so they keep their width on screen. Labels are written as screen positions for titles.py.
Colours come from style.py only.
"""
import hashlib
import json
import math
import os
import shutil
import struct
import sys

sys.path += [os.path.dirname(os.path.abspath(__file__))]
import bpy
import numpy as np
from mathutils import Matrix, Vector

from style import CONF, FT, WORLD, WORLD_DEPTH

W, H, FPS = 1920, 1080, 30
U = 1e-3  # scene units per metre


def lin(h):
    c = [int(h[i:i + 2], 16) / 255 for i in (1, 3, 5)]
    return tuple(((v + .055) / 1.055) ** 2.4 if v > .04045 else v / 12.92 for v in c)


def ease(t, a=0., b=1.):
    t = np.clip((t - a) / (b - a), 0, 1)
    return t * t * t * (t * (6 * t - 15) + 10)


def load_glb(path):
    """Vertices (x east, y north, z up, m), faces, and the named attributes of the program's surface."""
    b = open(path, 'rb').read()
    n = struct.unpack('<I', b[12:16])[0]
    j, data = json.loads(b[20:20 + n]), b[28 + n:]

    def acc(i):
        a = j['accessors'][i]
        v = j['bufferViews'][a['bufferView']]
        d = {5126: '<f4', 5125: '<u4', 5121: 'u1', 5123: '<u2'}[a['componentType']]
        k = {'SCALAR': 1, 'VEC3': 3}[a['type']]
        st, o = v.get('byteStride'), v.get('byteOffset', 0) + a.get('byteOffset', 0)
        sz = np.dtype(d).itemsize * k
        if st and st != sz:
            r = np.lib.stride_tricks.as_strided(np.frombuffer(data, 'u1', offset=o), (a['count'], sz), (st, 1)).copy().view(d)
        else:
            r = np.frombuffer(data, d, a['count'] * k, o)
        return r.reshape(-1, k) if k > 1 else r.ravel()
    p = j['meshes'][0]['primitives'][0]
    P = acc(p['attributes']['POSITION'])
    V = np.c_[P[:, 0], -P[:, 2], P[:, 1]].astype(float)
    F = acc(p['indices']).reshape(-1, 3).astype(int) if 'indices' in p else np.arange(len(V)).reshape(-1, 3)
    u, first, inv = np.unique(np.round(V * [100, 100, 1000]).astype(np.int64), axis=0, return_index=True, return_inverse=True)
    at = {k: acc(i)[first] for k, i in p['attributes'].items() if k not in ('POSITION',)}
    F = inv.ravel()[F]
    return V[first], F[(F[:, 0] != F[:, 1]) & (F[:, 1] != F[:, 2]) & (F[:, 0] != F[:, 2])], at


def interpolate(V, F, P):
    """Height of a TIN at the points P; nan outside. A bucket grid keeps it quick."""
    q = V[F]
    e1, e2 = q[:, 1, :2] - q[:, 0, :2], q[:, 2, :2] - q[:, 0, :2]
    det = e1[:, 0] * e2[:, 1] - e1[:, 1] * e2[:, 0]
    q, e1, e2, det = (a[np.abs(det) > 1e-9] for a in (q, e1, e2, det))
    g = 60.
    lo = np.floor(q[..., :2].min(1) / g).astype(int)
    hi = np.floor(q[..., :2].max(1) / g).astype(int)
    cell = {}
    for i, (a, b) in enumerate(zip(lo, hi)):
        for x in range(a[0], b[0] + 1):
            for y in range(a[1], b[1] + 1):
                cell.setdefault((x, y), []).append(i)
    z = np.full(len(P), np.nan)
    key = np.floor(P / g).astype(int)
    order = np.lexsort(key.T)
    cuts = np.flatnonzero(np.any(np.diff(key[order], axis=0), axis=1)) + 1
    for grp in np.split(order, cuts):
        c = cell.get(tuple(key[grp[0]]))
        if c is None:
            continue
        for s in range(0, len(grp), 400):
            idx = grp[s:s + 400]
            d = P[idx, None] - q[c, 0, :2][None]
            u = (d[..., 0] * e2[c, 1] - d[..., 1] * e2[c, 0]) / det[c]
            v = (e1[c, 0] * d[..., 1] - e1[c, 1] * d[..., 0]) / det[c]
            m = np.minimum(np.minimum(u, v), 1 - u - v)
            k = m.argmax(1)
            r = np.arange(len(idx))
            ok = m[r, k] > -1e-4
            t = np.array(c)[k]
            z[idx[ok]] = (q[t, 0, 2] + u[r, k] * (q[t, 1, 2] - q[t, 0, 2]) + v[r, k] * (q[t, 2, 2] - q[t, 0, 2]))[ok]
    return z


def slice_level(V, F, z, level):
    """Segments of the surface at a level: the same cut as the program's isobaths."""
    h = z[F] - level + 1e-6
    out = []
    for i in range(3):
        a, b, c = i, (i + 1) % 3, (i + 2) % 3
        s = ((h[:, a] > 0) != (h[:, b] > 0)) & ((h[:, a] > 0) != (h[:, c] > 0))
        A, B, D = (V[F[s, k], :2] for k in (a, b, c))
        za, zb, zc = (h[s, k][:, None] for k in (a, b, c))
        out.append(np.stack([A + (B - A) * za / (za - zb), A + (D - A) * za / (za - zc)], 1))
    return np.concatenate(out)


def material(name, blended=False):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    m.surface_render_method = 'BLENDED' if blended else 'DITHERED'
    t = m.node_tree
    t.nodes.clear()
    return m, t


class Nodes:
    def __init__(self, t):
        self.t = t

    def new(self, kind, **set_):
        n = self.t.nodes.new('ShaderNode' + kind)
        for k, v in set_.items():
            setattr(n, k, v)
        return n

    def link(self, a, b):
        self.t.links.new(a, b)

    def attr(self, name, out='Fac'):
        return self.new('Attribute', attribute_name=name).outputs[out]

    def ramp(self, src, stops):
        r = self.new('ValToRGB')
        e = r.color_ramp.elements
        while len(e) < len(stops):
            e.new(.5)
        for q, (p, c) in zip(e, stops):
            q.position, q.color = p, lin(c) + (1,)
        self.link(src, r.inputs[0])
        return r.outputs[0]

    def value(self, v=0.):
        n = self.new('Value')
        n.outputs[0].default_value = v
        return n.outputs[0]

    def mix(self, f, a, b):
        n = self.new('Mix', data_type='RGBA')
        for s, v in ((0, f), (6, a), (7, b)):
            self.link(v, n.inputs[s]) if hasattr(v, 'links') else setattr(n.inputs[s], 'default_value', v)
        return n.outputs[2]

    def math(self, op, a, b):
        n = self.new('Math', operation=op)
        for i, v in enumerate((a, b)):
            self.link(v, n.inputs[i]) if hasattr(v, 'links') else setattr(n.inputs[i], 'default_value', v)
        return n.outputs[0]


def mesh(name, v, f, mat, smooth=False):
    me = bpy.data.meshes.new(name)
    fill(me, v, f)
    me.polygons.foreach_set('use_smooth', np.full(len(me.polygons), smooth))
    me.materials.append(mat)
    o = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(o)
    return o


def fill(me, v, f):
    me.clear_geometry()
    k = f.shape[1]
    me.vertices.add(len(v))
    me.vertices.foreach_set('co', v.astype('f4').ravel())
    me.loops.add(f.size)
    me.loops.foreach_set('vertex_index', f.astype('i4').ravel())
    me.polygons.add(len(f))
    me.polygons.foreach_set('loop_start', np.arange(0, f.size, k, dtype='i4'))
    me.update(calc_edges=True)


def put(me, name, val):
    val = np.asarray(val, 'f4')
    if val.ndim == 2:
        a = me.attributes.get(name) or me.attributes.new(name, 'FLOAT_COLOR', 'POINT')
        a.data.foreach_set('color', val.ravel())
    else:
        a = me.attributes.get(name) or me.attributes.new(name, 'FLOAT', 'POINT')
        a.data.foreach_set('value', val)


class World:
    """Scene, camera, sun, haze and the overlay of lines."""

    def __init__(self, centre, sea, sun=(-60, 42), haze=(6., 14.), samples=24):
        for o in list(bpy.data.objects):
            bpy.data.objects.remove(o)
        s = self.s = bpy.context.scene
        s.render.engine = 'BLENDER_EEVEE'
        s.render.resolution_x, s.render.resolution_y, s.render.resolution_percentage = W, H, 100
        s.eevee.taa_render_samples = samples
        s.view_settings.view_transform = 'Standard'
        s.render.image_settings.file_format = 'JPEG'
        s.render.image_settings.quality = 96
        s.render.use_overwrite = True
        self.c, self.sea = np.array(centre, float), sea
        self.haze = haze
        w = bpy.data.worlds.new('w')
        s.world = w
        w.use_nodes = True
        bg = w.node_tree.nodes['Background']
        lp = w.node_tree.nodes.new('ShaderNodeLightPath')
        mx = w.node_tree.nodes.new('ShaderNodeMix')
        mx.data_type = 'RGBA'
        mx.inputs[6].default_value = (.50, .55, .60, 1)   # light from the sky
        mx.inputs[7].default_value = lin(WORLD['haze']) + (1,)
        w.node_tree.links.new(lp.outputs['Is Camera Ray'], mx.inputs[0])
        w.node_tree.links.new(mx.outputs[2], bg.inputs[0])
        bg.inputs[1].default_value = 1.
        self.sky = mx.inputs[7]
        l = bpy.data.lights.new('sun', 'SUN')
        l.energy, l.angle = 2.2, math.radians(4)
        l.color = (1, .96, .88)
        o = self.sun = bpy.data.objects.new('sun', l)
        s.collection.objects.link(o)
        az, el = map(math.radians, sun)
        o.rotation_euler = Vector((-math.sin(az) * math.cos(el), -math.cos(az) * math.cos(el), -math.sin(el))).to_track_quat('-Z', 'Y').to_euler()
        cd = bpy.data.cameras.new('cam')
        cd.sensor_width, cd.lens, cd.clip_start, cd.clip_end = 36, 50, .005, 200
        self.cam = bpy.data.objects.new('cam', cd)
        s.collection.objects.link(self.cam)
        s.camera = self.cam
        m, t = material('ink', blended=True)
        n = Nodes(t)
        out, mixs, tr, em = n.new('OutputMaterial'), n.new('MixShader'), n.new('BsdfTransparent'), n.new('Emission')
        n.link(n.attr('col', 'Color'), em.inputs[0])
        n.link(n.attr('col', 'Alpha'), mixs.inputs[0])
        n.link(tr.outputs[0], mixs.inputs[1])
        n.link(em.outputs[0], mixs.inputs[2])
        n.link(mixs.outputs[0], out.inputs[0])
        self.ink = mesh('ink', np.zeros((4, 3)), np.array([[0, 1, 2, 3]]), m)
        self.ink.visible_shadow = False
        m, t = material('ground')
        n = Nodes(t)
        em, out = n.new('Emission'), n.new('OutputMaterial')
        n.link(n.attr('col', 'Color'), em.inputs[0])
        n.link(em.outputs[0], out.inputs[0])
        self.ground = mesh('ground', np.zeros((4, 3)), np.array([[0, 1, 2, 3]]), m)
        self.ground.hide_render = True
        self.parts, self.labels, self.gparts = [], [], []
        self.state, self.last = {}, ('', '')
        self.dry = None
        self.clip = None   # (point, normal) in metres: overlays behind it only

    def plain(self):
        """A flat chart gives its own colours: no sun, no shadows."""
        self.sun.hide_render, self.s.eevee.use_shadows, self.s.eevee.use_raytracing = True, False, False

    def dry_from(self, path, box):
        """Charted land: no computed line and no triangle edge is drawn over it."""
        self.dry, self.dry_box, self.dry_path = np.load(path), box, path

    def bank(self, xy, z, width=90.):
        """Display only: under charted land the surface rises to the level of the land within a bank of this width."""
        d = self._at(np.load(self.dry_path.replace('_dry', '_inland')), xy)
        return z * (1 - ease(d, 0, width)) * 1.

    def wet(self, xy):
        if self.dry is None:
            return np.ones(len(xy), bool)
        return ~self._at(self.dry, xy)

    def _at(self, grid, xy):
        x0, x1, y0, y1 = self.dry_box
        h, w_ = grid.shape
        i = np.clip(((xy[:, 0] - x0) / (x1 - x0) * w_).astype(int), 0, w_ - 1)
        j = np.clip(((xy[:, 1] - y0) / (y1 - y0) * h).astype(int), 0, h - 1)
        return grid[j, i]

    def kept(self, s):
        """Segments (n,2,2) in metres on the far side of the cut, trimmed exactly at it."""
        if self.clip is None:
            return s
        p, n = self.clip
        d = (s - p) @ n
        s, d = s[(d > 0).any(1)].copy(), d[(d > 0).any(1)]
        for i in (0, 1):
            m = d[:, i] < 0
            u = (d[m, i] / (d[m, i] - d[m, 1 - i]))[:, None]
            s[m, i] += (s[m, 1 - i] - s[m, i]) * u
        return s

    def wall(self, q, z, base=-90., bands=10):
        """Cut ground under a line q with heights z: a shade darker with depth."""
        a, b = (np.array([int(WORLD[k][i:i + 2], 16) for i in (1, 3, 5)], float) for k in ('earth0', 'earth1'))
        top = self.pos(np.c_[q, z])
        lev = np.r_[0, np.geomspace(1.2, -base, bands)]
        for i in range(bands):
            c = '#%02x%02x%02x' % tuple(np.round(a + (b - a) * (i / (bands - 1)) ** .8).astype(int))
            lo, hi = self.pos(np.c_[q, z - lev[i + 1]]), self.pos(np.c_[q, z - lev[i]])
            self.gparts.append((np.stack([lo[:-1], lo[1:], hi[1:], hi[:-1]], 1).reshape(-1, 3), np.tile(lin(c) + (1,), ((len(q) - 1) * 4, 1))))
        me = self.ground.data
        v = np.concatenate([g[0] for g in self.gparts])
        fill(me, v, np.arange(len(v)).reshape(-1, 4))
        put(me, 'col', np.concatenate([g[1] for g in self.gparts]))
        me.update()
        self.ground.hide_render = self.ground.hide_viewport = False
        return top

    # -- coordinates
    def pos(self, p, flat=1.):
        p = np.asarray(p, float)
        return np.stack([(p[..., 0] - self.c[0]) * U, (p[..., 1] - self.c[1]) * U, p[..., 2] * U * self.sea * flat], -1)

    def look(self, x, y, z, dist, az, el, lens=50, roll=0.):
        """Camera at dist (km) from a point (m; z already in metres of depth), azimuth of view from north, elevation above."""
        at = Vector(self.pos([x, y, z]))
        a, e = math.radians(az), math.radians(el)
        d = Vector((math.sin(a) * math.cos(e), math.cos(a) * math.cos(e), -math.sin(e)))  # direction of view
        up = Vector((math.sin(a) * math.sin(e), math.cos(a) * math.sin(e), math.cos(e)))
        r = d.cross(up)
        M = Matrix((r, up, -d)).transposed()
        if roll:
            M = M @ Matrix.Rotation(math.radians(roll), 3, 'Z')
        self.cam.matrix_world = Matrix.Translation(at - d * dist) @ M.to_4x4()
        self.cam.data.lens = lens
        self.eye, self.R = np.array(at - d * dist), np.array(M)
        self.f = lens / 36 * W

    def project(self, p):
        q = (np.asarray(p, float) - self.eye) @ self.R
        z = -q[..., 2]
        zz = np.where(z > 1e-4, z, np.nan)
        return np.stack([W / 2 + self.f * q[..., 0] / zz, H / 2 - self.f * q[..., 1] / zz], -1), zz

    # -- overlay
    def segs(self, a, b, px, col, alpha=1., lift=.004):
        """Ribbons of px width between world points a and b (n,3)."""
        if not len(a):
            return
        a, b = np.asarray(a), np.asarray(b)
        m = (a + b) / 2 - self.eye          # only what the camera can see
        c, z = m @ self.R, np.linalg.norm(b - a, axis=1) * self.f + 60
        d = np.maximum(-c[:, 2], 1e-3)
        ok = (-c[:, 2] > -np.linalg.norm(b - a, axis=1)) & (np.abs(c[:, 0]) * self.f / d < W / 2 + z / d) & (np.abs(c[:, 1]) * self.f / d < H / 2 + z / d)
        if not ok.any():
            return
        a, b = a[ok], b[ok]
        if np.ndim(alpha):
            alpha = np.asarray(alpha)[ok]
        da, db = np.linalg.norm(a - self.eye, axis=1), np.linalg.norm(b - self.eye, axis=1)
        va, vb = (self.eye - a) / da[:, None], (self.eye - b) / db[:, None]
        d = b - a
        L = np.linalg.norm(d, axis=1)
        ok = L > 1e-9
        a, b, da, db, va, vb, d, L = (q[ok] for q in (a, b, da, db, va, vb, d, L))
        if np.ndim(alpha):
            alpha = np.asarray(alpha)[ok]
        d /= L[:, None]
        n = np.cross(d, va)
        nn = np.linalg.norm(n, axis=1)
        n /= np.maximum(nn, 1e-9)[:, None]
        wa, wb = px / self.f * da / 2, px / self.f * db / 2
        a = a + va * (da * lift)[:, None] - d * (wa * .45)[:, None]
        b = b + vb * (db * lift)[:, None] + d * (wb * .45)[:, None]
        q = np.stack([a - n * wa[:, None], b - n * wb[:, None], b + n * wb[:, None], a + n * wa[:, None]], 1)
        al = np.broadcast_to(alpha, len(a))
        keep = al > .004
        self._add(q[keep], col, al[keep])

    def path(self, p, px, col, alpha=1., lift=.004):
        p = np.asarray(p)
        self.segs(p[:-1], p[1:], px, col, alpha, lift)

    def dots(self, p, px, col, alpha=1., lift=.006, rim=None, rim_px=2.5):
        """Discs facing the camera: radius in px."""
        p = np.atleast_2d(p)
        if not len(p):
            return
        if rim:
            self.dots(p, px + rim_px, rim, alpha, lift)
        d = np.linalg.norm(p - self.eye, axis=1)
        c = p + (self.eye - p) * lift
        r = px / self.f * d * (1 - lift)
        r = np.broadcast_to(r, len(p))
        th = np.linspace(0, 2 * np.pi, 21)
        x, y = self.R[:, 0], self.R[:, 1]
        al = np.broadcast_to(alpha, len(p))
        for i in range(0, 20, 2):
            k = [th[i], th[i + 1], th[i + 2]]
            q = [c] + [c + r[:, None] * (math.cos(t) * x + math.sin(t) * y) for t in k]
            self._add(np.stack(q, 1), col, al)

    def quads(self, q, col, alpha=1., lift=.003):
        q = np.asarray(q)
        self._add(q + (self.eye - q) * lift, col, np.broadcast_to(alpha, len(q)))

    def _add(self, q, col, al):
        if len(q):
            c = np.array(lin(WORLD.get(col, col)) + (1,))
            k = np.tile(c, (len(q) * 4, 1))
            k[:, 3] = np.repeat(al, 4)
            self.parts.append((q.reshape(-1, 3), k))

    def label(self, text, p, style='num', alpha=1., dx=0, dy=0):
        """Text at a world point; drawn by titles.py."""
        xy, z = self.project(p)
        if alpha > .01 and np.all(np.isfinite(xy)) and -200 < xy[0] < W + 200 and 0 < xy[1] < H + 100:
            self.labels.append([text, round(float(xy[0]) + dx, 2), round(float(xy[1]) + dy, 2), style, round(float(alpha), 3)])

    def seen(self, P, limit=7.):
        """Which world points the camera sees: not behind a bank and not too far."""
        dg = bpy.context.evaluated_depsgraph_get()
        self.ink.hide_viewport = True
        dg.update()
        o = np.ones(len(P), bool)
        for i, p in enumerate(P):
            d = p - self.eye
            L = np.linalg.norm(d)
            if L > limit:
                o[i] = False
                continue
            hit = self.s.ray_cast(dg, Vector(self.eye), Vector(d / L), distance=L * .985)
            o[i] = not hit[0]
        self.ink.hide_viewport = False
        return o

    def render(self, out, i, picture=True):
        me = self.ink.data
        if self.parts:
            v = np.concatenate([p[0] for p in self.parts])
            fill(me, v, np.arange(len(v)).reshape(-1, 4))
            put(me, 'col', np.concatenate([p[1] for p in self.parts]))
        else:
            fill(me, np.zeros((4, 3)), np.array([[0, 1, 2, 3]]))
        self.ink.hide_render = not self.parts
        self.s.render.filepath = f'{out}/{i:05d}.jpg'
        if not picture:        # the numbers alone: the picture on disk stays
            json.dump(self.labels, open(f'{out}/{i:05d}.json', 'w'))
            self.parts, self.labels, self.gparts = [], [], []
            return
        k = hashlib.md5()      # a picture that did not change is copied, not rendered again
        for a in [a for p in self.parts for a in p] + [a for p in self.gparts for a in p] + [self.eye, self.R]:
            k.update(np.ascontiguousarray(a).tobytes())
        k.update(repr((self.f, self.sea, self.state)).encode())
        if k.hexdigest() == self.last[0] and os.path.exists(self.last[1]):
            shutil.copyfile(self.last[1], self.s.render.filepath)
        else:
            bpy.ops.render.render(write_still=True)
            self.last = k.hexdigest(), self.s.render.filepath
        json.dump(self.labels, open(f'{out}/{i:05d}.json', 'w'))
        self.parts, self.labels, self.gparts = [], [], []
        self.ground.hide_render = self.ground.hide_viewport = True


class Bed:
    """The seabed of one place: heights, colours and a cut plane are set per frame."""

    def __init__(self, w, V, F, deep, tex=None, tex_box=None, conf=None, name='bed', conf_range=(0, 1), smooth=True):
        self.w, self.V, self.F, self.deep = w, V, F, deep
        m, t = material(name)
        n = self.n = Nodes(t)
        self.u = {k: n.value(v) for k, v in dict(map=0, lit=1, conf=0, need=-1, red=0, mud=0, open=999, shut=1).items()}
        depth = n.attr('depth')
        c = n.ramp(n.attr('tone'), WORLD_DEPTH)
        land = lin(WORLD['land']) + (1,)
        shallow = n.math('MULTIPLY', n.math('LESS_THAN', depth, self.u['need']), self.u['red'])
        self.red_map = tex and os.path.exists(tex[:-4] + '_red.png')
        if self.red_map:     # only inside the depth areas that close the way
            rm = n.new('TexImage')
            rm.image = bpy.data.images.load(tex[:-4] + '_red.png')
            rm.image.colorspace_settings.name = 'Non-Color'
            ruv = n.new('CombineXYZ')
            n.link(n.attr('mu'), ruv.inputs[0])
            n.link(n.attr('mv'), ruv.inputs[1])
            n.link(ruv.outputs[0], rm.inputs[0])
            shallow = n.math('MULTIPLY', shallow, rm.outputs[0])
        c = n.mix(shallow, c, lin(WORLD['blocker']) + (1,))
        if conf is not None:
            c = n.mix(self.u['conf'], c, n.ramp(n.attr('cf'), CONF))
        # above the water level of the moment the bed is dry
        dry = n.math('MULTIPLY', n.math('LESS_THAN', depth, self.u['mud']), 1.)
        c = n.mix(dry, c, lin(WORLD['mud']) + (1,))
        if not tex:
            c = n.mix(n.math('GREATER_THAN', n.attr('land'), .999), c, land)
        if tex:
            im = n.new('TexImage')
            im.image = bpy.data.images.load(tex)
            im.interpolation = 'Cubic'
            im.extension = 'EXTEND'
            uv = n.new('CombineXYZ')
            n.link(n.attr('mu'), uv.inputs[0])
            n.link(n.attr('mv'), uv.inputs[1])
            n.link(uv.outputs[0], im.inputs[0])
            dr = n.new('TexImage')
            dr.image = bpy.data.images.load(tex[:-4] + '_dry.png')
            dr.image.colorspace_settings.name = 'Non-Color'
            dr.extension = 'EXTEND'
            n.link(uv.outputs[0], dr.inputs[0])
            # on the flat chart, water deeper than 'open' by the surface is clear
            plain = im.outputs[0]
            if self.red_map:       # the closed areas in their own chart colour while shut is 0
                plain = n.mix(n.math('MULTIPLY', rm.outputs[0], n.math('SUBTRACT', 1., self.u['shut'])), plain, lin(WORLD['depms']) + (1,))
            flat = n.mix(n.math('GREATER_THAN', depth, self.u['open']), plain, lin(WORLD['depdw']) + (1,))
            c = n.mix(n.math('MAXIMUM', self.u['map'], dr.outputs[0]), c, flat)
        d, e, mx = n.new('BsdfDiffuse'), n.new('Emission'), n.new('MixShader')
        n.link(c, d.inputs[0])
        n.link(c, e.inputs[0])
        n.link(self.u['lit'], mx.inputs[0])
        n.link(e.outputs[0], mx.inputs[1])
        n.link(d.outputs[0], mx.inputs[2])
        # haze towards the edge of the world
        cd, hz, mh = n.new('CameraData'), n.new('Emission'), n.new('MixShader')
        hz.inputs[0].default_value = lin(WORLD['haze']) + (1,)
        mr = n.new('MapRange', interpolation_type='SMOOTHSTEP')
        self.hz = mr
        mr.inputs[1].default_value, mr.inputs[2].default_value = w.haze
        n.link(cd.outputs['View Distance'], mr.inputs[0])
        n.link(mr.outputs[0], mh.inputs[0])
        n.link(mx.outputs[0], mh.inputs[1])
        n.link(hz.outputs[0], mh.inputs[2])
        # the cut plane: everything on the near side is gone
        tr, mc, out = n.new('BsdfTransparent'), n.new('MixShader'), n.new('OutputMaterial')
        n.link(n.math('LESS_THAN', n.attr('side'), 0.), mc.inputs[0])
        n.link(mh.outputs[0], mc.inputs[1])
        n.link(tr.outputs[0], mc.inputs[2])
        n.link(mc.outputs[0], out.inputs[0])
        self.o = mesh(name, w.pos(V), F, m, smooth=smooth)
        me = self.me = self.o.data
        put(me, 'cf', np.ones(len(V)) if conf is None else np.clip((conf - conf_range[0]) / (conf_range[1] - conf_range[0]), 0, 1))
        if tex:
            x0, x1, y0, y1 = tex_box
            put(me, 'mu', (V[:, 0] - x0) / (x1 - x0))
            put(me, 'mv', (V[:, 1] - y0) / (y1 - y0))
        put(me, 'side', np.ones(len(V)))
        land_f = np.all(V[F, 2] >= -.001, axis=1)
        lv = np.ones(len(V))
        lv[np.unique(F[~land_f])] = 0
        self.land = lv
        put(me, 'land', lv)
        self.height(V[:, 2])

    def set(self, **k):
        self.w.state.setdefault(self.o.name, {}).update({a: float(v) for a, v in k.items()})
        for a, v in k.items():
            self.u[a].node.outputs[0].default_value = float(v)

    def haze(self, a, b):
        self.hz.inputs[1].default_value, self.hz.inputs[2].default_value = a, b
        self.w.state[self.o.name + ' haze'] = float(a), float(b)

    def height(self, z, flat=1.):
        key = (id(z), flat, self.w.sea)
        if key == getattr(self, 'key', None):
            return
        self.key, self.hold = key, z
        self.turn = getattr(self, 'turn', 0) + 1
        self.w.state[self.o.name + ' z'] = self.turn
        self.z, self.flat = z, flat
        self.me.vertices.foreach_set('co', self.w.pos(np.c_[self.V[:, :2], z], flat).astype('f4').ravel())
        put(self.me, 'depth', -z)
        put(self.me, 'tone', np.clip(np.sqrt(np.maximum(-z, 0) / self.deep), 0, 1))
        self.me.update()

    def cut(self, p=None, nrm=None):
        """Hide what lies on the side of the normal; returns nothing."""
        if p is None and getattr(self, 'whole', False):
            return
        self.whole = p is None
        self.w.state[self.o.name + ' cut'] = None if p is None else tuple(np.r_[p, nrm])
        put(self.me, 'side', np.ones(len(self.V)) if p is None else (np.asarray(p) - self.V[:, :2]) @ np.asarray(nrm) * 1e-3)
        self.me.update()

    def isobaths(self, levels, px, col='iso', alpha=1., box=None, lift=.004, skip=None):
        """skip: screen x of a wipe; nothing is drawn on the step between its two surfaces."""
        F = self.F
        if box is not None:
            q = self.V[F][..., :2]
            F = F[(q[..., 0].max(1) > box[0]) & (q[..., 0].min(1) < box[1]) & (q[..., 1].max(1) > box[2]) & (q[..., 1].min(1) < box[3])]
        for l in np.atleast_1d(levels):
            s = slice_level(self.V, F, self.z, -l)
            s = self.w.kept(s[self.w.wet(s.mean(1))])
            z = np.full(s.shape[:2] + (1,), -l)
            p = self.w.pos(np.concatenate([s, z], -1), self.flat)
            if skip is not None and len(p):
                p = p[(np.abs(self.w.project(p)[0][..., 0] - skip) > 14).all(1)]
            self.w.segs(p[:, 0], p[:, 1], px, col, alpha, lift)


def plate(w, name, col, lit=1., alpha=None):
    """A plain surface material with the haze of the world."""
    m, t = material(name, blended=alpha is not None)
    n = Nodes(t)
    d, e, mx, out = n.new('BsdfDiffuse'), n.new('Emission'), n.new('MixShader'), n.new('OutputMaterial')
    for q in (d, e):
        q.inputs[0].default_value = lin(WORLD.get(col, col)) + (1,)
    mx.inputs[0].default_value = lit
    n.link(e.outputs[0], mx.inputs[1])
    n.link(d.outputs[0], mx.inputs[2])
    cd, hz, mh = n.new('CameraData'), n.new('Emission'), n.new('MixShader')
    hz.inputs[0].default_value = lin(WORLD['haze']) + (1,)
    mr = n.new('MapRange', interpolation_type='SMOOTHSTEP')
    mr.inputs[1].default_value, mr.inputs[2].default_value = w.haze
    n.link(cd.outputs['View Distance'], mr.inputs[0])
    n.link(mr.outputs[0], mh.inputs[0])
    n.link(mx.outputs[0], mh.inputs[1])
    n.link(hz.outputs[0], mh.inputs[2])
    last = mh
    if alpha is not None:
        tr, ma = n.new('BsdfTransparent'), n.new('MixShader')
        ma.inputs[0].default_value = alpha
        n.link(tr.outputs[0], ma.inputs[1])
        n.link(mh.outputs[0], ma.inputs[2])
        last = ma
        m['alpha_node'] = ma.name
    n.link(last.outputs[0], out.inputs[0])
    return m, mr


def set_alpha(m, a):
    m.node_tree.nodes[m['alpha_node']].inputs[0].default_value = a


def track(keys, t):
    """Camera keys [(time, (values...))]: a monotone cubic through them, so the camera starts, turns and stops without a jerk."""
    T = np.array([k[0] for k in keys], float)
    Y = np.array([k[1] for k in keys], float)
    if t <= T[0]:
        return Y[0]
    if t >= T[-1]:
        return Y[-1]
    h = np.diff(T)[:, None]
    d = np.diff(Y, axis=0) / h
    m = np.zeros_like(Y)
    for i in range(1, len(T) - 1):
        a, b = d[i - 1], d[i]
        s = a * b > 0
        w1, w2 = 2 * h[i] + h[i - 1], h[i] + 2 * h[i - 1]
        m[i] = np.where(s, (w1 + w2) / (w1 / np.where(a == 0, 1, a) + w2 / np.where(b == 0, 1, b)), 0)
    i = np.searchsorted(T, t) - 1
    u = (t - T[i]) / h[i]
    return (2 * u**3 - 3 * u**2 + 1) * Y[i] + (u**3 - 2 * u**2 + u) * h[i] * m[i] + (-2 * u**3 + 3 * u**2) * Y[i + 1] + (u**3 - u**2) * h[i] * m[i + 1]


def charted(w, C, zoff=0., flat=1.):
    """World ends of the charted contour sides."""
    a = w.pos(np.c_[C[:, 0], C[:, 1], -C[:, 4]], flat)
    b = w.pos(np.c_[C[:, 2], C[:, 3], -C[:, 4]], flat)
    return a, b


def resample(P, g):
    s = np.r_[0, np.cumsum(np.hypot(*np.diff(P[:, :2], axis=0).T))]
    q = np.arange(0, s[-1], g)
    return np.stack([np.interp(q, s, P[:, k]) for k in range(P.shape[1])], 1)


def smooth_path(P, g=20., win=25):
    """A camera path: resampled and evened out. Never a line of the chart."""
    q = resample(P, g)
    k = np.hanning(win + 2)[1:-1]
    k /= k.sum()
    pad = np.concatenate([2 * q[:1] - q[win // 2:0:-1], q, 2 * q[-1:] - q[-2:-win // 2 - 1:-1]])
    return np.stack([np.convolve(pad[:, i], k, 'valid') for i in range(q.shape[1])], 1)
