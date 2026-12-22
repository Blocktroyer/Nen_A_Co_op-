"""Import the rocks and give them the stylized painted-edge material.

Input: the folder written by the Blender skill's bake_edge_mask.py (each rock's FBX, its
T_<name>_EdgeMask.png and bake_report.txt saying which UV channel the mask uses).

Run with the editor closed:
    UnrealEditor-Cmd.exe Nen.uproject -run=pythonscript -script="Tools/Unreal/import_rocks.py" -unattended -nosplash
or from the editor's Output Log (Python): exec(open(r"<path>/import_rocks.py").read())

Makes, under /Game/Environment/Rocks:
    Meshes/SM_<rock>            the meshes (no lightmap UVs; Lumen)
    Textures/T_<rock>_EdgeMask  the masks (linear, Masks compression)
    Materials/M_RockStylized    the master material (rebuilt every run)
    Materials/MI_<rock>         one instance per rock (mask + UV channel set; colours left to the parent)
Re-running replaces meshes and textures and keeps any colour changes made on the instances.
"""
import os
import unreal

SOURCE = r"C:/Users/william/Downloads/Rock/Unreal"
LOD_SOURCE = r"C:/Users/william/Downloads/Rock/Rocks2"   # AP2_RockN_LOD1/2.fbx
ROOT = "/Game/Environment/Rocks"
MESHES, TEXTURES, MATERIALS = ROOT + "/Meshes", ROOT + "/Textures", ROOT + "/Materials"
MASTER = MATERIALS + "/M_RockStylized"

assets = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
mesh_tools = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)


def log(msg):
    unreal.log("ROCKS: " + msg)


def clean_name(source_name):
    # AP2_Rock10_LOD0 -> AP2_Rock10, SM_Rocks_01 -> Rocks_01
    name = source_name[:-5] if source_name.endswith("_LOD0") else source_name
    return name[3:] if name.startswith("SM_") else name


def read_report():
    rocks = {}
    with open(os.path.join(SOURCE, "bake_report.txt"), encoding="utf-8") as f:
        for line in f:
            parts = line.strip().split("\t")
            if len(parts) >= 4:
                rocks[parts[0]] = int(parts[3][2:])   # "uv1" -> 1
    return rocks


def import_files(files, dest, options=None):
    tasks = []
    for path in files:
        task = unreal.AssetImportTask()
        task.filename = path
        task.destination_path = dest
        task.automated = True
        task.replace_existing = True
        task.save = False
        if options:
            task.options = options
        tasks.append(task)
    tools.import_asset_tasks(tasks)
    return [p for t in tasks for p in t.imported_object_paths]


def fbx_options():
    ui = unreal.FbxImportUI()
    ui.import_mesh = True
    ui.import_as_skeletal = False
    ui.import_materials = False
    ui.import_textures = False
    ui.import_animations = False
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    data = ui.static_mesh_import_data
    data.combine_meshes = True
    data.generate_lightmap_u_vs = False
    data.auto_generate_collision = True
    data.remove_degenerates = True
    data.normal_import_method = unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
    return ui


# ---------------------------------------------------------------- master material

def build_master(default_mask):
    if assets.does_asset_exist(MASTER):
        material = assets.load_asset(MASTER)
        mel.delete_all_material_expressions(material)
    else:
        material = tools.create_asset("M_RockStylized", MATERIALS, unreal.Material, unreal.MaterialFactoryNew())

    def node(cls, x, y, **props):
        n = mel.create_material_expression(material, cls, x, y)
        for k, v in props.items():
            n.set_editor_property(k, v)
        return n

    def scalar(name, value, x, y, group):
        return node(unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=value, group=group)

    def color(name, rgb, x, y, group):
        return node(unreal.MaterialExpressionVectorParameter, x, y, parameter_name=name,
                    default_value=unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0), group=group)

    def link(a, a_out, b, b_in):
        mel.connect_material_expressions(a, a_out, b, b_in)

    def lerp(a, b, alpha, x, y):
        n = node(unreal.MaterialExpressionLinearInterpolate, x, y)
        link(a, "", n, "A"); link(b, "", n, "B"); link(alpha, "", n, "Alpha")
        return n

    def band(value, value_out, threshold, sharpness, amount, x, y):
        """saturate((value - threshold) * sharpness) [* amount]: a hard-ish painted band"""
        sub = node(unreal.MaterialExpressionSubtract, x, y)
        link(value, value_out, sub, "A"); link(threshold, "", sub, "B")
        mul = node(unreal.MaterialExpressionMultiply, x + 150, y)
        link(sub, "", mul, "A"); link(sharpness, "", mul, "B")
        sat = node(unreal.MaterialExpressionSaturate, x + 300, y)
        link(mul, "", sat, "")
        if amount is None:
            return sat
        amt = node(unreal.MaterialExpressionMultiply, x + 450, y)
        link(sat, "", amt, "A"); link(amount, "", amt, "B")
        return amt

    # Mask UV: channel 0, 1 or 2 (set per rock by the instance)
    uv = [node(unreal.MaterialExpressionTextureCoordinate, -2200, -200 + i * 120, coordinate_index=i) for i in range(3)]
    channel = scalar("MaskUV", 0.0, -2200, 200, "Mask")
    to01 = node(unreal.MaterialExpressionSaturate, -2000, 200); link(channel, "", to01, "")
    minus1 = node(unreal.MaterialExpressionSubtract, -2000, 300, const_b=1.0); link(channel, "", minus1, "A")
    to12 = node(unreal.MaterialExpressionSaturate, -1850, 300); link(minus1, "", to12, "")
    uv01 = lerp(uv[0], uv[1], to01, -1700, -150)
    uv012 = lerp(uv01, uv[2], to12, -1550, -100)

    mask = node(unreal.MaterialExpressionTextureSampleParameter2D, -1350, -100, parameter_name="EdgeMask",
                texture=default_mask, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, group="Mask")
    link(uv012, "", mask, "UVs")

    # Base colour with a soft world-space variation
    base_a = color("BaseColor", (0.30, 0.28, 0.26), -1350, -700, "Color")
    base_b = color("BaseColor2", (0.38, 0.35, 0.31), -1350, -550, "Color")
    noise = node(unreal.MaterialExpressionNoise, -1350, -400, scale=0.004, quality=1, levels=3,
                 output_min=0.0, output_max=1.0)
    variation = scalar("VariationAmount", 0.7, -1350, -300, "Color")
    var_mul = node(unreal.MaterialExpressionMultiply, -1150, -400)
    link(noise, "", var_mul, "A"); link(variation, "", var_mul, "B")
    base = lerp(base_a, base_b, var_mul, -950, -600)

    # Lit tops (world normal pointing up)
    top_color = color("TopColor", (0.42, 0.40, 0.33), -1350, 450, "Top")
    normal = node(unreal.MaterialExpressionVertexNormalWS, -1350, 600)
    normal_z = node(unreal.MaterialExpressionComponentMask, -1200, 600, r=False, g=False, b=True, a=False)
    link(normal, "", normal_z, "")
    top = band(normal_z, "", scalar("TopThreshold", 0.55, -1350, 700, "Top"),
               scalar("TopSharpness", 8.0, -1350, 780, "Top"), scalar("TopAmount", 0.6, -1350, 860, "Top"), -1050, 600)
    with_top = lerp(base, top_color, top, -350, -400)

    # Crevices: dark where the mask's G (openness) is low
    shadow_color = color("ShadowColor", (0.09, 0.08, 0.10), -1350, 1000, "Shadow")
    open_band = band(mask, "G", scalar("ShadowThreshold", 0.55, -1350, 1150, "Shadow"),
                     scalar("ShadowSharpness", 6.0, -1350, 1230, "Shadow"), None, -1050, 1100)
    with_shadow = lerp(shadow_color, with_top, open_band, -150, -200)

    # Painted edges along ridges: the mask's R
    edge_color = color("EdgeColor", (0.70, 0.66, 0.58), -1350, 1400, "Edge")
    edge = band(mask, "R", scalar("EdgeThreshold", 0.3, -1350, 1550, "Edge"),
                scalar("EdgeSharpness", 12.0, -1350, 1630, "Edge"), scalar("EdgeAmount", 1.0, -1350, 1710, "Edge"), -1050, 1500)
    final = lerp(with_shadow, edge_color, edge, 100, 0)

    mel.connect_material_property(final, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(scalar("Roughness", 0.9, -150, 300, "Surface"), "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(scalar("Specular", 0.2, -150, 400, "Surface"), "", unreal.MaterialProperty.MP_SPECULAR)
    mel.layout_material_expressions(material)
    mel.recompile_material(material)
    assets.save_loaded_asset(material)
    log("master material built: " + MASTER)
    return material


# ---------------------------------------------------------------- per rock

def setup_mask_texture(texture):
    texture.set_editor_property("srgb", False)
    texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
    assets.save_loaded_asset(texture)


def instance_for(name, master, mask, uv_channel):
    path = f"{MATERIALS}/MI_{name}"
    if assets.does_asset_exist(path):
        mi = assets.load_asset(path)
    else:
        mi = tools.create_asset(f"MI_{name}", MATERIALS, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, master)
    mel.set_material_instance_texture_parameter_value(mi, "EdgeMask", mask)
    mel.set_material_instance_scalar_parameter_value(mi, "MaskUV", float(uv_channel))
    mel.update_material_instance(mi)
    assets.save_loaded_asset(mi)
    return mi


def add_lods(mesh, source_name, uv_channel):
    if not source_name.endswith("_LOD0"):
        return "none"
    stem = source_name[:-5]
    lod_files = [os.path.join(LOD_SOURCE, f"{stem}_LOD{i}.fbx") for i in (1, 2)]
    if uv_channel == 0 and all(os.path.exists(f) for f in lod_files):
        # The artist's LODs share UV0, so the mask lines up
        for i, f in enumerate(lod_files, start=1):
            mesh_tools.import_lod(mesh, i, f)
        return "artist LOD1-2"
    # The mask is on a UV map only LOD0 has: generate LODs from LOD0 (they keep every UV map)
    options = unreal.EditorScriptingMeshReductionOptions()
    options.auto_compute_lod_screen_size = True
    options.reduction_settings = [
        unreal.EditorScriptingMeshReductionSettings(1.0, 1.0),
        unreal.EditorScriptingMeshReductionSettings(0.5, 0.5),
        unreal.EditorScriptingMeshReductionSettings(0.25, 0.25),
    ]
    mesh_tools.set_lods(mesh, options)
    return "generated LOD1-2"


def main():
    # Use the classic FBX importer, which takes FbxImportUI options
    unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX false")

    rocks = read_report()
    if not rocks:
        raise RuntimeError("bake_report.txt is empty")
    for folder in (MESHES, TEXTURES, MATERIALS):
        assets.make_directory(folder)

    masks = {}
    for source_name in rocks:
        name = clean_name(source_name)
        png = os.path.join(SOURCE, f"T_{source_name}_EdgeMask.png")
        imported = import_files([png], TEXTURES)
        texture = assets.load_asset(imported[0])
        if texture.get_name() != f"T_{name}_EdgeMask":
            assets.rename_asset(texture.get_path_name().split(".")[0], f"{TEXTURES}/T_{name}_EdgeMask")
            texture = assets.load_asset(f"{TEXTURES}/T_{name}_EdgeMask")
        setup_mask_texture(texture)
        masks[source_name] = texture

    master = build_master(next(iter(masks.values())))

    for source_name, uv_channel in rocks.items():
        name = clean_name(source_name)
        target = f"{MESHES}/SM_{name}"
        if assets.does_asset_exist(target):
            assets.delete_asset(target)
        imported = import_files([os.path.join(SOURCE, source_name + ".fbx")], MESHES, fbx_options())
        mesh_path = [p for p in imported if isinstance(assets.load_asset(p), unreal.StaticMesh)][0]
        if mesh_path.split(".")[0] != target:
            assets.rename_asset(mesh_path.split(".")[0], target)
        mesh = assets.load_asset(target)
        mi = instance_for(name, master, masks[source_name], uv_channel)
        for i in range(len(mesh.static_materials)):
            mesh.set_material(i, mi)
        lods = add_lods(mesh, source_name, uv_channel)
        # Collide with the visible shape: the generated convex fills hollows and makes invisible walls
        mesh.get_editor_property("body_setup").set_editor_property(
            "collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        assets.save_loaded_asset(mesh)
        size = mesh.get_bounding_box().max - mesh.get_bounding_box().min
        log(f"{name}: {size.x:.0f} x {size.y:.0f} x {size.z:.0f} cm, mask on UV{uv_channel}, "
            f"{mesh_tools.get_num_uv_channels(mesh, 0)} UV maps, LODs: {lods}")

    assets.save_directory(ROOT, only_if_is_dirty=False, recursive=True)
    log(f"done: {len(rocks)} rocks")


main()
