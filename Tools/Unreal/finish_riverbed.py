"""Round Nen riverbed banks and reuse the tested static collision meshes.

Launch Unreal Editor with -ExecutePythonScript pointing at this file.
Preview by default. Set NEN_APPLY_RIVERBED_FINISH=1 to save the asset and actor edits.
Works whether the hidden original floor actors are still present or have been deleted.
"""
import os
import re

import unreal

LEVEL = "/Game/ThirdPerson/Lvl_ThirdPerson"
FOLDER = "RiverLVL1_PlayerA/RiverBed"
DEST = "/Game/Environment/Riverbed"
ROUND_RADIUS_CM = 160.0
TRACE_MODE = unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE
NO_COLLISION = unreal.CollisionEnabled.NO_COLLISION


def prepare_mesh(source):
    dynamic = unreal.DynamicMesh()
    options = unreal.GeometryScriptCopyMeshFromAssetOptions()
    lod = unreal.GeometryScriptMeshReadLOD()
    lod.set_editor_property("lod_type", unreal.GeometryScriptLODType.SOURCE_MODEL)
    _, outcome = unreal.GeometryScript_AssetUtils.copy_mesh_from_static_mesh(
        source, dynamic, options, lod)
    queries = unreal.GeometryScript_MeshQueries
    if not queries.get_is_closed_mesh(dynamic):
        raise RuntimeError(f"{source.get_name()} is not a closed source mesh: {outcome}")
    _, initial_volume = queries.get_mesh_volume_area(dynamic)
    unreal.log_warning(f"RIVER FINISH: {source.get_name()} source signed volume {initial_volume:.0f}.")
    if initial_volume < 0:
        unreal.GeometryScript_Normals.flip_normals(dynamic)
        initial_volume = -initial_volume

    # Stretch the vertical axis while rounding so the bank curves reach
    # 160 cm in plan, with only 40 cm of rounding through the bed's height.
    transforms = unreal.GeometryScript_MeshTransforms
    transforms.scale_mesh(dynamic, unreal.Vector(1, 1, 4))
    grid = unreal.GeometryScript3DGridParameters()
    grid.set_editor_property("size_method", unreal.GeometryScriptGridSizingMethod.GRID_CELL_SIZE)
    bounds = queries.get_mesh_bounding_box(dynamic)
    diagonal = bounds.max - bounds.min
    grid.set_editor_property("grid_cell_size", max(32.0, max(diagonal.x, diagonal.y, diagonal.z) / 250.0))
    morphology = unreal.GeometryScriptMorphologyOptions()
    morphology.set_editor_property("sdf_grid_parameters", grid)
    morphology.set_editor_property("operation", unreal.GeometryScriptMorphologicalOpType.OPEN)
    morphology.set_editor_property("distance", ROUND_RADIUS_CM)
    unreal.GeometryScript_MeshVoxelProcessing.apply_mesh_morphology(dynamic, morphology)
    transforms.scale_mesh(dynamic, unreal.Vector(1, 1, 0.25))
    unreal.GeometryScript_MeshSimplification.apply_simplify_to_tolerance(
        dynamic, 3.0, unreal.GeometryScriptSimplifyMeshOptions())
    unreal.GeometryScript_Normals.set_per_vertex_normals(dynamic)
    unreal.GeometryScript_UVs.set_num_uv_sets(dynamic, 1)
    projection = unreal.Transform()
    projection.set_editor_property("scale3d", unreal.Vector(100, 100, 100))
    unreal.GeometryScript_UVs.set_mesh_u_vs_from_box_projection(
        dynamic, 0, projection, unreal.GeometryScriptMeshSelection())
    _, volume = queries.get_mesh_volume_area(dynamic)
    if (not queries.get_is_closed_mesh(dynamic)
            or not 0.90 <= volume / initial_volume <= 1.03):
        raise RuntimeError(f"Rounded surface validation failed for {source.get_name()}: volume ratio {volume / initial_volume:.4f}.")
    unreal.log_warning(f"RIVER FINISH: {source.get_name()} worn profile validated, "
                       f"{dynamic.get_triangle_count()} triangles, "
                       f"volume ratio {volume / initial_volume:.5f}.")
    return dynamic


def asset_for(name, dynamic, material, collider):
    assets = unreal.EditorAssetLibrary
    path = f"{DEST}/{name}"
    if assets.does_asset_exist(path):
        mesh = assets.load_asset(path)
    else:
        options = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
        options.set_editor_property("enable_recompute_normals", False)
        options.set_editor_property("enable_collision", True)
        options.set_editor_property("collision_mode", TRACE_MODE)
        mesh, outcome = unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(
            dynamic, path, options)
        if not isinstance(mesh, unreal.StaticMesh):
            raise RuntimeError(f"Could not create {path}: {outcome}")
    mesh.set_material(0, material)
    mesh.set_editor_property("complex_collision_mesh", collider)
    body = mesh.get_editor_property("body_setup")
    if not body:
        raise RuntimeError(f"No collision body on {path}")
    body.set_editor_property("collision_trace_flag", TRACE_MODE)
    mesh_editor = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    unreal.log_warning(f"RIVER FINISH: {name} section 0 collision before repair: "
                       f"{mesh_editor.is_section_collision_enabled(mesh, 0, 0)}")
    mesh_editor.enable_section_collision(mesh, True, 0, 0)
    if not assets.save_loaded_asset(mesh, False):
        raise RuntimeError(f"Could not save {path}")
    return mesh


def verify(actors, beds, old_floors, world):
    bed_actors = [actor for actor, _, _ in beds]
    for _, component, name in beds:
        mesh = component.get_editor_property("static_mesh")
        collider = mesh.get_editor_property("complex_collision_mesh")
        expected_collider = name.removesuffix("_SoftBanks") + "_RiverWorn"
        if (not collider or collider.get_name() != expected_collider
                or mesh.get_name() != name or component.get_collision_enabled() == NO_COLLISION
                or str(component.get_collision_profile_name()) != "BlockAll"
                or mesh.get_editor_property("body_setup").get_editor_property("collision_trace_flag") != TRACE_MODE):
            raise RuntimeError(f"Collision configuration did not persist for {name}")
    if any(component.get_collision_enabled() != NO_COLLISION for _, component in old_floors):
        raise RuntimeError("Hidden original floors still have collision.")
    for actor in bed_actors:
        center, extent = actor.get_actor_bounds(False)
        ignored = [other for other in actors if other != actor]
        hits = 0
        for x in (-0.65, -0.3, 0, 0.3, 0.65):
            for y in (-0.65, -0.3, 0, 0.3, 0.65):
                start = unreal.Vector(center.x + x * extent.x, center.y + y * extent.y,
                                      center.z + extent.z + 100)
                finish = unreal.Vector(start.x, start.y, center.z - extent.z - 100)
                result = unreal.SystemLibrary.line_trace_single_for_objects(
                    world, start, finish, [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1], False,
                    ignored, unreal.DrawDebugTrace.NONE, True)
                if result is not None:
                    blocking, _, _, _, _, _, _, normal, _, hit_actor, *_ = result.to_tuple()
                    if blocking and hit_actor == actor:
                        if normal.z < 0.5:
                            raise RuntimeError(f"Unexpected downward trace normal on {actor.get_actor_label()}")
                        hits += 1
        if not hits:
            raise RuntimeError(f"No downward collision traces hit {actor.get_actor_label()}")
        unreal.log_warning(f"RIVER FINISH: {actor.get_actor_label()} passed {hits} downward collision traces.")


def main():
    editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    if editor.get_game_world():
        raise RuntimeError("Stop Play before editing the riverbed.")
    world = editor.get_editor_world()
    if not world or world.get_path_name().split(".")[0] != LEVEL:
        if not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(LEVEL):
            raise RuntimeError(f"Could not load {LEVEL}")
        world = editor.get_editor_world()
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    beds, old_floors = [], []
    for actor in actors:
        folder, label = str(actor.get_folder_path()), actor.get_actor_label()
        if folder == FOLDER + "/Connected" and re.fullmatch(r"SM_Riverbed_Connected_0[1-3]", label):
            beds.append((actor, actor.get_component_by_class(unreal.StaticMeshComponent), label + "_SoftBanks"))
        if folder == FOLDER and re.fullmatch(r"Riverbed[0-9]+", label, re.IGNORECASE):
            component = actor.get_component_by_class(unreal.StaticMeshComponent)
            if not component or component.get_editor_property("visible"):
                raise RuntimeError(f"Original floor still visible or unexpected: {label}")
            old_floors.append((actor, component))
    if len(beds) != 3:
        raise RuntimeError(f"Expected 3 connected riverbed actors, found {len(beds)}")
    apply = os.environ.get("NEN_APPLY_RIVERBED_FINISH") == "1"
    if not apply and all(component.get_editor_property("static_mesh").get_name() == name for _, component, name in beds):
        verify(actors, beds, old_floors, world)
        return
    assets = unreal.EditorAssetLibrary
    jobs = []
    for actor, component, name in beds:
        source = assets.load_asset(f"{DEST}/{actor.get_actor_label()}")
        expected = {source.get_name(), actor.get_actor_label() + "_RoundedCollision", actor.get_actor_label() + "_RiverWorn", name}
        if component.get_editor_property("static_mesh").get_name() not in expected:
            raise RuntimeError(f"Mesh changed on {actor.get_actor_label()}")
        collider = assets.load_asset(f"{DEST}/{actor.get_actor_label()}_RiverWorn")
        if not collider:
            raise RuntimeError(f"Missing tested collision mesh for {actor.get_actor_label()}")
        jobs.append((actor, component, name, prepare_mesh(source), source.get_material(0), collider))
    unreal.log_warning(f"RIVER FINISH: 3 prepared sections. {len(old_floors)} hidden original floors on disk.")
    if os.environ.get("NEN_APPLY_RIVERBED_FINISH") != "1":
        return
    replacements = [(actor, component, asset_for(name, dynamic, material, collider))
                    for actor, component, name, dynamic, material, collider in jobs]
    with unreal.ScopedEditorTransaction("Round riverbed edges and transfer collision"):
        for actor, component, mesh in replacements:
            actor.modify()
            component.modify()
            component.set_static_mesh(mesh)
            component.set_collision_profile_name("BlockAll")
        for actor, component in old_floors:
            if component.get_collision_enabled() != NO_COLLISION:
                actor.modify()
                component.modify()
                component.set_collision_enabled(NO_COLLISION)
        verify(actors, beds, old_floors, world)
    if not unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, False):
        raise RuntimeError("Could not save riverbed actor changes.")
    unreal.log_warning("RIVER FINISH: Saved rounded riverbed meshes and collision.")


if __name__ == "__main__":
    main()

