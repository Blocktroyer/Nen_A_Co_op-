import unreal

unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level("/Game/ThirdPerson/Lvl_ThirdPerson")
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
seen = {}
for actor in actors:
    if "RiverShore" not in str(actor.get_folder_path()):
        continue
    for component in actor.get_components_by_class(unreal.StaticMeshComponent):
        if component.get_num_materials() == 0:
            continue
        mat = component.get_material(0)
        path = mat.get_path_name() if mat else "None"
        seen[path] = seen.get(path, 0) + 1
unreal.log("RIVERSHORE_MATERIALS %s" % seen)
