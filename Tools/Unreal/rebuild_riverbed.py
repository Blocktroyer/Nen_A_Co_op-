"""Rebuild Nen's rectangular RiverBed blockout as connected render meshes.

Runs in Unreal 5.7 with Geometry Script and Python enabled.
By default reports a dry run. Set NEN_APPLY_RIVERBED=1 to create and save assets.
The old floor components remain in the level with their collision intact.
"""
import os
import re
from collections import Counter
from itertools import product

import unreal

LEVEL = "/Game/ThirdPerson/Lvl_ThirdPerson"
FOLDER = "RiverLVL1_PlayerA/RiverBed"
DEST = "/Game/Environment/Riverbed"
FLOOR = "/Engine/MapTemplates/SM_Template_Map_Floor.SM_Template_Map_Floor"
STEPS = ((-1, 0, 0), (1, 0, 0), (0, -1, 0), (0, 1, 0), (0, 0, -1), (0, 0, 1))


def xyz(vector):
    return (vector.x, vector.y, vector.z)


def neighbor(cell, step):
    return tuple(a + b for a, b in zip(cell, step))


def sources(actors):
    result = []
    for actor in actors:
        if str(actor.get_folder_path()) != FOLDER:
            continue
        if not re.fullmatch(r"Riverbed[0-9]+", actor.get_actor_label(), re.IGNORECASE):
            continue
        if not isinstance(actor, unreal.StaticMeshActor):
            raise RuntimeError(f"Unexpected riverbed actor: {actor.get_name()}")
        component = actor.get_component_by_class(unreal.StaticMeshComponent)
        mesh = component.get_editor_property("static_mesh")
        transform = component.get_world_transform()
        q = transform.rotation
        if mesh.get_path_name() != FLOOR or max(abs(q.x), abs(q.y), abs(q.z)) > 1e-6:
            raise RuntimeError(f"Unexpected riverbed mesh or rotation: {actor.get_name()}")
        bounds = mesh.get_bounding_box()
        position = xyz(transform.translation)
        scale = xyz(transform.scale3d)
        if min(scale) <= 0:
            raise RuntimeError(f"Unexpected riverbed scale: {actor.get_name()}")
        # The source mesh has sub-millimeter residue at its nominal box edges.
        corners = [
            tuple(round(p + s * round(b, 2), 2) for p, s, b in zip(position, scale, xyz(corner)))
            for corner in (bounds.min, bounds.max)
        ]
        result.append((actor, component, corners))
    if len(result) != 55:
        raise RuntimeError(f"Expected 55 riverbed floors in the saved map, found {len(result)}.")
    return result


def union_sections(boxes):
    coordinates = [sorted({point[axis] for box in boxes for point in box}) for axis in range(3)]
    indices = [{value: i for i, value in enumerate(values)} for values in coordinates]
    occupied = set()
    for low, high in boxes:
        occupied.update(product(*(range(index[a], index[b]) for index, a, b in zip(indices, low, high))))
    remaining = set(occupied)
    sections = []
    while remaining:
        seed = min(remaining)
        remaining.remove(seed)
        cells = [seed]
        for cell in cells:
            for step in STEPS:
                other = neighbor(cell, step)
                if other in remaining:
                    remaining.remove(other)
                    cells.append(other)
        sections.append(cells)
    return coordinates, sections


def build_section(coordinates, cells):
    occupied = set(cells)
    origin = tuple(coordinates[axis][min(cell[axis] for cell in cells)] for axis in range(3))
    vertices, triangles, indices = [], [], {}
    for cell in sorted(cells):
        for side, step in enumerate(STEPS):
            if neighbor(cell, step) in occupied:
                continue
            axis, positive = divmod(side, 2)
            u, v = (axis + 1) % 3, (axis + 2) % 3
            quad = []
            for du, dv in ((0, 0), (1, 0), (1, 1), (0, 1)):
                point = list(cell)
                point[axis] += positive
                point[u] += du
                point[v] += dv
                key = tuple(point)
                if key not in indices:
                    indices[key] = len(vertices)
                    vertices.append(tuple(values[i] - base for values, i, base in zip(coordinates, key, origin)))
                quad.append(indices[key])
            if not positive:
                quad.reverse()
            a, b, c, d = quad
            triangles.extend(((a, b, c), (a, c, d)))
    edges = Counter(tuple(sorted((a, b))) for tri in triangles for a, b in zip(tri, tri[1:] + tri[:1]))
    if any(count != 2 for count in edges.values()):
        raise RuntimeError("Riverbed union has an open or non-manifold edge.")
    return origin, vertices, triangles


def river_material():
    assets = unreal.EditorAssetLibrary
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    path = f"{DEST}/M_Riverbed"
    if assets.does_asset_exist(path):
        return assets.load_asset(path)
    material = tools.create_asset("M_Riverbed", DEST, unreal.Material, unreal.MaterialFactoryNew())
    edit = unreal.MaterialEditingLibrary
    prop = unreal.MaterialProperty

    def node(kind, x, y, **properties):
        expression = edit.create_material_expression(material, getattr(unreal, "MaterialExpression" + kind), x, y)
        for key, value in properties.items():
            expression.set_editor_property(key, value)
        return expression

    def connect(source, target, pin):
        if not edit.connect_material_expressions(source, "", target, pin):
            raise RuntimeError(f"Could not connect riverbed material input {pin}")

    position = node("WorldPosition", -850, 0)
    size = node("ScalarParameter", -850, 175, parameter_name="Patch Size (cm)", default_value=360.0)
    scaled = node("Divide", -650, 0)
    noise = node("Noise", -440, 0, scale=1.0, quality=1, levels=2, output_min=0.0, output_max=1.0)
    dark = node("VectorParameter", -500, -300, parameter_name="Dark Stone", default_value=unreal.LinearColor(0.10, 0.083, 0.064, 1.0))
    light = node("VectorParameter", -500, -150, parameter_name="Light Stone", default_value=unreal.LinearColor(0.22, 0.195, 0.155, 1.0))
    color = node("LinearInterpolate", -170, -150)
    rough = node("ScalarParameter", -170, 180, parameter_name="Roughness", default_value=0.85)
    for source, target, pin in ((position, scaled, "A"), (size, scaled, "B"), (scaled, noise, ""),
                                (dark, color, "A"), (light, color, "B"), (noise, color, "Alpha")):
        connect(source, target, pin)
    if not edit.connect_material_property(color, "", prop.MP_BASE_COLOR):
        raise RuntimeError("Could not connect riverbed base color.")
    if not edit.connect_material_property(rough, "", prop.MP_ROUGHNESS):
        raise RuntimeError("Could not connect riverbed roughness.")
    edit.recompile_material(material)
    if not assets.save_loaded_asset(material, False):
        raise RuntimeError("Could not save riverbed material.")
    return material


def make_mesh(name, vertices, triangles, material):
    path = f"{DEST}/{name}"
    assets = unreal.EditorAssetLibrary
    if assets.does_asset_exist(path):
        return assets.load_asset(path)
    buffers = unreal.GeometryScriptSimpleMeshBuffers()
    buffers.set_editor_property("vertices", [unreal.Vector(*point) for point in vertices])
    buffers.set_editor_property("triangles", [unreal.IntVector(*tri) for tri in triangles])
    dynamic = unreal.DynamicMesh()
    unreal.GeometryScript_MeshEdits.append_buffers_to_mesh(dynamic, buffers)
    if dynamic.get_triangle_count() != len(triangles):
        raise RuntimeError(f"Unreal rejected triangles for {name}.")
    unreal.GeometryScript_MeshSimplification.apply_simplify_to_planar(
        dynamic, unreal.GeometryScriptPlanarSimplifyOptions())
    unreal.GeometryScript_Normals.set_per_face_normals(dynamic)
    unreal.GeometryScript_UVs.set_num_uv_sets(dynamic, 1)
    projection = unreal.Transform()
    projection.set_editor_property("scale3d", unreal.Vector(100, 100, 100))
    unreal.GeometryScript_UVs.set_mesh_u_vs_from_box_projection(
        dynamic, 0, projection, unreal.GeometryScriptMeshSelection())
    unreal.log_warning(f"RIVER: {name} simplified from {len(triangles)} to {dynamic.get_triangle_count()} triangles.")
    options = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
    options.set_editor_property("enable_recompute_normals", False)
    mesh, outcome = unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(dynamic, path, options)
    if not isinstance(mesh, unreal.StaticMesh):
        raise RuntimeError(f"Could not create {name}: {outcome}")
    mesh.set_material(0, material)
    if not assets.save_loaded_asset(mesh, False):
        raise RuntimeError(f"Could not save {name}")
    return mesh


def main():
    editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    if editor.get_game_world():
        raise RuntimeError("Stop Play before rebuilding the riverbed.")
    world = editor.get_editor_world()
    if not world or world.get_path_name().split(".")[0] != LEVEL:
        if not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(LEVEL):
            raise RuntimeError(f"Could not open {LEVEL}")
    actor_editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    actors = actor_editor.get_all_level_actors()
    source = sources(actors)
    coords, groups = union_sections([corners for _, _, corners in source])
    sections = [build_section(coords, cells) for cells in groups]
    labels = {actor.get_actor_label(): actor for actor in actors
              if str(actor.get_folder_path()) == FOLDER + "/Connected"}
    visible_source = sum(component.get_editor_property("visible") for _, component, _ in source)
    unreal.log_warning(f"RIVER: {len(source)} source floors ({visible_source} rendered), "
                       f"{len(sections)} connected sections, {sum(len(s[2]) for s in sections)} triangles, "
                       f"{len(labels)} replacement actors already present.")
    if labels:
        expected = {f"SM_Riverbed_Connected_{i:02d}" for i in range(1, len(sections) + 1)}
        if set(labels) != expected or visible_source:
            raise RuntimeError("The saved riverbed replacement is incomplete.")
        for index, (origin, _, _) in enumerate(sections, 1):
            name = f"SM_Riverbed_Connected_{index:02d}"
            actor = labels[name]
            component = actor.get_component_by_class(unreal.StaticMeshComponent)
            mesh = component.get_editor_property("static_mesh")
            material = component.get_material(0)
            if (not mesh or mesh.get_path_name() != f"{DEST}/{name}.{name}"
                    or not material or material.get_path_name() != f"{DEST}/M_Riverbed.M_Riverbed"
                    or not component.get_editor_property("visible")
                    or component.get_collision_enabled() != unreal.CollisionEnabled.NO_COLLISION
                    or any(abs(a - b) > 0.01 for a, b in zip(xyz(actor.get_actor_location()), origin))):
                raise RuntimeError(f"Unexpected saved replacement settings on {name}.")
        collision = Counter(str(component.get_collision_enabled()) for _, component, _ in source)
        unreal.log_warning(f"RIVER: Verified replacement locations, material, visibility and collision. "
                           f"Original floor collision modes: {dict(collision)}")
        return
    if os.environ.get("NEN_APPLY_RIVERBED") != "1":
        return
    material = river_material()
    jobs = []
    for index, (origin, vertices, triangles) in enumerate(sections, 1):
        name = f"SM_Riverbed_Connected_{index:02d}"
        mesh = make_mesh(name, vertices, triangles, material)
        jobs.append((name, origin, mesh))
    with unreal.ScopedEditorTransaction("Rebuild connected riverbed"):
        for name, origin, mesh in jobs:
            actor = labels.get(name)
            if not actor:
                actor = actor_editor.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*origin))
                if not actor:
                    raise RuntimeError(f"Could not place {name}")
                actor.set_actor_label(name)
                actor.set_folder_path(FOLDER + "/Connected")
            component = actor.get_component_by_class(unreal.StaticMeshComponent)
            component.modify()
            component.set_static_mesh(mesh)
            if component.get_editor_property("static_mesh") != mesh:
                raise RuntimeError(f"Could not assign {name}")
            component.set_collision_profile_name("NoCollision")
        for actor, component, _ in source:
            actor.modify()
            component.modify()
            component.set_visibility(False)
    if not unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, False):
        raise RuntimeError("Riverbed level packages could not be saved.")
    unreal.log_warning(f"RIVER: Saved {len(jobs)} visible sections and hid {len(source)} original render components.")


if __name__ == "__main__":
    main()

