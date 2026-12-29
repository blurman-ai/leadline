"""Compute a pure membrane (Laplacian, 'rubber sheet') heightfield on the exact same TIN
topology and pinned chart vertices as Leadline's tensioned biharmonic surface ('metal plate')
for the #259 film visual demo.

Demo/plotting helper only — never modifies pipeline code or product output.
"""
import os
import sys
import numpy as np
import scipy.sparse as sp
import scipy.sparse.linalg as spla

scene_path, out_path = sys.argv[1], sys.argv[2]
D = np.load(scene_path)
v_plate = D["v_on"].copy()
f = D["f_on"].copy()
snd = D["snd"]
iso_pts = D["iso"].reshape(-1, 2)
shore_pts = D["shore"].reshape(-1, 2)
n = len(v_plate)

# Identify pinned vertices: boundary edges, zero-depth shore, soundings, and charted contours
e = np.concatenate([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]])
_, first, count = np.unique(np.sort(e, 1), axis=0, return_index=True, return_counts=True)
bnd_verts = np.unique(e[first[count == 1]])

pinned = np.zeros(n, dtype=bool)
pinned[bnd_verts] = True
pinned[v_plate[:, 2] <= 0.05] = True

# Match chart soundings (exact XY)
from scipy.spatial import cKDTree
tree = cKDTree(v_plate[:, :2])
d_snd, idx_snd = tree.query(snd[:, :2], k=1)
pinned[idx_snd[d_snd < 1.0]] = True

# Match charted contour vertices
d_iso, idx_iso = tree.query(iso_pts, k=1)
pinned[idx_iso[d_iso < 1.0]] = True

# Match shoreline vertices
d_sh, idx_sh = tree.query(shore_pts, k=1)
pinned[idx_sh[d_sh < 1.0]] = True

# Compute positive edge weights (cotangent clamped to >= 0.05 for guaranteed M-matrix stability)
v0 = v_plate[f[:, 0], :2]
v1 = v_plate[f[:, 1], :2]
v2 = v_plate[f[:, 2], :2]

def cot_weight(a, b, c):
    u = b - a
    w = c - a
    dot = (u * w).sum(axis=1)
    cross = np.abs(u[:, 0] * w[:, 1] - u[:, 1] * w[:, 0])
    return np.clip(dot / np.maximum(cross, 1e-6), 0.02, 50.0)

w0 = cot_weight(v0, v1, v2)  # opposite (1, 2)
w1 = cot_weight(v1, v2, v0)  # opposite (2, 0)
w2 = cot_weight(v2, v0, v1)  # opposite (0, 1)

rows = np.concatenate([f[:, 1], f[:, 2], f[:, 2], f[:, 0], f[:, 0], f[:, 1]])
cols = np.concatenate([f[:, 2], f[:, 1], f[:, 0], f[:, 2], f[:, 1], f[:, 0]])
vals = np.concatenate([w0, w0, w1, w1, w2, w2])

W = sp.coo_matrix((vals, (rows, cols)), shape=(n, n)).tocsr()
deg = np.asarray(W.sum(axis=1)).ravel()
L = sp.diags(deg) - W

free_idx = np.where(~pinned)[0]
pin_idx = np.where(pinned)[0]

L_ff = L[free_idx][:, free_idx].tocsc()
rhs = -L[free_idx][:, pin_idx].dot(v_plate[pin_idx, 2])
z_mem = v_plate[:, 2].copy()
z_mem[free_idx] = spla.spsolve(L_ff, rhs)

diff = np.abs(z_mem - v_plate[:, 2])
print(f"TIN verts: {n}, pinned: {pinned.sum()}, free: {len(free_idx)}")
print(f"Max |membrane - plate|: {diff.max():.2f} m, p95: {np.quantile(diff, 0.95):.2f} m, mean: {diff.mean():.2f} m")

v_mem = v_plate.copy()
v_mem[:, 2] = z_mem
os.makedirs(os.path.dirname(out_path), exist_ok=True)
np.savez_compressed(out_path, v_mem=v_mem, v_plate=v_plate, pinned=pinned)
print("WROTE", out_path)
