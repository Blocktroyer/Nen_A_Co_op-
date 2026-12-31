import unreal

unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level("/Game/ThirdPerson/Lvl_ThirdPerson")
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
for actor in actors:
    for component in actor.get_components_by_class(unreal.StaticMeshComponent):
        mesh = component.get_editor_property("static_mesh")
        if not mesh or not mesh.get_name().lower().startswith("sm_rock3_"):
            continue
        mats = []
        for i in range(component.get_num_materials()):
            mat = component.get_material(i)
            mats.append(mat.get_path_name() if mat else "None")
        unreal.log("ROCK3_AUDIT actor=%s folder=%s mesh=%s materials=%s" % (
            actor.get_actor_label(), actor.get_folder_path(), mesh.get_name(), mats))
