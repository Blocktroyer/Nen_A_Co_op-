import unreal

LEVEL = "/Game/ThirdPerson/Lvl_ThirdPerson"
unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(LEVEL)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
for actor in actors:
    label = actor.get_actor_label()
    if any(word in label.lower() for word in ("summit", "cloud", "post", "lighting", "volumetric")):
        loc = actor.get_actor_location()
        unreal.log("INSPECT %s class=%s loc=(%.1f,%.1f,%.1f) folder=%s" %
                   (label, actor.get_class().get_name(), loc.x, loc.y, loc.z, actor.get_folder_path()))
