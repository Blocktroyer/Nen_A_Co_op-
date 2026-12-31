"""Build the stylized water: M_StylizedWater and its ready-made versions, in /Game/Environment/Water.

Run with the editor closed:
    UnrealEditor-Cmd.exe Nen.uproject -run=pythonscript -script="<path>/make_water_material.py" -unattended -nosplash
Re-running rebuilds M_StylizedWater and keeps the settings of any MI_Water_* that already exists.

How it works: the depth buffer says how much water you're looking through. Thin water is the shallow colour and
see-through, thick water is the deep colour, and where something meets the surface there's a line of foam.
Caustics and foam patches are procedural (no textures), laid out in world space so neighbouring pieces line up,
and drift along Flow Direction. For bends and waterfalls, set Use Mesh UVs to 1 so the flow follows the mesh.
"""
import unreal

ROOT = "/Game/Environment/Water"
lib = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
P = unreal.MaterialProperty

if lib.does_asset_exist(ROOT + "/M_StylizedWater"):
    mat = lib.load_asset(ROOT + "/M_StylizedWater")
    mel.delete_all_material_expressions(mat)
else:
    mat = tools.create_asset("M_StylizedWater", ROOT, unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
mat.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
mat.set_editor_property("tangent_space_normal", False)
mat.set_editor_property("two_sided", True)
mat.set_editor_property("used_with_instanced_static_meshes", True)
mat.set_editor_property("used_with_spline_meshes", True)
mat.set_editor_property("used_with_water", True)   # Water plugin bodies (the rivers in Lvl_ThirdPerson)


def node(cls, x, y, **props):
    n = mel.create_material_expression(mat, getattr(unreal, "MaterialExpression" + cls), x, y)
    for k, v in props.items():
        n.set_editor_property(k, v)
    return n


def link(source, target, pin):
    if not mel.connect_material_expressions(source, "", target, pin):
        raise RuntimeError("could not connect " + pin)


row = 0


def place():
    global row
    row += 1
    return -1500, 500 + row * 110


def scalar(name, value, group, order, desc, low=0.0, high=1.0):
    return node("ScalarParameter", *place(), parameter_name=name, default_value=value, group=group, sort_priority=order,
                desc=desc, slider_min=low, slider_max=high)


def color(name, rgb, group, order, desc):
    return node("VectorParameter", *place(), parameter_name=name, default_value=unreal.LinearColor(*rgb, 1), group=group,
                sort_priority=order, desc=desc)


F1, F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3

inputs = {
    "World": node("WorldPosition", -1500, 0),
    "UV": node("TextureCoordinate", -1500, 100),
    "SceneZ": node("SceneDepth", -1500, -300),
    "PixelZ": node("PixelDepth", -1500, -200),
    "V": node("CameraVectorWS", -1500, -100),
    "N": node("VertexNormalWS", -1500, 200),
    "T": node("Time", -1500, 300),

    "Shallow": color("Shallow Color", (0.16, 0.62, 0.66), "1 - Depth", 0, "Colour where you look through little water"),
    "Deep": color("Deep Color", (0.015, 0.13, 0.32), "1 - Depth", 1, "Colour where you look through a lot of water"),
    "DepthDist": scalar("Depth Distance", 350.0, "1 - Depth", 2, "Cm of water you look through before it's nearly all Deep Color", 10, 3000),
    "OpShallow": scalar("Shallow Opacity", 0.35, "1 - Depth", 3, "How solid the shallow water is"),
    "OpDeep": scalar("Deep Opacity", 0.85, "1 - Depth", 4, "How solid the deep water is. Below 1 it never goes fully opaque"),

    "FlowAngle": scalar("Flow Direction", 0.0, "2 - Flow", 0, "Degrees. 0 = towards +X, 90 = towards +Y", 0, 360),
    "FlowSpeed": scalar("Flow Speed", 80.0, "2 - Flow", 1, "Cm per second", 0, 1000),
    "UseUV": scalar("Use Mesh UVs", 0.0, "2 - Flow", 2, "0 = flow runs in one world direction. 1 = flow follows the mesh's UVs, for bends and waterfalls"),
    "UVSize": scalar("Mesh UV Size", 1000.0, "2 - Flow", 3, "With Use Mesh UVs: how many cm one UV tile covers", 100, 5000),

    "FoamCol": color("Foam Color", (0.92, 0.97, 1.0), "3 - Edge foam", 0, "Colour of the edge foam and the surface foam"),
    "EdgeWidth": scalar("Edge Foam Width", 22.0, "3 - Edge foam", 1, "Water shallower than this many cm is foam", 0, 200),
    "EdgeWobble": scalar("Edge Foam Wobble", 0.45, "3 - Edge foam", 2, "0 = a smooth line, 1 = very ragged"),
    "EdgeOn": scalar("Edge Foam Amount", 1.0, "3 - Edge foam", 3, "0 = off"),

    "CausCol": color("Caustics Color", (0.55, 0.95, 0.92), "4 - Caustics", 0, "Colour of the web of light"),
    "CausOn": scalar("Caustics Amount", 0.55, "4 - Caustics", 1, "0 = off"),
    "CausSize": scalar("Caustics Size", 130.0, "4 - Caustics", 2, "Cm across one cell", 20, 1000),
    "CausWidth": scalar("Caustics Thickness", 0.08, "4 - Caustics", 3, "Thickness of the lines", 0.01, 0.4),
    "CausSpeed": scalar("Caustics Wobble Speed", 0.6, "4 - Caustics", 4, "How fast the cells change shape", 0, 3),
    "CausDeep": scalar("Caustics In Deep Water", 0.35, "4 - Caustics", 5, "How much is left where the water is deep"),

    "FoamOn": scalar("Surface Foam Amount", 0.9, "5 - Surface foam", 0, "How solid the drifting foam is. 0 = off"),
    "FoamCover": scalar("Surface Foam Coverage", 0.25, "5 - Surface foam", 1, "How much of the surface has foam"),
    "FoamSize": scalar("Surface Foam Size", 260.0, "5 - Surface foam", 2, "Cm across a patch", 20, 2000),
    "FoamStretch": scalar("Surface Foam Stretch", 2.5, "5 - Surface foam", 3, "Higher = longer streaks along the flow", 1, 10),
    "Soft": scalar("Foam Softness", 0.03, "5 - Surface foam", 4, "Low = crisp cartoon edge (both foams)", 0.005, 0.3),

    "RipOn": scalar("Ripple Strength", 0.12, "6 - Surface", 0, "How much ripples bend the reflections"),
    "RipSize": scalar("Ripple Size", 90.0, "6 - Surface", 1, "Cm across a ripple", 10, 1000),
}

# "View" in here is the engine's own view struct
CODE = """
struct FWater
{
    float2 Hash(float2 p)
    {
        float3 q = frac(p.xyx * float3(0.1031, 0.1030, 0.0973));
        q += dot(q, q.yzx + 33.33);
        return frac((q.xx + q.yz) * q.zy);
    }
    float Noise(float2 p)
    {
        float2 i = floor(p), f = frac(p);
        f = f * f * f * (f * (f * 6 - 15) + 10);
        return lerp(lerp(Hash(i).x, Hash(i + float2(1, 0)).x, f.x),
                    lerp(Hash(i + float2(0, 1)).x, Hash(i + float2(1, 1)).x, f.x), f.y);
    }
    float Fbm(float2 p) { return Noise(p) * 0.6 + Noise(p * 2.03 + 17.3) * 0.28 + Noise(p * 4.1 + 5.7) * 0.12; }
    // distance to the nearest border between moving cells: 0 on the border
    float Web(float2 p, float t)
    {
        float2 i = floor(p), f = frac(p);
        float a = 8, b = 8;
        for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++)
        {
            float2 c = float2(x, y);
            float2 d = c + 0.5 + 0.4 * sin(t + 6.2831 * Hash(i + c)) - f;
            float r = length(d);
            if (r < a) { b = a; a = r; } else if (r < b) { b = r; }
        }
        return b - a;
    }
    // distance to the nearest of some drifting dots: round, for holes in the foam
    float Dots(float2 p, float t)
    {
        float2 i = floor(p), f = frac(p);
        float a = 8;
        for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++)
        {
            float2 c = float2(x, y);
            a = min(a, length(c + 0.5 + 0.35 * sin(t + 6.2831 * Hash(i + c)) - f));
        }
        return a;
    }
} W;

// ---- how much water is behind this pixel
float3 Eye = normalize(V), Nrm = normalize(N);
float Facing = abs(dot(Eye, Nrm));
float RayPerZ = 1 / max(abs(dot(Eye, View.ViewForward)), 0.05);
float Through = max(SceneZ - PixelZ, 0) * RayPerZ;      // cm along the view ray
float Below = Through * Facing;                         // cm straight down from the surface
float Depth = 1 - exp(-3 * Through / max(DepthDist, 1));

// ---- where we are on the surface, in cm
float2 Coord = UseUV > 0.5 ? UV * UVSize : World.xy;

// ---- coordinates that drift with the flow: x along it, y across it
float Angle = radians(FlowAngle);
float2 Dir = float2(cos(Angle), sin(Angle));
float2 Q = float2(dot(Coord, Dir), dot(Coord, float2(-Dir.y, Dir.x)));
float Travel = T * FlowSpeed;
float2 Flow = Q - float2(Travel, 0);
float Pixel = max(length(ddx(Q)), length(ddy(Q)));      // cm per screen pixel, to fade detail far away

// ---- caustics: two webs at slightly different speeds, bent by noise
float2 Bend = (float2(W.Noise(Flow / 170), W.Noise(Flow / 170 + 41)) - 0.5) * 0.9;
float2 C = Flow / max(CausSize, 1) + Bend;
float Web1 = W.Web(C, T * CausSpeed);
float Web2 = W.Web((Q - float2(Travel * 0.8, 0)) / max(CausSize * 1.7, 1) - Bend + 9.7, T * CausSpeed * 0.8 + 3);
float Px = Pixel / max(CausSize, 1);
float Line1 = 1 - smoothstep(CausWidth * 0.5, CausWidth + 0.03 + Px, Web1);
float Line2 = 1 - smoothstep(CausWidth * 0.3, CausWidth * 0.7 + 0.03 + Px, Web2);
float Glint = lerp(0.35, 1.25, smoothstep(0.3, 0.7, W.Noise(Flow / max(CausSize * 3, 1) + 3.1)));   // brighter in places
float Caus = saturate((Line1 + Line2 * 0.35) * Glint) * CausOn * lerp(1, CausDeep, Depth) * saturate(1.3 - Px * 3);

// ---- foam patches: stretched along the flow, with holes punched in them
float2 S = Flow / max(FoamSize, 1) * float2(1 / max(FoamStretch, 0.1), 1);
float Patch = W.Noise(S + Bend * 0.3) * 0.72 + W.Noise(S * 2.3 + Bend * 0.5 + 17.3) * 0.28;
float Hole = W.Dots(Flow / max(FoamSize * 0.36, 1) * float2(1 / max(sqrt(FoamStretch), 0.1), 1) + Bend * 0.6, T * 0.4);
float Holes = 1 - smoothstep(0.1, 0.5, Hole);
float Cut = lerp(0.85, 0.2, saturate(FoamCover));
float Fs = max(Soft, 0.005) + Pixel / max(FoamSize, 1) * 0.5;
float Surf = smoothstep(Cut - Fs, Cut + Fs, Patch - Holes * 0.3) * FoamOn * step(0.001, FoamCover);

// ---- edge foam: a ragged solid band, then a thin line that breathes outside it
float Rag = W.Noise(Flow / 70 + Bend * 0.5) * 2 - 1;
float E = Below / max(EdgeWidth, 0.01) + Rag * EdgeWobble;
float Es = max(Soft, 0.005) * 3 + fwidth(E) * 0.5;
Es = min(Es, 0.6);
float Band = 1 - smoothstep(1 - Es, 1 + Es, E);
float Ring = 1.9 + 0.3 * sin(T * 1.3);
float Thin = 1 - smoothstep(0.10, 0.16 + Es, abs(E - Ring));
float Edge = saturate(Band + Thin * 0.6) * EdgeOn * step(0.01, EdgeWidth);

// ---- ripples
float2 R0 = Flow / max(RipSize, 1);
float e = 0.15, h = W.Fbm(R0 + T * 0.2);
float2 G = float2(W.Fbm(R0 + T * 0.2 + float2(e, 0)) - h, W.Fbm(R0 + T * 0.2 + float2(0, e)) - h) / e;
float2 Gw = (G.x * Dir + G.y * float2(-Dir.y, Dir.x)) * RipOn * saturate(1.2 - Pixel / max(RipSize, 1) * 2);

Foam = saturate(max(Edge, Surf));
float3 Col = lerp(Shallow, Deep, Depth);
Col = lerp(Col, CausCol, Caus);
Col = lerp(Col, FoamCol, Foam);
Opacity = lerp(OpShallow, OpDeep, Depth);
Opacity = saturate(max(Opacity + Caus * 0.35 * (1 - Opacity), Foam * 0.95));
Normal = normalize(Nrm - float3(Gw * (1 - Foam), 0));
return Col;
"""

water = node("Custom", -700, 300, code=CODE, output_type=F3, description="Stylized water")
pins = []
for name in inputs:
    pin = unreal.CustomInput()
    pin.set_editor_property("input_name", name)
    pins.append(pin)
water.set_editor_property("inputs", pins)
outs = []
for name, kind in (("Opacity", F1), ("Normal", F3), ("Foam", F1)):
    out = unreal.CustomOutput()
    out.set_editor_property("output_name", name)
    out.set_editor_property("output_type", kind)
    outs.append(out)
water.set_editor_property("additional_outputs", outs)
for name, source in inputs.items():
    link(source, water, name)

shine = scalar("Roughness", 0.12, "6 - Surface", 2, "Low = sharp sun glints and reflections")
rough = node("LinearInterpolate", -300, 700, const_b=1.0)
link(shine, rough, "A")
if not mel.connect_material_expressions(water, "Foam", rough, "Alpha"):
    raise RuntimeError("could not connect Foam")
spec = scalar("Reflections", 0.35, "6 - Surface", 3, "Strength of glints and reflections")

for source, pin, prop in ((water, "", P.MP_BASE_COLOR), (water, "Opacity", P.MP_OPACITY), (water, "Normal", P.MP_NORMAL),
                          (rough, "", P.MP_ROUGHNESS), (spec, "", P.MP_SPECULAR)):
    if not mel.connect_material_property(source, pin, prop):
        raise RuntimeError("could not connect %s" % prop)
mel.recompile_material(mat)
lib.save_loaded_asset(mat, False)

LOOKS = {
    "Calm": {},
    "Rushing": dict(s={"Flow Speed": 350, "Surface Foam Coverage": 0.28, "Surface Foam Stretch": 3.5, "Edge Foam Width": 35,
                       "Caustics Amount": 0.4, "Caustics Wobble Speed": 1.4, "Ripple Strength": 0.25}),
}
for name, look in LOOKS.items():
    path = ROOT + "/MI_Water_" + name
    if lib.does_asset_exist(path):
        continue
    mi = tools.create_asset("MI_Water_" + name, ROOT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, mat)
    for k, v in look.get("c", {}).items():
        mel.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(*v, 1))
    for k, v in look.get("s", {}).items():
        mel.set_material_instance_scalar_parameter_value(mi, k, v)
    lib.save_loaded_asset(mi, False)
unreal.log("WATER: done %s" % lib.list_assets(ROOT))
