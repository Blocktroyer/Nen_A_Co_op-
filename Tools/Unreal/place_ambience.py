"""Place the river, waterfall, cave and wind ambience in Lvl_ThirdPerson.

Run after import_sfx.py, with the editor closed:
    UnrealEditor.exe Nen.uproject -ExecutePythonScript="<path>/place_ambience.py" -unattended -nosplash

Adds actors named AMB_* to the outliner's Audio folder, and gives the cave audio volume its echo.
An AMB_* actor that's already there is left as it is, so moving or retuning one by hand is safe.
Nothing else in the level is changed or saved.
"""
import unreal

LEVEL = "/Game/ThirdPerson/Lvl_ThirdPerson"
SFX = "/Game/Audio/SFX/Environment/"

lib = unreal.EditorAssetLibrary
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(LEVEL)
partition = unreal.WorldPartitionBlueprintLibrary
descs = partition.get_actor_descs()
partition.load_actors([d.guid for d in (descs[1] if isinstance(descs, tuple) else descs)])
existing = {a.get_actor_label(): a for a in actors.get_all_level_actors()}
changed = []


def log(msg):
    unreal.log("AMB: " + msg)


def finish(actor, label):
    actor.set_actor_label(label)
    actor.set_folder_path("Audio")
    actor.set_editor_property("is_spatially_loaded", False)   # heard from outside its own grid cell
    changed.append(actor)
    log("placed " + label)


def ambient(label, sound, centre, extent=None, falloff=0, volume=1.0):
    """extent: full volume inside this box (half sizes), fading out over falloff. None: everywhere."""
    if label in existing:
        log("kept " + label)
        return
    actor = actors.spawn_actor_from_class(unreal.AmbientSound, unreal.Vector(*centre))
    audio = actor.get_editor_property("audio_component")
    audio.set_editor_property("sound", lib.load_asset(SFX + sound))
    audio.set_editor_property("volume_multiplier", volume)
    if extent:
        settings = audio.get_editor_property("attenuation_overrides")
        settings.set_editor_property("attenuation_shape", unreal.AttenuationShape.BOX)
        settings.set_editor_property("attenuation_shape_extents", unreal.Vector(*extent))
        settings.set_editor_property("falloff_distance", falloff)
        audio.set_editor_property("attenuation_overrides", settings)
        audio.set_editor_property("override_attenuation", True)
    else:
        audio.set_editor_property("allow_spatialization", False)
    finish(actor, label)


ambient("AMB_Wind", "S_Wind_Ambience_Loop", (0, 0, 3000), volume=0.6)

# the calm start, x 5500 to 11500
ambient("AMB_River_Calm_A", "S_River_Calm_Loop", (8500, 3600, -100), (2600, 1500, 300), 2000, 0.8)
# the middle stretch up to the waterfall, x -4300 to 5000
ambient("AMB_River_Rushing_A", "S_River_Rushing_Loop", (500, 3600, 250), (4400, 1500, 400), 2000, 0.8)
# the falls from the summit river down to the middle river, x -4300
ambient("AMB_Waterfall_A", "S_Waterfall_Loop", (-4280, 3750, 3100), (150, 1900, 2700), 2500, 0.8)
# behind the falls: the cave
ambient("AMB_Cave_River_A", "S_River_Calm_Loop", (-6000, 3750, 2450), (1500, 1800, 300), 1200, 0.6)
ambient("AMB_Cave_Air_A", "S_Cave_Ambience_Loop", (-6000, 3750, 3700), (1500, 1800, 1500), 800, 0.8)

# ---- the cave echo: the volume was there without a reverb effect
cave = existing.get("AV_CaveInterior")
if cave:
    settings = cave.get_editor_property("settings")
    if not settings.get_editor_property("reverb_effect"):
        settings.set_editor_property("reverb_effect", lib.load_asset("/Game/Audio/REV_Cave"))
        cave.set_editor_property("settings", settings)
        changed.append(cave)
        log("echo on AV_CaveInterior")
else:
    unreal.log_error("AMB: AV_CaveInterior not found")

packages = [a.get_package() for a in changed]
for p in packages:
    if not p.get_name().startswith("/Game/__ExternalActors__/"):
        raise RuntimeError("not an external actor package, not saving: " + p.get_name())
if packages and not unreal.EditorLoadingAndSavingUtils.save_packages(packages, False):
    unreal.log_error("AMB: saving failed")
log("saved %d actors" % len(packages))
