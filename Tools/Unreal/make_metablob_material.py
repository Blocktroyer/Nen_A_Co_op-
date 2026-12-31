"""Import the MetaBlob meshes and build M_MetaBlob and MI_MetaBlob_BubblingWater, in /Game/VFX/MetaBlobs.

Run with the editor closed, after make_metablob_meshes.py (METABLOB_FBX = the folder it wrote to):
    UnrealEditor.exe Nen.uproject -ExecutePythonScript="<path>/make_metablob_material.py" -unattended -nosplash
Re-running rebuilds the material and keeps the settings of an MI_MetaBlob_* that already exists.

The particle system drives two dynamic parameters: Evaporate (0 = whole, 1 = gone) and Seed (varies the pattern).
Holes open at the middle of each Voronoi cell and widen until only a web of foam is left, then nothing.
"""
import os

import unreal

ROOT = "/Game/VFX/MetaBlobs"
lib = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
P = unreal.MaterialProperty

if lib.does_asset_exist(ROOT + "/M_MetaBlob"):
    mat = lib.load_asset(ROOT + "/M_MetaBlob")
    mel.delete_all_material_expressions(mat)
else:
    mat = tools.create_asset("M_MetaBlob", ROOT, unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
mat.set_editor_property("two_sided", True)
mat.set_editor_property("used_with_niagara_mesh_particles", True)


def node(cls, x, y, **props):
    n = mel.create_material_expression(mat, getattr(unreal, "MaterialExpression" + cls), x, y)
    for k, v in props.items():
        n.set_editor_property(k, v)
    return n


def link(source, target, pin, output=""):
    if not mel.connect_material_expressions(source, output, target, pin):
        raise RuntimeError("could not connect " + pin)


row = 0


def param(cls, name, value, group, order, desc, **extra):
    global row
    row += 1
    return node(cls, -1500, 200 + row * 110, parameter_name=name, default_value=value, group=group, sort_priority=order, desc=desc, **extra)


def scalar(name, value, group, order, desc, low=0.0, high=1.0):
    return param("ScalarParameter", name, value, group, order, desc, slider_min=low, slider_max=high)


def color(name, rgb, group, order, desc):
    return param("VectorParameter", name, unreal.LinearColor(*rgb, 1), group, order, desc)


def custom(code, inputs, out_type, desc, x, y, outputs=()):
    n = node("Custom", x, y, code=code, output_type=out_type, description=desc)
    pins = []
    for name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    n.set_editor_property("inputs", pins)
    extra = []
    for name, kind in outputs:
        o = unreal.CustomOutput()
        o.set_editor_property("output_name", name)
        o.set_editor_property("output_type", kind)
        extra.append(o)
    n.set_editor_property("additional_outputs", extra)
    for name, source in inputs.items():
        link(source[0], n, name, source[1]) if isinstance(source, tuple) else link(source, n, name)
    return n


F1, F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3
xy, zz = node("TextureCoordinate", -1500, -300, coordinate_index=0), node("TextureCoordinate", -1500, -200, coordinate_index=1)
time = node("Time", -1500, -100)
dyn = node("DynamicParameter", -1500, 0, param_names=["Evaporate", "Seed", "Unused 1", "Unused 2"],
           default_value=unreal.LinearColor(0, 0, 0, 0))
fresnel = node("Fresnel", -1500, 150, exponent=3.0, base_reflect_fraction=0.0)

surface = custom("""
struct FBlob
{
    float3 Hash(float3 p)
    {
        p = frac(p * float3(0.1031, 0.1030, 0.0973));
        p += dot(p, p.yxz + 33.33);
        return frac((p.xxy + p.yxx) * p.zyx);
    }
    // distance to the middle of the nearest Voronoi cell
    float Cell(float3 p, float t)
    {
        float3 i = floor(p), f = frac(p);
        float best = 8;
        for (int z = -1; z <= 1; z++)
        for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++)
        {
            float3 c = float3(x, y, z);
            float3 d = c + 0.5 + 0.35 * sin(t + 6.2831 * Hash(i + c + 50)) - f;
            best = min(best, dot(d, d));
        }
        return sqrt(best);
    }
} B;
float3 L = float3(XY - 0.5, Z.x - 0.5);
float3 Q = L * Cells + Seed * 37.7;
float D = B.Cell(Q, T * Drift) + (B.Cell(Q * 2.3 + 9.1, T * Drift) - 0.5) * Ragged;
float Front = lerp(-0.4, 1.25, saturate(Evap));          // cells closer to their middle than this are gone
float Left = D - Front;
Mask = Evap <= 0.001 ? 1 : (Evap >= 0.999 ? 0 : saturate(Left / max(fwidth(Left), 0.0001) + 0.5));
float Edge = Evap <= 0.001 ? 0 : 1 - smoothstep(Rim * 0.8, Rim, Left);
float Up = smoothstep(-0.45, 0.45, L.z);
float3 C = lerp(Low, High, Up);
float Shine = smoothstep(0.35, 0.45, Fres) * FresOn;      // a crisp light outline, like a drawn bubble
Foam = saturate(max(Edge, Shine));
C = lerp(C, FoamCol, Foam);
return C;
""", {
    "XY": xy, "Z": zz, "T": time, "Evap": (dyn, "R"), "Seed": (dyn, "G"), "Fres": fresnel,
    "High": color("Top Color", (0.75, 0.75, 0.78), "1 - Colors", 0, "Colour at the top of the blob"),
    "Low": color("Bottom Color", (0.40, 0.40, 0.45), "1 - Colors", 1, "Colour at the bottom of the blob"),
    "FoamCol": color("Edge Color", (1.0, 1.0, 1.0), "1 - Colors", 2, "Colour of the outline and of the edges of the holes"),
    "FresOn": scalar("Outline Amount", 0.6, "1 - Colors", 3, "Light outline round the blob. 0 = off"),
    "Cells": scalar("Voronoi Cells", 4.0, "2 - Evaporate", 0, "Cells across the blob: higher = more, smaller holes", 1, 12),
    "Ragged": scalar("Raggedness", 0.2, "2 - Evaporate", 1, "0 = round holes, higher = rougher"),
    "Rim": scalar("Edge Width", 0.16, "2 - Evaporate", 2, "Width of the coloured edge round each hole", 0.01, 0.6),
    "Drift": scalar("Voronoi Speed", 0.5, "2 - Evaporate", 3, "How fast the cells move", 0, 4),
}, F3, "Blob colour and evaporation", -700, 200, (("Mask", F1), ("Foam", F1)))

wobble = custom("""float3 L = float3(XY - 0.5, Z.x - 0.5);
float3 w = sin(L.yzx * Lumps + T * Speed * float3(1, 1.3, 0.8) + Seed * 40);
return L * dot(w, 0.3333) * Amount * 100;""", {
    "XY": xy, "Z": zz, "T": time, "Seed": (dyn, "G"),
    "Amount": scalar("Wobble Amount", 0.18, "3 - Wobble", 0, "How much the blob squashes about, as a share of its size", 0, 0.6),
    "Speed": scalar("Wobble Speed", 4.0, "3 - Wobble", 1, "How fast it squashes", 0, 20),
    "Lumps": scalar("Wobble Detail", 6.0, "3 - Wobble", 2, "Higher = smaller lumps", 1, 20),
}, F3, "Wobble", -700, 900)
S, D = unreal.MaterialVectorCoordTransformSource, unreal.MaterialVectorCoordTransform
source = getattr(S, "TRANSFORMSOURCE_INSTANCE", None) or S.TRANSFORMSOURCE_LOCAL
world = node("Transform", -350, 900, transform_source_type=source, transform_type=D.TRANSFORM_WORLD)
link(wobble, world, "")

rough = scalar("Roughness", 0.25, "4 - Surface", 0, "Low = sharp sun glints")
spec = scalar("Reflections", 0.4, "4 - Surface", 1, "Strength of glints and reflections")
glow_amount = scalar("Glow", 0.0, "4 - Surface", 2, "Lights the blob itself, for shade and caves", 0, 5)
glow = node("Multiply", -300, 600)
link(surface, glow, "A")
link(glow_amount, glow, "B")
for src, pin, prop in ((surface, "", P.MP_BASE_COLOR), (surface, "Mask", P.MP_OPACITY_MASK), (glow, "", P.MP_EMISSIVE_COLOR),
                       (rough, "", P.MP_ROUGHNESS), (spec, "", P.MP_SPECULAR), (world, "", P.MP_WORLD_POSITION_OFFSET)):
    if not mel.connect_material_property(src, pin, prop):
        raise RuntimeError("could not connect %s" % prop)
mel.recompile_material(mat)
lib.save_loaded_asset(mat, False)

if not lib.does_asset_exist(ROOT + "/MI_MetaBlob_BubblingWater"):
    mi = tools.create_asset("MI_MetaBlob_BubblingWater", ROOT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, mat)
    # lighter than MI_Tears, so the bubbles stand out from the water
    for k, v in {"Top Color": (0.62, 0.90, 0.97), "Bottom Color": (0.22, 0.62, 0.82), "Edge Color": (0.92, 0.97, 1.0)}.items():
        mel.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(*v, 1))
    for k, v in {"Outline Amount": 0.85, "Voronoi Cells": 3.2, "Raggedness": 0.08, "Edge Width": 0.2, "Wobble Amount": 0.25,
                 "Wobble Speed": 6, "Roughness": 0.1, "Reflections": 0.5, "Glow": 0.25}.items():
        mel.set_material_instance_scalar_parameter_value(mi, k, v)
    lib.save_loaded_asset(mi, False)

folder = os.environ.get("METABLOB_FBX")
if folder:
    tasks = []
    for n in range(1, 5):
        t = unreal.AssetImportTask()
        name = "SM_MetaBlob_%02d" % n
        for k, v in dict(filename=os.path.join(folder, name + ".fbx"), destination_path=ROOT, destination_name=name, automated=True,
                         replace_existing=True, save=False).items():
            t.set_editor_property(k, v)
        tasks.append(t)
    tools.import_asset_tasks(tasks)
    for n in range(1, 5):
        mesh = lib.load_asset(ROOT + "/SM_MetaBlob_%02d" % n)
        nanite = mesh.get_editor_property("nanite_settings")
        nanite.set_editor_property("enabled", False)
        mesh.set_editor_property("nanite_settings", nanite)
        mesh.set_material(0, mat)
        lib.save_loaded_asset(mesh, False)
        unreal.log("BLOB: %s size %s, %d UV sets" % (mesh.get_name(), mesh.get_bounding_box().max - mesh.get_bounding_box().min,
                                                      unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).get_num_uv_channels(mesh, 0)))
unreal.log("BLOB: done %s" % lib.list_assets(ROOT))
