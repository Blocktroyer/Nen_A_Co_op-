"""Import the sobbing stone's fixed tears mesh and set MI_Tears up as a waterfall.

Make the mesh first with fix_tears_mesh.py (writes Downloads/Fixed/tears.fbx). Then, with the editor open, type in
its console (Cmd):
    py "<path>/import_tears.py"
Replaces /Game/Characters/Stone/tears and sets MI_Tears; saves those two and nothing else.
"""
import os

import unreal

FBX = os.path.join(os.path.expanduser("~"), "Downloads", "Fixed", "tears.fbx")
MESH, MATERIAL = "/Game/Characters/Stone/tears", "/Game/Environment/Water/MI_Tears"
lib = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary

if not os.path.exists(FBX):
    raise RuntimeError("no mesh at " + FBX)
task = unreal.AssetImportTask()
for k, v in dict(filename=FBX, destination_path=os.path.dirname(MESH), destination_name="tears", automated=True,
                 replace_existing=True, save=False).items():
    task.set_editor_property(k, v)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

mesh, mi = lib.load_asset(MESH), lib.load_asset(MATERIAL)
nanite = mesh.get_editor_property("nanite_settings")
nanite.set_editor_property("enabled", False)   # Nanite can't draw see-through materials
mesh.set_editor_property("nanite_settings", nanite)
mesh.set_material(0, mi)

# the pattern sizes are in mesh cm; BP_SobbingStone shows the mesh at 0.15 of its size
# the depth and edge foam sizes are in world cm
SCALARS = {
    "Use Mesh UVs": 1, "Mesh UV Size": 100, "Flow Direction": 90, "Flow Speed": 130,
    "Shallow Opacity": 0.93, "Deep Opacity": 0.97, "Depth Distance": 4,
    "Edge Foam Width": 0.8, "Edge Foam Wobble": 0.35,
    "Surface Foam Size": 16, "Surface Foam Stretch": 10, "Surface Foam Coverage": 0.42, "Surface Foam Amount": 0.9,
    "Foam Softness": 0.04, "Caustics Amount": 0, "Ripple Size": 14, "Ripple Strength": 0.15,
}
COLORS = {"Shallow Color": (0.30, 0.70, 0.84), "Deep Color": (0.10, 0.45, 0.70)}
for k, v in SCALARS.items():
    mel.set_material_instance_scalar_parameter_value(mi, k, v)
for k, v in COLORS.items():
    mel.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(*v, 1))
mel.update_material_instance(mi)
for asset in (mesh, mi):
    lib.save_loaded_asset(asset, False)
unreal.log("TEARS: imported, Nanite %s, material %s" % (mesh.get_editor_property("nanite_settings").get_editor_property("enabled"),
                                                       mesh.get_material(0).get_name()))
