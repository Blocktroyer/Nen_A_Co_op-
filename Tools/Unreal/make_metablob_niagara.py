"""Build the metaball particle systems NS_MetaBlobs and NS_BubblingWater, in /Game/VFX/MetaBlobs.

Run with the editor closed, after make_metablob_material.py. The engine's Cascade To Niagara Converter plugin does the
building, so turn it on just for the run (the systems don't need it afterwards):
    UnrealEditor.exe Nen.uproject -EnablePlugins=CascadeToNiagaraConverter
        -ExecutePythonScript="<path>/make_metablob_niagara.py" -unattended -nosplash
Skips a system that already exists, so delete it first to rebuild it.

Each particle is one of the SM_MetaBlob meshes. It swells as it rises, then Evaporate runs from 0 to 1 and M_MetaBlob
eats it away. The systems use local space, so scaling the actor or component scales the whole effect.
"""
import unreal

ROOT = "/Game/VFX/MetaBlobs"
fx = unreal.FXConverterUtilitiesLibrary
lib = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
Stage, Type = unreal.ScriptExecutionCategory, unreal.NiagaraScriptInputType
MOD, DI, ENUM = "/Niagara/Modules/", "/Niagara/DynamicInputs/", "/Niagara/Enums/"


problems = []


def put(target, name, value, *condition):
    """set_parameter only returns False when a name or type is wrong, so keep a list"""
    if target.set_parameter(name, value, *condition) is False:
        problems.append("%s: no such input, or the wrong type" % name)


def script(path, version=None):
    asset = fx.create_asset_data(path + "." + path.rsplit("/", 1)[1])
    return unreal.CreateScriptContextArgs(asset, version) if version else unreal.CreateScriptContextArgs(asset)


def num(v):
    return fx.create_script_input_float(v)


def vec(*v):
    return fx.create_script_input_vector(unreal.Vector(*v))


def enum(path, name):
    return fx.create_script_input_enum("%s%s.%s" % (ENUM, path, path.rsplit("/", 1)[-1]), name)


def rand(low, high):
    r = fx.create_script_context(script(DI + "UniformRange/V2/RandomRangeFloat", [1, 0]))
    put(r, "Minimum", num(low))
    put(r, "Maximum", num(high))
    put(r, "Evaluation Type", enum("ENiagaraRandomnessEvaluation", "Spawn Only"))
    return fx.create_script_input_dynamic(r, Type.FLOAT)


def rand_int(low, high):
    r = fx.create_script_context(script(DI + "UniformRange/V2/RandomRangeInt"))
    put(r, "Minimum", fx.create_script_input_int(low))
    put(r, "Maximum", fx.create_script_input_int(high))
    put(r, "Evaluation Type", enum("ENiagaraRandomnessEvaluation", "Spawn Only"))
    return fx.create_script_input_dynamic(r, Type.INT)


def over_life(points):
    """A curve over the particle's life: [(0 to 1, value), ...]"""
    keys = []
    for t, v in points:
        key = unreal.RichCurveKeyBP()
        key.set_editor_property("time", t)
        key.set_editor_property("value", v)
        key.set_editor_property("interp_mode", unreal.RichCurveInterpMode.RCIM_CUBIC)
        key.set_editor_property("tangent_mode", unreal.RichCurveTangentMode.RCTM_AUTO)
        keys.append(key)
    curve = fx.create_float_curve_di(keys)
    c = fx.create_script_context(script(DI + "ValueFromCurve/FloatFromCurve", [1, 0]))
    put(c, "FloatCurve", fx.create_script_input_di(curve))
    return fx.create_script_input_dynamic(c, Type.FLOAT)


def to_vector(value):
    v = fx.create_script_context(script(DI + "TypeConversions/VectorFromFloat"))
    put(v, "Value", value)
    return fx.create_script_input_dynamic(v, Type.VEC3)


def build(name, material, rate, life, size, radius, squash, rise, drag, grow, evaporate):
    path = ROOT + "/" + name
    if lib.does_asset_exist(path):
        unreal.log("BLOB: kept " + path)
        return
    system = tools.create_asset(name, ROOT, unreal.NiagaraSystem, unreal.NiagaraSystemFactoryNew())
    context = fx.create_system_conversion_context(system)
    em = context.add_empty_emitter("MetaBlobs")
    em.set_local_space(True)

    def add(label, args, stage, **inputs):
        module = em.find_or_add_module_script(label, args, stage)
        for key, value in inputs.items():
            put(module, key.replace("_", " "), value)
        return module

    state = add("EmitterState", script(MOD + "Emitter/EmitterState", [1, 0]), Stage.EMITTER_UPDATE)
    put(state, "Life Cycle Mode", enum("ENiagaraEmitterLifeCycleMode", "Self"))
    put(state, "Inactive Response", enum("ENiagaraInactiveMode", "Complete (Let Particles Finish then Kill Emitter)"))
    put(state, "Loop Behavior", enum("ENiagara_EmitterStateOptions", "Infinite"))
    put(state, "Loop Duration", num(2))
    add("SpawnRate", script(MOD + "Emitter/SpawnRate", [1, 0]), Stage.EMITTER_UPDATE, SpawnRate=num(rate))

    init = add("InitializeParticle", script(MOD + "Spawn/Initialization/V2/InitializeParticle", [1, 0]), Stage.PARTICLE_SPAWN)
    put(init, "Lifetime", rand(*life))
    put(init, "Mesh Scale Mode", enum("ENiagara_SizeScaleMode", "Uniform"))
    put(init, "Mesh Uniform Scale", rand(size[0] / 100, size[1] / 100))     # the meshes are 1 m across

    shape = add("ShapeLocation", script(MOD + "Spawn/Location/V2/ShapeLocation"), Stage.PARTICLE_SPAWN)
    put(shape, "Shape Primitive", enum("Location/ENiagara_LocationShapes", "Cylinder"))
    put(shape, "Cylinder Radius", num(radius))
    put(shape, "Cylinder Height", num(max(size[0] * 0.2, 0.1)))
    put(shape, "Non Uniform Scale", vec(1, squash, 1))

    velocity = fx.create_script_context(script(DI + "Vectors/MakeVector") if lib.does_asset_exist(DI + "Vectors/MakeVector")
                                        else script(DI + "TypeConversions/MakeVector"))
    for axis, value in zip("XYZ", (rand(-rise[0] * 0.3, rise[0] * 0.3), rand(-rise[0] * 0.3, rise[0] * 0.3), rand(*rise))):
        put(velocity, axis, value)
    add("AddVelocity", script(MOD + "Spawn/Velocity/AddVelocity"), Stage.PARTICLE_SPAWN,
        Velocity=fx.create_script_input_dynamic(velocity, Type.VEC3))
    em.set_parameter_directly("Particles.MeshIndex", rand_int(0, 3), Stage.PARTICLE_SPAWN)
    em.set_parameter_directly("Particles.BlobSeed", rand(0, 1), Stage.PARTICLE_SPAWN)

    add("ParticleState", script(MOD + "Update/Lifetime/ParticleState", [1, 1]), Stage.PARTICLE_UPDATE)
    add("Drag", script(MOD + "Update/Forces/Drag"), Stage.PARTICLE_UPDATE, Drag=num(drag))
    add("Grow", script(MOD + "Update/Size/ScaleMeshSize"), Stage.PARTICLE_UPDATE, Scale_Factor=to_vector(over_life(grow)))
    dyn = add("Evaporate", script(MOD + "Update/Material/DynamicMaterialParameters", [1, 1]), Stage.PARTICLE_UPDATE)
    put(dyn, "Index 0 Param 1", over_life(evaporate), True, True)
    put(dyn, "Index 0 Param 2", fx.create_script_input_linked_parameter("Particles.BlobSeed", Type.FLOAT), True, True)
    add("SolveForcesAndVelocity", script(MOD + "Solvers/SolveForcesAndVelocity"), Stage.PARTICLE_UPDATE)

    renderer = unreal.NiagaraMeshRendererProperties()
    meshes = unreal.Array(unreal.NiagaraMeshRendererMeshProperties)
    for n in range(1, 5):
        entry = unreal.NiagaraMeshRendererMeshProperties()
        entry.set_editor_property("Mesh", lib.load_asset(ROOT + "/SM_MetaBlob_%02d" % n))
        meshes.append(entry)
    renderer.set_editor_property("Meshes", meshes)
    override = unreal.NiagaraMeshMaterialOverride()
    override.set_editor_property("ExplicitMat", lib.load_asset(ROOT + "/" + material))
    overrides = unreal.Array(unreal.NiagaraMeshMaterialOverride)
    overrides.append(override)
    renderer.set_editor_property("bOverrideMaterials", True)
    renderer.set_editor_property("OverrideMaterials", overrides)
    em.add_renderer("MeshRenderer", renderer)
    context.finalize()
    context.cleanup()
    if problems:
        raise RuntimeError("%s: %s" % (name, "; ".join(problems)))
    lib.save_loaded_asset(system, False)
    unreal.log("BLOB: built " + path)


# slow, big blobs that swell for most of their life, then dissolve
build("NS_MetaBlobs", "M_MetaBlob", rate=4, life=(2.5, 3.5), size=(30, 55), radius=60, squash=1, rise=(25, 45), drag=0.4,
      grow=[(0, 0.05), (0.35, 0.7), (1, 1.15)], evaporate=[(0, 0), (0.5, 0), (1, 1)])

# many small quick ones hugging the surface, sized for the foot of BP_SobbingStone's tears (about 50 cm wide)
build("NS_BubblingWater", "MI_MetaBlob_BubblingWater", rate=75, life=(0.6, 1.2), size=(3, 8), radius=22, squash=0.35, rise=(3, 9),
      drag=1.5, grow=[(0, 0.1), (0.25, 0.75), (0.6, 1), (1, 1.2)], evaporate=[(0, 0), (0.45, 0), (1, 1)])
