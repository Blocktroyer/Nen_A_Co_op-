import unreal

unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level("/Game/ThirdPerson/Lvl_ThirdPerson")
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
for actor in actors:
    if actor.get_actor_label() in ("SM_Cube83", "SM_Cube36", "SM_Cube37"):
        unreal.log("UNDO_INSPECT label=%s folder=%s package=%s path=%s" % (
            actor.get_actor_label(), actor.get_folder_path(),
            actor.get_package().get_name(), actor.get_path_name()))
        for component in actor.get_components_by_class(unreal.StaticMeshComponent):
            for i in range(component.get_num_materials()):
                mat = component.get_material(i)
                unreal.log("UNDO_INSPECT %s slot=%d material=%s" % (
                    actor.get_actor_label(), i, mat.get_path_name() if mat else "None"))
