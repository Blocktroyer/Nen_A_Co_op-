"""Apply subtle readable atmospheric fog to Lvl_ThirdPerson."""
import unreal


LEVEL = "/Game/ThirdPerson/Lvl_ThirdPerson"
FOG_LABEL = "ENV_RiverGorge_Fog"


def log(message):
    unreal.log("RIVER_FOG: " + message)


def set_if_exists(obj, name, value):
    try:
        obj.set_editor_property(name, value)
        return True
    except Exception as exc:
        log("skipped %s (%s)" % (name, exc))
        return False


def run():
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(LEVEL)
    editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    actors = editor.get_all_level_actors()

    directional_rotations = []
    for actor in actors:
        if isinstance(actor, unreal.DirectionalLight):
            directional_rotations.append((actor.get_actor_label(), actor.get_actor_rotation()))
            log("sun_before %s %s" % (actor.get_actor_label(), actor.get_actor_rotation()))

    fog = next((a for a in actors if a.get_actor_label() == FOG_LABEL), None)
    if not fog:
        fog = next((a for a in actors if isinstance(a, unreal.ExponentialHeightFog)), None)
    player_start = next((a for a in actors if isinstance(a, unreal.PlayerStart)), None)
    if not player_start:
        raise RuntimeError("PlayerStart not found")
    with unreal.ScopedEditorTransaction("Add subtle river gorge atmospheric fog"):
        if not fog:
            fog = unreal.EditorLevelLibrary.spawn_actor_from_class(
                unreal.ExponentialHeightFog, unreal.Vector(0, 0, 0))
            fog.set_actor_label(FOG_LABEL)
            fog.set_folder_path("Environment/Atmosphere")
            log("created %s" % FOG_LABEL)
        fog.modify()
        fog.set_actor_location(player_start.get_actor_location(), False, False)
        log("fog_location=%s matched PlayerStart=%s" % (
            fog.get_actor_location(), player_start.get_actor_location()))
        component = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
        component.modify()

        # Readable distance fog: visible atmosphere without hiding the stone.
        set_if_exists(component, "fog_density", 0.02)
        set_if_exists(component, "fog_height_falloff", 0.05)
        set_if_exists(component, "fog_height_offset", 0.0)
        sky_blue = unreal.LinearColor(0.42, 0.62, 0.86, 1.0)
        set_if_exists(component, "fog_inscattering_color", sky_blue)
        set_if_exists(component, "fog_inscattering_luminance", sky_blue)
        set_if_exists(component, "start_distance", 3000.0)
        set_if_exists(component, "fog_max_opacity", 0.72)

        # A softer lower layer gives the river/cliffs atmosphere without fogging
        # the stone's face and tears.
        set_if_exists(component, "second_fog_density", 0.018)
        set_if_exists(component, "second_fog_height_falloff", 0.12)
        set_if_exists(component, "second_fog_height_offset", -250.0)
        set_if_exists(component, "second_fog_color", unreal.Color(115, 155, 185, 255))

        # Keep volumetric contribution restrained and readable.
        set_if_exists(component, "volumetric_fog", True)
        set_if_exists(component, "b_enable_volumetric_fog", True)
        set_if_exists(component, "enable_volumetric_fog", True)
        set_if_exists(component, "volumetric_fog_albedo", unreal.LinearColor(0.55, 0.68, 0.84, 1.0))
        set_if_exists(component, "volumetric_fog_extinction_scale", 0.35)
        set_if_exists(component, "volumetric_fog_view_distance", 12000.0)
        set_if_exists(component, "volumetric_fog_start_distance", 3000.0)
        set_if_exists(component, "volumetric_fog_scattering_distribution", 0.2)

    for actor in editor.get_all_level_actors():
        if isinstance(actor, unreal.DirectionalLight):
            log("sun_after %s %s" % (actor.get_actor_label(), actor.get_actor_rotation()))
            if not any(actor.get_actor_label() == name and actor.get_actor_rotation() == rotation
                       for name, rotation in directional_rotations):
                raise RuntimeError("Directional Light rotation changed unexpectedly")

    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, False)
    log("saved subtle blue-gray river gorge fog")


run()
