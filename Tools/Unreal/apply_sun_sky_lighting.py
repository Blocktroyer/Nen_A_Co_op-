"""Apply the requested directional sun and skylight look settings."""
import unreal


LEVEL = "/Game/ThirdPerson/Lvl_ThirdPerson"


def log(message):
    unreal.log("SUN_SKY: " + message)


def set_if_exists(obj, name, value):
    try:
        obj.set_editor_property(name, value)
        log("%s=%s" % (name, value))
        return True
    except Exception as exc:
        log("skipped %s (%s)" % (name, exc))
        return False


def run():
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(LEVEL)
    editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    actors = editor.get_all_level_actors()
    sun = next((a for a in actors if isinstance(a, unreal.DirectionalLight)), None)
    sky = next((a for a in actors if isinstance(a, unreal.SkyLight)), None)
    if not sun:
        raise RuntimeError("DirectionalLight not found")
    if not sky:
        raise RuntimeError("SkyLight not found")

    with unreal.ScopedEditorTransaction("Tune sun and ambient environment lighting"):
        sun.modify()
        desired_rotation = unreal.Rotator()
        desired_rotation.pitch = -35.0
        desired_rotation.yaw = -30.0
        desired_rotation.roll = 0.0
        sun.set_actor_rotation(desired_rotation, False)
        sun_component = sun.get_component_by_class(unreal.DirectionalLightComponent)
        sun_component.modify()
        set_if_exists(sun_component, "light_color", unreal.Color(255, 244, 220, 255))
        set_if_exists(sun_component, "volumetric_scattering_intensity", 2.0)
        set_if_exists(sun_component, "enable_light_shaft_bloom", True)
        set_if_exists(sun_component, "light_shaft_bloom_enable", True)
        set_if_exists(sun_component, "light_shaft_bloom_scale", 0.35)
        set_if_exists(sun_component, "light_shaft_bloom_threshold", 0.8)

        sky.modify()
        sky_component = sky.get_component_by_class(unreal.SkyLightComponent)
        sky_component.modify()
        set_if_exists(sky_component, "real_time_capture", True)
        set_if_exists(sky_component, "real_time_capture_enabled", True)
        set_if_exists(sky_component, "intensity", 2.0)

    log("sun_rotation=%s" % sun.get_actor_rotation())
    log("skylight=%s" % sky.get_actor_label())
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, False)
    log("saved sun and skylight settings")


run()
