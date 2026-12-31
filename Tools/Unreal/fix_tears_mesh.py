"""Give the sobbing stone's tears UVs that run down the fall, and round them off.

    blender.exe --background --factory-startup --python fix_tears_mesh.py -- <tears.fbx> <out.fbx>

V is the distance down the front of the water, U the distance across it (1 UV = 1 m of mesh), so with the water
material's Use Mesh UVs on, Flow Direction 90 runs down the face. U fans out where the fall widens. The back and
the underside are removed: they're against the rock, and would show through see-through water.
"""
import math
import sys

import bmesh
import bpy

src, out = sys.argv[sys.argv.index("--") + 1:][:2]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=src)
obj = next(o for o in bpy.data.objects if o.type == "MESH")
bpy.context.view_layer.objects.active = obj
obj.select_set(True)
bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
off = obj.location.copy()

bm = bmesh.new()
bm.from_mesh(obj.data)
bm.normal_update()
hidden = [f for f in bm.faces if f.normal.y > 0.8 or f.normal.z < -0.9]
bmesh.ops.delete(bm, geom=hidden, context="FACES")

# carry the hem down past the ground, so the water material draws a foam line where they meet
HEM = -0.35
low = min(v.co.z for v in bm.verts)
hem = [e for e in bm.edges if e.is_boundary and all(v.co.z < low + 0.05 for v in e.verts)]
for v in {v for v in bmesh.ops.extrude_edge_only(bm, edges=hem)["geom"] if isinstance(v, bmesh.types.BMVert)}:
    v.co.z = HEM - off.z

SPLIT = 1.9   # above this height it's two streams, below it one fall


def world(v):
    return v.co + off


def side(p):
    return 0 if p.z < SPLIT else (-1 if p.x < 0 else 1)


# the front profile, top to bottom, and each row's left and right edge
rows = {}
for v in bm.verts:
    p = world(v)
    rows.setdefault(side(p), []).append(p)


def table(points, tolerance=0.08):
    """[(z, front y, centre x, half width)], one per row of vertices"""
    result, group = [], []
    for p in sorted(points, key=lambda p: -p.z) + [None]:
        if group and (p is None or group[0].z - p.z > tolerance):
            xs = [q.x for q in group]
            result.append((sum(q.z for q in group) / len(group), min(q.y for q in group),
                           (min(xs) + max(xs)) / 2, (max(xs) - min(xs)) / 2))
            group = []
        if p is not None:
            group.append(p)
    return result


tables = {s: table(p) for s, p in rows.items()}


def at(s, z):
    t = tables[s]
    if z >= t[0][0]:
        return t[0]
    for a, b in zip(t, t[1:]):
        if z >= b[0]:
            k = (a[0] - z) / (a[0] - b[0])
            return tuple(x + (y - x) * k for x, y in zip(a, b))
    return t[-1]


profile = [(r[0], r[1]) for r in tables[-1] + tables[0]]
length = [0.0]
for a, b in zip(profile, profile[1:]):
    length.append(length[-1] + math.dist(a, b))


def down(z):
    if z >= profile[0][0]:
        return profile[0][0] - z
    for i, (a, b) in enumerate(zip(profile, profile[1:])):
        if z >= b[0]:
            return length[i] + (length[i + 1] - length[i]) * (a[0] - z) / (a[0] - b[0])
    return length[-1] + profile[-1][0] - z


top_half = tables[0][0][3]
uv = bm.loops.layers.uv.active
for f in bm.faces:
    for loop in f.loops:
        p = world(loop.vert)
        s = side(p)
        _, front, centre, half = at(s, p.z)
        x = p.x - centre
        u = x * math.sqrt(top_half / half) if s == 0 else s * 0.3 + x
        depth = p.y - front
        if depth > 0.04:                       # the sides carry on outwards from the front
            u += math.copysign(depth, x)
        loop[uv].uv = (u + 2, 1 - down(p.z))   # Unreal flips V, so there it grows downwards

crease = bm.edges.layers.float.get("crease_edge") or bm.edges.layers.float.new("crease_edge")
for e in bm.edges:
    if e.is_boundary:
        e[crease] = 0.8                        # keep the outline where it meets the rock
for f in bm.faces:
    f.smooth = True
bm.to_mesh(obj.data)
bm.free()
for name in ("sharp_edge", "custom_normal"):
    if name in obj.data.attributes:
        obj.data.attributes.remove(obj.data.attributes[name])

sub = obj.modifiers.new("Round", "SUBSURF")
sub.levels = sub.render_levels = 2
bpy.ops.object.modifier_apply(modifier=sub.name)
mesh = obj.data
stretched = sum(1 for p in mesh.polygons if p.area > 1e-6 and
                abs(sum(mesh.uv_layers.active.data[a].uv.cross(mesh.uv_layers.active.data[b].uv)
                        for a, b in zip(p.loop_indices, list(p.loop_indices[1:]) + [p.loop_indices[0]]))) / 2 < p.area * 0.05)
v = [d.uv.y for d in mesh.uv_layers.active.data]
print("TEARS: %d polygons, %d squashed in UV space, V covers %.2f m, removed %d hidden faces"
      % (len(mesh.polygons), stretched, max(v) - min(v), len(hidden)))
bpy.ops.export_scene.fbx(filepath=out, use_selection=True, mesh_smooth_type="FACE", add_leaf_bones=False, bake_anim=False)
