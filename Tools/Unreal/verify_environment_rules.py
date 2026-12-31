import unreal

unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level("/Game/ThirdPerson/Lvl_ThirdPerson")
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
for cls in (unreal.DirectionalLight, unreal.ExponentialHeightFog, unreal.SkyLight):
    found = [a for a in actors if isinstance(a, cls)]
    unreal.log("RULE_VERIFY %s count=%d" % (cls.__name__, len(found)))
    for actor in found:
        unreal.log("RULE_VERIFY %s label=%s folder=%s" % (
            cls.__name__, actor.get_actor_label(), actor.get_folder_path()))

protected = []
for actor in actors:
    label = actor.get_actor_label().lower()
    if any(token in label for token in ("wet zone", "push zone", "updraft", "platform", "mailbox", "tulip", "lotus", "daisy")):
        protected.append(actor.get_actor_label())
unreal.log("RULE_VERIFY protected_actor_count=%d" % len(protected))
unreal.log("RULE_VERIFY complete; read-only")
