"""Find overlapping prototype surfaces in an Unreal OBJ export and apply depth bias.

Outside Unreal: python Tools/Unreal/fix_blockout_z_fighting.py Saved/ZFighting/scene.obj
In Unreal: run this script with the level open and NEN_APPLY_ZFIGHT=1 to save.
Without that environment variable the Unreal run only validates the target list.
"""
import json
import math
import os
import sys
from collections import defaultdict
from pathlib import Path

MATERIAL = "MI_PrototypeGrid_Gray"
SOURCE = "/Game/LevelPrototyping/Materials/"
GENERATED = "/Game/Environment/ZFighting/"
PROJECT = Path(__file__).resolve().parents[2]
PLAN = PROJECT / "Saved/ZFighting/blockout_plan.json"
LEVEL = "/Game/ThirdPerson/Lvl_ThirdPerson"
TOLERANCE = 0.05


def cross(a, b, point):
    return (b[0] - a[0]) * (point[1] - a[1]) - (b[1] - a[1]) * (point[0] - a[0])


def intersection_area(subject, clip):
    if cross(*clip) < 0:
        clip = clip[::-1]
    polygon = list(subject)
    for a, b in zip(clip, clip[1:] + clip[:1]):
        if not polygon:
            return 0
        points, polygon = polygon, []
        previous = points[-1]
        dp = cross(a, b, previous)
        for current in points:
            dc = cross(a, b, current)
            if (dc >= 0) != (dp >= 0):
                fraction = dp / (dp - dc)
                polygon.append(tuple(x + fraction * (y - x) for x, y in zip(previous, current)))
            if dc >= 0:
                polygon.append(current)
            previous, dp = current, dc
    if len(polygon) < 3:
        return 0
    origin = polygon[0]
    return abs(sum(cross(origin, a, b) for a, b in zip(polygon[1:], polygon[2:]))) / 2


def make_plan(scene):
    vertices = [(0, 0, 0)]
    planes = defaultdict(list)
    actor = material = ""
    with scene.open(encoding="utf-8-sig") as file:
        for line in file:
            tokens = line.split()
            if not tokens:
                continue
            kind, *values = tokens
            if kind == "v":
                vertices.append(tuple(map(float, values[:3])))
            elif kind == "g":
                actor = values[0]
            elif kind == "usemtl":
                material = values[0]
            elif kind == "f" and material == MATERIAL and "_UAID_" in actor:
                points = [vertices[int(value.partition("/")[0])] for value in values]
                for i in range(1, len(points) - 1):
                    triangle = [points[0], points[i], points[i + 1]]
                    for axis in range(3):
                        heights = [p[axis] for p in triangle]
                        if max(heights) - min(heights) > 0.005:
                            continue
                        projected = [p[:axis] + p[axis + 1:] for p in triangle]
                        orientation = cross(*projected)
                        if abs(orientation) < 2:
                            continue
                        u, v = zip(*projected)
                        plane = sum(heights) / 3
                        planes[axis, orientation > 0].append(
                            (min(u), max(u), min(v), max(v), plane, projected, actor))
    edges = defaultdict(set)
    for faces in planes.values():
        active = []
        for face in sorted(faces, key=lambda item: item[0]):
            u0, u1, v0, v1, plane, triangle, actor = face
            active = [other for other in active if other[1] > u0]
            for other in active:
                other_actor = other[6]
                if actor == other_actor or other_actor in edges[actor]:
                    continue
                if min(v1, other[3]) <= max(v0, other[2]) or abs(plane - other[4]) > TOLERANCE:
                    continue
                if intersection_area(triangle, other[5]) > 1:
                    edges[actor].add(other_actor)
                    edges[other_actor].add(actor)
            active.append(face)
    colors = {}
    for actor in sorted((a for a in edges if edges[a]), key=lambda a: (-len(edges[a]), a)):
        used = {colors[neighbor] for neighbor in edges[actor] if neighbor in colors}
        colors[actor] = next(i for i in range(len(used) + 1) if i not in used)
    assert all(colors[a] != colors[b] for a in colors for b in edges[a])
    report = {"pairs": sum(len(edges[a]) for a in colors) // 2, "levels": colors}
    PLAN.parent.mkdir(parents=True, exist_ok=True)
    PLAN.write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(f"{report['pairs']} overlapping pairs across {len(colors)} actors. "
          f"{sum(level > 0 for level in colors.values())} material overrides proposed.")


def apply_in_editor(unreal):
    import hashlib

    editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    if editor.get_game_world():
        raise RuntimeError("Stop Play before running the batch.")
    world = editor.get_editor_world()
    if world.get_path_name().split(".")[0] != LEVEL:
        if not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(LEVEL):
            raise RuntimeError(f"Could not load {LEVEL}")
    plan = json.loads(PLAN.read_text(encoding="utf-8"))
    lib = unreal.EditorAssetLibrary
    edit = unreal.MaterialEditingLibrary
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    by_name = {actor.get_name(): actor for actor in actors}
    missing = set(plan["levels"]) - by_name.keys()
    if missing:
        partition = unreal.WorldPartitionBlueprintLibrary
        descriptors = partition.get_actor_descs()
        guids = [desc.guid for desc in descriptors if str(desc.name) in missing]
        if guids:
            partition.load_actors(guids)
            actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
            by_name = {actor.get_name(): actor for actor in actors}
    original_path = SOURCE + MATERIAL + "." + MATERIAL
    signature = hashlib.sha256(PLAN.read_bytes()).hexdigest()[:10]
    targets = []
    skipped = 0
    for name, level in sorted(plan["levels"].items()):
        actor = by_name.get(name)
        if not actor:
            skipped += 1
            unreal.log_warning(f"ZFIGHT: Skipping absent actor {name}")
            continue
        components = actor.get_components_by_class(unreal.StaticMeshComponent)
        if len(components) != 1 or isinstance(components[0], unreal.InstancedStaticMeshComponent):
            raise RuntimeError(f"Expected one ordinary mesh component on {name}")
        component = components[0]
        instance_name = f"MI_Nen_BlockoutDepth_{signature}_{level:02d}"
        accepted = {original_path}
        if level:
            accepted.add(GENERATED + instance_name + "." + instance_name)
        slots = []
        for index in range(component.get_num_materials()):
            material = component.get_material(index)
            if material and material.get_path_name() in accepted:
                slots.append(index)
        if not slots:
            raise RuntimeError(f"Prototype material changed on {name}. Re-export before applying.")
        if level:
            targets.append((component, slots, instance_name, level))
    unreal.log(f"ZFIGHT: Matched {len(plan['levels']) - skipped} actors from {plan['pairs']} exported pairs. "
               f"{len(targets)} actors targeted for material overrides.")
    if os.environ.get("NEN_APPLY_ZFIGHT") != "1":
        return
    parent = lib.load_asset(SOURCE + "M_PrototypeGrid")
    original = lib.load_asset(original_path)
    prop = unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET
    if not parent or not original or original.get_editor_property("parent") != parent:
        raise RuntimeError("Prototype material hierarchy changed.")
    if parent.get_editor_property("use_material_attributes") or edit.get_material_property_input_node(parent, prop):
        raise RuntimeError("Prototype material already uses World Position Offset or material attributes.")
    def make_parent(level):
        parent_path = GENERATED + f"M_Nen_BlockoutDepth_{signature}_{level:02d}"
        if lib.does_asset_exist(parent_path):
            return lib.load_asset(parent_path)
        copy = lib.duplicate_asset(parent.get_path_name(), parent_path)
        if not copy:
            raise RuntimeError("Could not duplicate prototype parent.")
        amount = edit.create_material_expression(copy, unreal.MaterialExpressionConstant, -250, 650)
        amount.set_editor_property("r", float(level))
        camera = edit.create_material_expression(copy, unreal.MaterialExpressionCameraPositionWS, -700, 650)
        center = edit.create_material_expression(copy, unreal.MaterialExpressionObjectPositionWS, -700, 780)
        direction = edit.create_material_expression(copy, unreal.MaterialExpressionSubtract, -500, 650)
        normalize = edit.create_material_expression(copy, unreal.MaterialExpressionNormalize, -350, 550)
        offset = edit.create_material_expression(copy, unreal.MaterialExpressionMultiply, -150, 550)
        connections = ((center, direction, "A"), (camera, direction, "B"),
                       (direction, normalize, "VectorInput"), (normalize, offset, "A"),
                       (amount, offset, "B"))
        for source, destination, pin in connections:
            if not edit.connect_material_expressions(source, "", destination, pin):
                raise RuntimeError(f"Could not connect {destination.get_class().get_name()} pin {pin}")
        if not edit.connect_material_property(offset, "", prop):
            raise RuntimeError("Could not connect World Position Offset.")
        edit.recompile_material(copy)
        if not lib.save_loaded_asset(copy, False):
            raise RuntimeError("Could not save depth bias parent.")
        return copy


    instances = {}
    for _, _, instance_name, level in targets:
        if level in instances:
            continue
        path = GENERATED + instance_name
        instance = lib.load_asset(path) if lib.does_asset_exist(path) else lib.duplicate_asset(original_path, path)
        if not instance:
            raise RuntimeError(f"Could not create {path}")
        edit.set_material_instance_parent(instance, make_parent(level))
        edit.update_material_instance(instance)
        if not lib.save_loaded_asset(instance, False):
            raise RuntimeError(f"Could not save {path}")
        instances[level] = instance
    changes = 0
    with unreal.ScopedEditorTransaction("Apply Nen blockout depth bias"):
        for component, slots, _, level in targets:
            instance = instances[level]
            for index in slots:
                if component.get_material(index) != instance:
                    component.get_owner().modify()
                    component.modify()
                    component.set_material(index, instance)
                    if component.get_material(index) != instance:
                        raise RuntimeError(f"Material assignment failed on {component.get_path_name()}")
                    changes += 1
    if changes and not unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, False):
        raise RuntimeError("Package save failed.")
    unreal.log(f"ZFIGHT: Saved {changes} material overrides on {len(targets)} candidate actors.")


if __name__ == "__main__":
    try:
        import unreal
    except ImportError:
        make_plan(Path(sys.argv[1]))
    else:
        apply_in_editor(unreal)

