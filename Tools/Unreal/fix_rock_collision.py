"""Make the rocks collide where you see them.

The import gave each rock one convex shape, which fills in hollows and overhangs, so big scaled-up
rocks had invisible walls. This uses the visible triangles instead (the rocks are low-poly and never move).

Stop playing first. Then, in the open editor's Output Log, set the box to Cmd and enter:
    py "C:/Dev/git/Nen_A_Co_op-/Tools/Unreal/fix_rock_collision.py"
Safe to run again: rocks that are already set are left alone.
"""
import unreal

MESHES = "/Game/Environment/Rocks/Meshes"
WANTED = unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE


def use_visible_shape(mesh):
    """Returns True if the mesh had to be changed."""
    body = mesh.get_editor_property("body_setup")
    if body.get_editor_property("collision_trace_flag") == WANTED:
        return False
    mesh.modify()
    body.set_editor_property("collision_trace_flag", WANTED)
    return True


def fix(save=True):
    lib = unreal.EditorAssetLibrary
    changed, already, failed = 0, 0, []
    for path in lib.list_assets(MESHES, recursive=True):
        mesh = lib.load_asset(path)
        if not isinstance(mesh, unreal.StaticMesh):
            continue
        if not mesh.get_editor_property("body_setup"):
            failed.append(mesh.get_name())
        elif not use_visible_shape(mesh):
            already += 1
        elif save and not lib.save_loaded_asset(mesh, False):
            failed.append(mesh.get_name())
        else:
            changed += 1
    unreal.log("ROCKS: collision fixed on %d rocks, %d were already fine" % (changed, already))
    if failed:
        unreal.log_error("ROCKS: could not fix or save: " + ", ".join(failed))
    return changed, already, failed


if __name__ == "__main__":
    fix()
