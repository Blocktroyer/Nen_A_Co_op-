"""Import the generated mountain peak into /Game/Environment/Mountains.

Source: C:/Users/william/Downloads/Peak/SM_MountainPeak.fbx (made by the Blender
skill's generate_peak.py). Run with the editor closed:
  UnrealEditor.exe Nen.uproject -ExecutePythonScript="Tools/Unreal/import_peak.py" -unattended
Imports the file's normals (keeps the hard facets), turns Nanite on, and leaves
collision off since the peak is background scenery.
"""
import unreal

SOURCE = "C:/Users/william/Downloads/Peak/SM_MountainPeak.fbx"
DEST = "/Game/Environment/Mountains"
TARGET = DEST + "/SM_MountainPeak"

assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
sm_sub = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)


def main():
    unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX false")
    assets.make_directory(DEST)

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
    data.auto_generate_collision = False
    data.remove_degenerates = True
    data.normal_import_method = unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS

    task = unreal.AssetImportTask()
    task.filename = SOURCE
    task.destination_path = DEST
    task.automated = True
    task.replace_existing = True
    task.save = False
    task.options = ui
    tools.import_asset_tasks([task])

    mesh = assets.load_asset(TARGET)
    if not isinstance(mesh, unreal.StaticMesh):
        raise RuntimeError("PEAK: import failed, nothing at " + TARGET)

    build = sm_sub.get_lod_build_settings(mesh, 0)
    build.recompute_normals = False
    build.recompute_tangents = True
    sm_sub.set_lod_build_settings(mesh, 0, build)

    nanite = mesh.get_editor_property("nanite_settings")
    nanite.enabled = True
    mesh.set_editor_property("nanite_settings", nanite)
    assets.save_asset(TARGET, only_if_is_dirty=False)

    bounds = mesh.get_bounding_box()
    size = bounds.max - bounds.min
    unreal.log(f"PEAK: imported {TARGET}, {size.x:.0f} x {size.y:.0f} x {size.z:.0f} cm, "
               f"{sm_sub.get_number_verts(mesh, 0)} verts, nanite {mesh.get_editor_property('nanite_settings').enabled}")


main()
