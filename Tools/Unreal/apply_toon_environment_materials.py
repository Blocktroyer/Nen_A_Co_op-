"""Apply ready-made toon material instances to environment level actors.

RiverShore is intentionally excluded; the user supplied a separate material.
"""
import unreal


LEVEL = "/Game/ThirdPerson/Lvl_ThirdPerson"
ROCK_MATERIAL = "/Game/Environment/Toon/MI_Toon_Rock"
GRASS_MATERIAL = "/Game/Environment/Toon/MI_Toon_Grass"
SNOW_MATERIAL = "/Game/Environment/Toon/MI_Toon_Snow"
TARGET_FOLDERS = ("RiverBed", "Ravine", "Waterfall", "RiverShore")


def log(message):
    unreal.log("TOON_ENV: " + message)


def material_name(material):
    if not material:
        return "None"
    return material.get_name()


def component_materials(component):
    result = []
    for index in range(component.get_num_materials()):
        result.append(component.get_material(index))
    return result


def run():
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(LEVEL)
    editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    actors = editor.get_all_level_actors()
    rock = unreal.EditorAssetLibrary.load_asset(ROCK_MATERIAL)
    grass = unreal.EditorAssetLibrary.load_asset(GRASS_MATERIAL)
    snow = unreal.EditorAssetLibrary.load_asset(SNOW_MATERIAL)
    if not rock or not grass or not snow:
        raise RuntimeError("Required toon material instances were not found")

    changed = 0
    skipped = 0
    summit_changed = 0
    with unreal.ScopedEditorTransaction("Apply toon environment material instances"):
        for actor in actors:
            folder = str(actor.get_folder_path()).lower()
            if not any(target.lower() in folder for target in TARGET_FOLDERS):
                continue
            is_shore = "rivershore" in folder
            for component in actor.get_components_by_class(unreal.StaticMeshComponent):
                mesh = component.get_editor_property("static_mesh")
                if not mesh:
                    continue
                materials = component_materials(component)
                protected = (not is_shore and any(
                    material_name(mat).startswith(("MI_AP2", "MI_Rocks"))
                    for mat in materials if mat))
                if protected:
                    skipped += 1
                    log("skip protected actor=%s mesh=%s" % (actor.get_actor_label(), mesh.get_name()))
                    continue
                component.modify()
                component.set_material(0, grass if is_shore else rock)
                changed += 1
                log("%s actor=%s component=%s mesh=%s" % (
                    "grass" if is_shore else "rock", actor.get_actor_label(),
                    component.get_name(), mesh.get_name()))

        for actor in actors:
            label = actor.get_actor_label().lower()
            for component in actor.get_components_by_class(unreal.StaticMeshComponent):
                mesh = component.get_editor_property("static_mesh")
                if not mesh:
                    continue
                if label == "sm_summit" or mesh.get_name().lower() == "sm_summit":
                    component.modify()
                    component.set_material(0, snow)
                    summit_changed += 1
                    log("snow actor=%s component=%s" % (actor.get_actor_label(), component.get_name()))

    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, False)
    log("done rock_changes=%d protected_skips=%d summit_changes=%d" % (
        changed, skipped, summit_changed))


run()
