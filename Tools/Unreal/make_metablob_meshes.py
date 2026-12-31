"""Make the merged-sphere blobs that the MetaBlob particles use.

    blender.exe --background --factory-startup --python make_metablob_meshes.py -- <output folder>

Writes SM_MetaBlob_01..04.fbx, each a handful of metaballs melted into one surface and scaled to fit 1 m. The UVs hold
each point's position inside the blob (UV0 = X,Y; UV1 = Z), which M_MetaBlob uses for its 3D noise.
"""
import math
import os
import random
import sys

import bpy

out = sys.argv[sys.argv.index("--") + 1]
os.makedirs(out, exist_ok=True)
BLOBS = {"01": (3, 5), "02": (4, 11), "03": (5, 23), "04": (6, 42)}   # name: (small spheres round the big one, seed)

for name, (count, seed) in BLOBS.items():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    rnd = random.Random(seed)
    data = bpy.data.metaballs.new("Blob")
    data.resolution = data.render_resolution = 0.13
    data.threshold = 0.35
    data.elements.new().radius = 1.0
    for i in range(count):
        turn = (i + rnd.uniform(-0.3, 0.3)) / count * math.tau
        up = rnd.uniform(-0.35, 0.8)
        reach = rnd.uniform(0.62, 0.85)
        ball = data.elements.new()
        ball.co = (math.cos(turn) * reach * math.cos(up), math.sin(turn) * reach * math.cos(up), math.sin(up) * reach)
        ball.radius = rnd.uniform(0.45, 0.8)
    obj = bpy.data.objects.new("SM_MetaBlob_" + name, data)
    bpy.context.collection.objects.link(obj)
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    bpy.context.view_layer.update()
    bpy.ops.object.convert(target="MESH")
    obj = bpy.context.view_layer.objects.active
    mesh = obj.data
    low = [min(v.co[a] for v in mesh.vertices) for a in range(3)]
    high = [max(v.co[a] for v in mesh.vertices) for a in range(3)]
    size = max(h - l for h, l in zip(high, low))
    for v in mesh.vertices:
        v.co = [(v.co[a] - (low[a] + high[a]) / 2) / size for a in range(3)]
    xy, zz = mesh.uv_layers.new(name="LocalXY"), mesh.uv_layers.new(name="LocalZ")
    for loop in mesh.loops:
        p = mesh.vertices[loop.vertex_index].co
        xy.data[loop.index].uv = (p.x + 0.5, p.y + 0.5)
        zz.data[loop.index].uv = (p.z + 0.5, 0)
    mesh.shade_smooth()
    obj.name = mesh.name = "SM_MetaBlob_" + name
    bpy.ops.export_scene.fbx(filepath=os.path.join(out, obj.name + ".fbx"), use_selection=True, mesh_smooth_type="FACE",
                             add_leaf_bones=False, bake_anim=False)
    print("BLOB: %s, %d spheres, %d vertices, %d faces" % (obj.name, count + 1, len(mesh.vertices), len(mesh.polygons)))
