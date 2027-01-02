"""Build lightweight cloud clusters and the requested post-process moods.

This is intentionally Unreal-native: cloud silhouettes are made from low-poly
engine spheres grouped by label. It avoids a Blender dependency while keeping
the scene editable and cheap.
"""
import unreal

LEVEL = "/Game/ThirdPerson/Lvl_ThirdPerson"
CLOUD_MATERIAL = "/Game/Environment/Toon/MI_Toon_Cloud"
SPHERE = "/Engine/BasicShapes/Sphere"

lib = unreal.EditorAssetLibrary
editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)


def log(msg):
    unreal.log("CLOUDS_PP: " + msg)


def set_if(obj, prop, value):
    try:
        obj.set_editor_property(prop, value)
        return True
    except Exception:
        return False


def actor_by_label(label):
    for actor in editor.get_all_level_actors():
        if actor.get_actor_label() == label:
            return actor
    return None


def make_puff(label, location, scale):
    actor = editor.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*location))
    actor.set_actor_label(label)
    actor.set_folder_path("Clouds")
    actor.set_actor_scale3d(unreal.Vector(*scale))
    actor.set_editor_property("is_spatially_loaded", False)
    component = actor.get_component_by_class(unreal.StaticMeshComponent)
    component.set_editor_property("static_mesh", lib.load_asset(SPHERE))
    component.set_material(0, lib.load_asset(CLOUD_MATERIAL))
    set_if(component, "collision_enabled", unreal.CollisionEnabled.QUERY_ONLY)
    set_if(component, "collision_profile_name", "NoCollision")
    set_if(component, "cast_shadow", False)
    set_if(component, "b_cast_dynamic_shadow", False)
    set_if(component, "b_cast_static_shadow", False)
    return actor


def make_cloud(name, centre, puffs):
    if actor_by_label(name + "_Puff_01"):
        log("kept existing " + name)
        return
    cx, cy, cz = centre
    for i, (offset, scale) in enumerate(puffs, 1):
        ox, oy, oz = offset
        make_puff("%s_Puff_%02d" % (name, i), (cx + ox, cy + oy, cz + oz), scale)
    log("placed " + name)


def cloud_shapes():
    # Relative puff layouts: a broad, low row plus a smaller, higher row.
    large = [
        ((-1500, 0, 0), (15, 10, 5)), ((0, 0, 0), (19, 12, 6)), ((1550, 0, 0), (14, 10, 5)),
        ((-850, 0, 650), (12, 10, 9)), ((450, 0, 850), (14, 11, 10)), ((1550, 0, 550), (9, 8, 8)),
        ((-50, 0, 1450), (10, 8, 9)),
    ]
    wide = [
        ((-1900, 0, 0), (12, 8, 5)), ((-650, 0, 0), (16, 9, 5)), ((700, 0, 0), (17, 9, 5)), ((1900, 0, 0), (11, 8, 5)),
        ((-950, 0, 650), (10, 8, 8)), ((350, 0, 800), (12, 9, 9)), ((1300, 0, 600), (9, 7, 7)),
    ]
    small = [
        ((-850, 0, 0), (9, 7, 5)), ((350, 0, 0), (12, 8, 5)), ((1100, 0, 0), (8, 6, 4)),
        ((-350, 0, 550), (8, 7, 7)), ((550, 0, 650), (8, 7, 7)),
    ]
    wisp = [
        ((-1350, 0, 0), (10, 5, 3)), ((-450, 0, 120), (13, 5, 3)), ((550, 0, 170), (12, 5, 3)), ((1450, 0, 0), (9, 5, 3)),
        ((150, 0, 450), (8, 5, 5)),
    ]
    return large, wide, small, wisp


def build_clouds():
    large, wide, small, wisp = cloud_shapes()
    # Peak is around (-94500, -4000), top approximately z 72800.
    placements = [
        ("SM_Cloud_Large_01", (-103000, -7000, 55200), large, 0),
        ("SM_Cloud_Large_02", (-90000, -9000, 58500), large, 9),
        ("SM_Cloud_Large_03", (-86000, 1800, 54500), large, -7),
        ("SM_Cloud_Wide_01", (-108500, -3500, 61000), wide, -5),
        ("SM_Cloud_Wide_02", (-99500, 4500, 62500), wide, 7),
        ("SM_Cloud_Wide_03", (-87500, -3500, 60000), wide, -10),
        ("SM_Cloud_Small_01", (-106000, 5000, 65000), small, 0),
        ("SM_Cloud_Small_02", (-95500, 8000, 66500), small, 11),
        ("SM_Cloud_Small_03", (-83500, -5500, 63500), small, -8),
        ("SM_Cloud_Small_04", (-93000, -12000, 64500), small, 5),
        ("SM_Cloud_Wisp_01", (-110000, 6000, 67500), wisp, 6),
        ("SM_Cloud_Wisp_02", (-82000, 5000, 68000), wisp, -6),
        ("SM_Cloud_Wisp_03", (-101000, 11000, 69000), wisp, 3),
        ("SM_Cloud_Wisp_04", (-87500, -11500, 67500), wisp, -4),
        ("SM_Cloud_Wide_04", (-97000, -14500, 57000), wide, 0),
        ("SM_Cloud_Small_05", (-112000, -5000, 59000), small, 12),
    ]
    for name, centre, shape, yaw in placements:
        # Rotate the whole group by rotating each puff offset in the horizontal plane.
        import math
        rad = math.radians(yaw)
        rotated = []
        for (ox, oy, oz), scale in shape:
            rx = ox * math.cos(rad) - oy * math.sin(rad)
            ry = ox * math.sin(rad) + oy * math.cos(rad)
            rotated.append(((rx, ry, oz), scale))
        make_cloud(name, centre, rotated)

    # Hide the old volumetric cloud actor, if present.
    for actor in editor.get_all_level_actors():
        if "volumetriccloud" in actor.get_actor_label().lower() or actor.get_class().get_name() == "VolumetricCloud":
            actor.set_actor_hidden_in_game(True)
            set_if(actor, "hidden", True)
            log("hid old volumetric cloud " + actor.get_actor_label())


def bring_clouds_into_view():
    """Compress the distant summit dressing into the playable camera corridor."""
    moved = 0
    for actor in editor.get_all_level_actors():
        if str(actor.get_folder_path()).lower() != "clouds":
            continue
        old = actor.get_actor_location()
        # Original dressing was around x=-100,000 and z=60,000. The playable
        # route is around x=-10,000, so bring the clusters forward and down.
        new_x = -12000.0 + (old.x + 100000.0) * 0.35
        new_y = 3400.0 + (old.y - 0.0) * 0.45
        new_z = 9000.0 + (old.z - 55000.0) * 0.22
        actor.set_actor_location(unreal.Vector(new_x, new_y, new_z), False, False)
        actor.set_actor_scale3d(actor.get_actor_scale3d() * 1.65)
        moved += 1
    log("brought %d cloud puffs into camera view" % moved)


def settings_for(volume):
    settings = volume.get_editor_property("settings")
    return settings


def apply_base(volume):
    s = settings_for(volume)
    set_if(s, "color_saturation", unreal.LinearColor(1.15, 1.15, 1.15, 1.0))
    set_if(s, "color_contrast", unreal.LinearColor(1.05, 1.05, 1.05, 1.0))
    set_if(s, "color_gain", unreal.LinearColor(0.97, 0.99, 1.04, 1.0))
    set_if(s, "bloom_intensity", 0.6)
    set_if(s, "vignette_intensity", 0.2)
    set_if(s, "motion_blur_amount", 0.0)
    volume.set_editor_property("settings", s)


def create_pp(label, loc, size, saturation, temperature=None, bloom=None):
    existing = actor_by_label(label)
    volume = existing or editor.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(*loc))
    volume.set_actor_label(label)
    volume.set_folder_path("Lighting")
    volume.set_actor_location(unreal.Vector(*loc), False, False)
    volume.set_actor_scale3d(unreal.Vector(size[0] / 200.0, size[1] / 200.0, size[2] / 200.0))
    set_if(volume, "unbound", False)
    set_if(volume, "priority", 1.0)
    set_if(volume, "blend_radius", 800.0)
    s = settings_for(volume)
    set_if(s, "color_saturation", unreal.LinearColor(saturation, saturation, saturation, 1.0))
    if temperature is not None:
        set_if(s, "temperature", float(temperature))
    if bloom is not None:
        set_if(s, "bloom_intensity", float(bloom))
    volume.set_editor_property("settings", s)
    log("configured " + label)


def build_postprocess():
    base = None
    for actor in editor.get_all_level_actors():
        if isinstance(actor, unreal.PostProcessVolume) and (str(actor.get_folder_path()).lower() == "lighting" or actor.get_actor_label() == "PostProcessVolume"):
            base = actor
            break
    if base is None:
        base = editor.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
        base.set_actor_label("PPV_Base_Lighting")
        base.set_folder_path("Lighting")
        set_if(base, "unbound", True)
        set_if(base, "priority", 0.0)
    apply_base(base)
    create_pp("PPV_1_Start", (8700, 3400, 1200), (6800, 6000, 4000), 1.20, 6800)
    create_pp("PPV_2_River", (700, 3400, 1700), (9200, 7000, 5000), 1.25, 6500)
    create_pp("PPV_3_Cave", (-6200, 3600, 3500), (4600, 5500, 4600), 1.05, 5800)
    create_pp("PPV_4_Summit", (-10000, 3900, 8300), (8000, 6000, 5000), 1.15, None, 0.9)


def main():
    level.load_level(LEVEL)
    lib.make_directory("/Game/Environment/Clouds")
    build_clouds()
    bring_clouds_into_view()
    build_postprocess()
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, False)
    log("complete")


main()
