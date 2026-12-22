"""Builds the serpent's head (web/serpent.glb). The body is grown on the page along a curve, so only the head is a model. Run:
   blender --background --factory-startup --python scene/serpent.py -- web/serpent.glb
Head looks along +X, up is +Z, neck radius 1 at x = 0. UV: u = distance from the neck, v = turn round the axis from the belly."""
import bpy, bmesh, math, sys
from mathutils import Vector, Matrix, noise
OUT = sys.argv[sys.argv.index("--") + 1]
bpy.ops.wm.read_factory_settings(use_empty=True)
TAU = math.tau
def curve(keys, t):
    for (a, x), (b, y) in zip(keys, keys[1:]):
        if t <= b:
            s = (t - a) / (b - a); s = s * s * (3 - 2 * s); return x + (y - x) * s
    return keys[-1][1]
L = 5.0
WID = [(0, 1.0), (.10, 1.02), (.34, 1.72), (.52, 1.55), (.74, 1.04), (.90, .80), (.97, .52), (1, .0)]
TOP = [(0, 1.0), (.12, .95), (.36, 1.12), (.58, 1.10), (.78, .74), (.92, .55), (.98, .30), (1, 0)]
BOT = [(0, 1.0), (.14, .82), (.36, .80), (.60, .66), (.85, .50), (.95, .36), (1, 0)]
N, S = 72, 56
bm = bmesh.new(); uv = bm.loops.layers.uv.new("UVMap"); rows = []
for i in range(N + 1):
    t = 1 - (1 - i / N) ** 1.35 if i else 0
    w, h, b = curve(WID, t), curve(TOP, t), curve(BOT, t); row = []
    for j in range(S):
        a = TAU * j / S                       # 0 = belly, pi = crown
        c, s = -math.cos(a), math.sin(a)      # c up, s side
        e = .86                               # slightly boxy section
        y = math.copysign(abs(s) ** e, s) * w; z = math.copysign(abs(c) ** e, c) * (h if c > 0 else b)
        side, up = abs(y) / max(w, 1e-4), z
        ey = math.exp(-((t - .60) / .075) ** 2)
        z += .17 * ey * math.exp(-((side - .74) / .17) ** 2) * (c > 0)                     # brow ridge
        k = 1 - .20 * math.exp(-((t - .615) / .05) ** 2) * math.exp(-((c - .30) / .2) ** 2)  # eye socket
        k *= 1 - .10 * math.exp(-((t - .77) / .06) ** 2) * math.exp(-((c - .28) / .2) ** 2)  # pit in front of the eye
        lip = -.18 - .22 * (1 - t)
        m = math.exp(-((c - lip) / .05) ** 2) * min(1, max(0, (t - .30) / .1))              # mouth line, turned up at the corner
        k *= 1 - .10 * m
        z -= .10 * math.exp(-(side / .18) ** 2) * (c > 0) * math.exp(-((t - .50) / .2) ** 2) # furrow down the crown
        row.append(bm.verts.new((t * L, y * k, z)))
    rows.append((t, row))
for (t0, a), (t1, b) in zip(rows, rows[1:]):
    for j in range(S):
        q = (j + 1) % S
        f = bm.faces.new((a[j], b[j], b[q], a[q])); f.smooth = True
        for l, (u, v) in zip(f.loops, ((t0, j), (t1, j), (t1, j + 1), (t0, j + 1))): l[uv].uv = (u * L, v / S)
bmesh.ops.remove_doubles(bm, verts=rows[-1][1], dist=.001)
bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
def mat(name, rgb, metal, rough):
    m = bpy.data.materials.new(name); m.use_nodes = True; b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*rgb, 1); b.inputs["Metallic"].default_value = metal; b.inputs["Roughness"].default_value = rough; return m
def add(name, bm, m):
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free(); me.materials.append(m)
    o = bpy.data.objects.new(name, me); bpy.context.collection.objects.link(o)
add("Head", bm, mat("Skin", (.02, .14, .07), .3, .4))
bm = bmesh.new()
for s in (-1, 1):
    bmesh.ops.create_uvsphere(bm, u_segments=24, v_segments=14, radius=.25, matrix=Matrix.Translation((L * .612, s * .98, .36)))
for f in bm.faces: f.smooth = True
add("Eyes", bm, mat("Eye", (.75, .8, .7), 0, .08))
bm = bmesh.new()                                # nostrils
for s in (-1, 1): bmesh.ops.create_uvsphere(bm, u_segments=10, v_segments=6, radius=.07, matrix=Matrix.Translation((L * .945, s * .52, .20)))
add("Nostrils", bm, mat("Dark", (.004, .008, .006), 0, .6))
bm = bmesh.new()                                # forked tongue, its own node so it can flick
def strip(pts, r):
    prev = None
    for p, k in zip(pts, [1 - .75 * i / (len(pts) - 1) for i in range(len(pts))]):
        c = [bm.verts.new(p + Vector((0, math.cos(TAU * q / 6) * r * k * 1.6, math.sin(TAU * q / 6) * r * k))) for q in range(6)]
        if prev:
            for q in range(6): bm.faces.new((prev[q], prev[(q + 1) % 6], c[(q + 1) % 6], c[q]))
        prev = c
P = lambda t, s: Vector((L * .95 + t * 2.1, s * max(0, t - .5) ** 1.3 * 1.0, -.16 + .35 * t * t))
for s in (-1, 1): strip([P(i / 14, s) for i in range(15)], .06)
bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
add("Tongue", bm, mat("Tongue", (.05, .005, .01), 0, .4))
bpy.ops.export_scene.gltf(filepath=OUT, export_format='GLB', export_animations=False)
