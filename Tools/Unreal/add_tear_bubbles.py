"""Add NS_BubblingWater to BP_SobbingStone, at the foot of the tears.

With the editor open, type in its console (Cmd):
    py "<path>/add_tear_bubbles.py"
Saves BP_SobbingStone and nothing else. If the Blueprint already has TearBubbles, it is left as it is.
"""
import unreal

BLUEPRINT, SYSTEM, NAME = "/Game/Characters/Stone/BP_SobbingStone", "/Game/VFX/MetaBlobs/NS_BubblingWater", "TearBubbles"
OFFSET = unreal.Vector(-2, 26, 1)   # beside the tears, whose lower edge is about 50 cm wide

unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous(["/Game/VFX/MetaBlobs"], True)
lib = unreal.EditorAssetLibrary
bp, system = lib.load_asset(BLUEPRINT), lib.load_asset(SYSTEM)
if not bp or not system:
    raise RuntimeError("missing " + (SYSTEM if bp else BLUEPRINT))
subobjects = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
data = unreal.SubobjectDataBlueprintFunctionLibrary


def find(name):
    for handle in subobjects.k2_gather_subobject_data_for_blueprint(bp):
        if str(data.get_variable_name(data.get_data(handle))) == name:
            return handle


if find(NAME):
    unreal.log("BUBBLES: already there")
else:
    parent = find("StoneMesh")   # sits at the root, unscaled, like the sounds
    if not parent:
        raise RuntimeError("no StoneMesh in the Blueprint")
    handle, why = subobjects.add_new_subobject(unreal.AddNewSubobjectParams(
        parent_handle=parent, new_class=unreal.NiagaraComponent, blueprint_context=bp))
    if not data.is_handle_valid(handle):
        raise RuntimeError("could not add the component: %s" % why)
    subobjects.rename_subobject(handle, unreal.Text(NAME))
    component = data.get_associated_object(data.get_data(handle))
    component.set_editor_property("asset", system)
    component.set_editor_property("relative_location", OFFSET)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    if not lib.save_loaded_asset(bp, False):
        raise RuntimeError("could not save the Blueprint")
    unreal.log("BUBBLES: added %s, %s, at %s" % (NAME, component.get_editor_property("asset").get_name(), component.get_editor_property("relative_location")))
