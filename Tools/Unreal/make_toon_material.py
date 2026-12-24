"""Build the toon material: M_Toon and its ready-made colour versions, in /Game/Environment/Toon.

Run with the editor closed:
    UnrealEditor-Cmd.exe Nen.uproject -run=pythonscript -script="<path>/make_toon_material.py" -unattended -nosplash
Re-running rebuilds M_Toon and keeps the colours of any MI_Toon_* that already exists.

How it works: the surface normal is turned towards the sun on lit faces and side-on to it on the others, so
sunlight lands in two flat tones. It's still a normal lit material, so shadows, caves and fog all work on it.
"""
import unreal

ROOT = "/Game/Environment/Toon"
lib = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
P = unreal.MaterialProperty

if lib.does_asset_exist(ROOT + "/M_Toon"):
    mat = lib.load_asset(ROOT + "/M_Toon")
    mel.delete_all_material_expressions(mat)
else:
    mat = tools.create_asset("M_Toon", ROOT, unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property("tangent_space_normal", False)
mat.set_editor_property("used_with_nanite", True)
mat.set_editor_property("used_with_instanced_static_meshes", True)


def node(cls, x, y, **props):
    n = mel.create_material_expression(mat, getattr(unreal, "MaterialExpression" + cls), x, y)
    for k, v in props.items():
        n.set_editor_property(k, v)
    return n


def scalar(name, value, group, order, desc, x, y, low=0.0, high=1.0):
    return node("ScalarParameter", x, y, parameter_name=name, default_value=value, group=group, sort_priority=order,
                desc=desc, slider_min=low, slider_max=high)


def color(name, rgb, group, order, desc, x, y):
    return node("VectorParameter", x, y, parameter_name=name, default_value=unreal.LinearColor(*rgb, 1), group=group,
                sort_priority=order, desc=desc)


def custom(code, inputs, out_type, desc, x, y):
    n = node("Custom", x, y, code=code, output_type=out_type, description=desc)
    pins = []
    for name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    n.set_editor_property("inputs", pins)
    for name, source in inputs.items():
        if not mel.connect_material_expressions(source, "", n, name):
            raise RuntimeError("could not connect " + name)
    return n


F1, F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3
normal = node("VertexNormalWS", -1500, 0)
sun = node("SkyAtmosphereLightDirection", -1500, 120)
position = node("WorldPosition", -1500, 240)
view = node("CameraVectorWS", -1500, 360)

base = color("Main Color", (0.30, 0.33, 0.38), "1 - Colors", 0, "The colour in sunlight", -1500, 500)
shade = color("Shadow Color", (0.22, 0.30, 0.46), "1 - Colors", 1, "The colour on the side facing away from the sun", -1500, 700)
top = color("Top Color", (0.16, 0.42, 0.10), "2 - Top (grass or snow)", 0, "Colour on faces pointing up", -1500, 900)
top_on = scalar("Top Amount", 0.0, "2 - Top (grass or snow)", 1, "0 = off, 1 = full", -1500, 1100)
top_at = scalar("Top Steepness", 0.7, "2 - Top (grass or snow)", 2, "Lower = also covers steeper slopes", -1500, 1200)
edge = scalar("Shadow Position", 0.15, "3 - Shading", 0, "Higher = more of the object is in shadow", -1500, 1300, -1, 1)
soft = scalar("Shadow Softness", 0.08, "3 - Shading", 1, "Low = crisp cartoon edge, high = soft painted edge", -1500, 1400)
rim = color("Rim Color", (0.55, 0.80, 1.0), "4 - Rim light", 0, "Light outline colour", -1500, 1500)
rim_on = scalar("Rim Amount", 0.25, "4 - Rim light", 1, "0 = off", -1500, 1700)
paint = scalar("Paint Variation", 0.12, "5 - Paint", 0, "Soft light and dark patches", -1500, 1800, 0, 0.5)
size = scalar("Paint Size", 600.0, "5 - Paint", 1, "Size of the patches, in cm", -1500, 1900, 50, 5000)

band = custom("float d = dot(normalize(N), normalize(L));\nfloat s = max(Soft, 0.005);\nreturn smoothstep(Edge - s, Edge + s, d);",
              {"N": normal, "L": sun, "Edge": edge, "Soft": soft}, F1, "Sunlit or shaded", -1000, 100)

toon_normal = custom("""float3 n = normalize(N), l = normalize(L);
float3 side = n - l * dot(n, l);              // side-on to the sun: gets no direct light
side = dot(side, side) > 1e-4 ? normalize(side) : normalize(cross(l, float3(0.31, 0.95, 0.02)));
return normalize(l * Band + side * sqrt(saturate(1 - Band * Band)));""",
                     {"N": normal, "L": sun, "Band": band}, F3, "Two-tone normal", -600, 100)

noise = node("Noise", -1000, 1800, scale=1.0, quality=1, levels=2, output_min=-1.0, output_max=1.0)
scaled = node("Divide", -1200, 1800)
mel.connect_material_expressions(position, "", scaled, "A")
mel.connect_material_expressions(size, "", scaled, "B")
mel.connect_material_expressions(scaled, "", noise, "")

albedo = custom("""float up = smoothstep(TopAt - 0.06, TopAt + 0.06, normalize(N).z) * TopOn;
float3 lit = lerp(Main, Top, up);
float3 c = lerp(lerp(Shade, lit, 0.15), lit, Band);
c *= 1 + Patch * Paint;
float r = smoothstep(0.55, 0.85, 1 - saturate(dot(normalize(N), normalize(V)))) * RimOn;
return saturate(lerp(c, RimCol, r));""",
                {"N": normal, "V": view, "Band": band, "Main": base, "Shade": shade, "Top": top, "TopOn": top_on, "TopAt": top_at,
                 "Patch": noise, "Paint": paint, "RimCol": rim, "RimOn": rim_on}, F3, "Toon colour", -600, 600)

mel.connect_material_property(albedo, "", P.MP_BASE_COLOR)
mel.connect_material_property(toon_normal, "", P.MP_NORMAL)
mel.connect_material_property(node("Constant", -600, 1000, r=1.0), "", P.MP_ROUGHNESS)
mel.connect_material_property(node("Constant", -600, 1100, r=0.0), "", P.MP_SPECULAR)
mel.recompile_material(mat)
lib.save_loaded_asset(mat, False)

LOOKS = {
    "Rock": dict(c={"Main Color": (0.30, 0.33, 0.38), "Shadow Color": (0.22, 0.30, 0.46)}),
    "Grass": dict(c={"Main Color": (0.25, 0.27, 0.30), "Shadow Color": (0.17, 0.31, 0.33), "Top Color": (0.20, 0.50, 0.12)},
                  s={"Top Amount": 1, "Top Steepness": 0.6, "Shadow Softness": 0.25, "Paint Variation": 0.2, "Rim Amount": 0.1}),
    "Snow": dict(c={"Main Color": (0.42, 0.56, 0.74), "Shadow Color": (0.34, 0.50, 0.72), "Top Color": (0.90, 0.95, 1.0)},
                 s={"Top Amount": 1, "Top Steepness": 0.55, "Paint Size": 8000}),
    "Cloud": dict(c={"Main Color": (0.95, 0.96, 1.0), "Shadow Color": (0.50, 0.60, 0.78), "Rim Color": (1, 1, 1)},
                  s={"Shadow Softness": 0.6, "Shadow Position": 0.0, "Paint Variation": 0.04, "Paint Size": 4000, "Rim Amount": 0.4}),
}
for name, look in LOOKS.items():
    path = ROOT + "/MI_Toon_" + name
    if lib.does_asset_exist(path):
        continue
    mi = tools.create_asset("MI_Toon_" + name, ROOT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, mat)
    for k, v in look["c"].items():
        mel.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(*v, 1))
    for k, v in look.get("s", {}).items():
        mel.set_material_instance_scalar_parameter_value(mi, k, v)
    lib.save_loaded_asset(mi, False)
unreal.log("TOON: done %s" % lib.list_assets(ROOT))
