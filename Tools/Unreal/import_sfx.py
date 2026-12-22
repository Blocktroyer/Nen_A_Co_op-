"""Import the processed sound effects and assign them to the game's Blueprints.

Input: the folder written by Tools/Audio/process_sfx.py (<Category>/S_*.wav).

Run with the editor closed:
    UnrealEditor-Cmd.exe Nen.uproject -run=pythonscript -script="<path>/import_sfx.py" -unattended -nosplash

Makes, under /Game/Audio:
    SFX/<Category>/S_*     the sounds (names ending in _Loop loop)
    ATT_SFX_*              how far sounds in the world carry
    REV_Cave               the cave echo
and LevelPrototyping/Interactable/BP_WindZone, a push zone that sounds like a gust of wind.
Re-running replaces the sounds, and sets every default below again.
"""
import glob
import os
import unreal

SOURCE = r"C:/Art/Audio/Nen/Processed"
ROOT = "/Game/Audio"
SFX = ROOT + "/SFX"

lib = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(msg):
    unreal.log("SFX: " + msg)


def create(name, folder, cls, factory):
    path = folder + "/" + name
    return lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name, folder, cls, factory)


def save(asset):
    if not lib.save_loaded_asset(asset, False):
        unreal.log_error("SFX: could not save " + asset.get_path_name())


# ---- import
sounds = {}
tasks = []
for path in sorted(glob.glob(SOURCE + "/*/*.wav")):
    task = unreal.AssetImportTask()
    task.filename = path
    task.destination_path = SFX + "/" + os.path.basename(os.path.dirname(path))
    task.automated = True
    task.replace_existing = True
    task.save = False
    tasks.append(task)
tools.import_asset_tasks(tasks)
for task in tasks:
    name = os.path.splitext(os.path.basename(task.filename))[0]
    sound = lib.load_asset(task.destination_path + "/" + name)
    if not sound:
        unreal.log_error("SFX: not imported: " + name)
        continue
    sounds[name] = sound
log("imported %d of %d" % (len(sounds), len(tasks)))


def s(name):
    return sounds[name]


def many(prefix):
    return [sounds[k] for k in sorted(sounds) if k.startswith(prefix)]


# ---- how far each kind of sound carries (measured from the player): full volume radius, then fade
def attenuation(name, radius, falloff):
    asset = create(name, ROOT, unreal.SoundAttenuation, unreal.SoundAttenuationFactory())
    settings = asset.get_editor_property("attenuation")
    settings.set_editor_property("attenuation_shape", unreal.AttenuationShape.SPHERE)
    settings.set_editor_property("attenuation_shape_extents", unreal.Vector(radius, 0, 0))
    settings.set_editor_property("falloff_distance", falloff)
    asset.set_editor_property("attenuation", settings)
    save(asset)
    return asset


near = attenuation("ATT_SFX_Near", 200, 900)        # flowers
pigeon_att = attenuation("ATT_SFX_Pigeon", 500, 4500)  # it appears 40 m away
rock = attenuation("ATT_SFX_Rock", 800, 5000)
ATTENUATION = {"S_Flower_Rustle": near, "S_GoldenFlower_Shimmer": near,
               "S_Pigeon_": pigeon_att, "S_Rock_": rock, "S_Boulder_": rock}
for name, sound in sounds.items():
    sound.set_editor_property("looping", name.endswith("_Loop"))
    for prefix, asset in ATTENUATION.items():
        if name.startswith(prefix):
            sound.set_editor_property("attenuation_settings", asset)
    save(sound)

reverb = create("REV_Cave", ROOT, unreal.ReverbEffect, unreal.ReverbEffectFactory())
for prop, value in dict(density=1.0, diffusion=0.85, gain=0.4, gain_hf=0.6, decay_time=3.2, decay_hf_ratio=0.55,
                        reflections_gain=0.3, reflections_delay=0.02, late_gain=1.2, late_delay=0.03).items():
    reverb.set_editor_property(prop, value)
save(reverb)


# ---- Blueprint defaults
def default_object(blueprint):
    return unreal.get_default_object(blueprint.generated_class())


def assign(path, component=None, **values):
    blueprint = lib.load_asset(path)
    if not blueprint:
        unreal.log_error("SFX: missing " + path)
        return
    target = default_object(blueprint)
    if component:
        target = target.get_editor_property(component)
    for prop, value in values.items():
        target.set_editor_property(prop, value)
    save(blueprint)
    log("set %d sounds on %s" % (len(values), path))


assign("/Game/ThirdPerson/Blueprints/BP_HikeCharacter", "hike_audio",
       footstep_sounds=many("S_Footstep_Rock_"), wet_footstep_sounds=many("S_Footstep_Wet_"),
       jump_sound=s("S_Jump"), wet_jump_sound=s("S_Jump_Wet"), flap_sounds=many("S_Flap_"),
       glide_loop=s("S_Glide_Loop"), land_sounds=many("S_Land_0"), wet_land_sound=s("S_Land_Wet"),
       splash_sound=s("S_Splash"), swim_loop=s("S_Swim_Loop"), dripping_loop=s("S_Dripping_Loop"))

assign("/Game/Characters/Pigeon/BP_Pigeon",
       flap_sound=s("S_Pigeon_Flaps_Arrival"), depart_flap_sound=s("S_Pigeon_Flaps_Departure"),
       arriving_sound=s("S_Mail_Arriving"), land_sound=s("S_Pigeon_Land"), take_off_sound=s("S_Pigeon_WingClap"),
       idle_break_sounds=many("S_Pigeon_Coo_") + many("S_Pigeon_Ruffle_"), sit_sound=s("S_Pigeon_Settle"))

assign("/Game/Interactables/Mailbox/Blueprints/BP_Mailbox",
       open_sound=s("S_Mailbox_Open"), close_sound=s("S_Mailbox_Close"))

FLOWERS = "/Game/Environment/Flowers/Blueprints/BP_"
for flower in ("Daisy", "Lotus", "Tulip"):
    assign(FLOWERS + flower, rustle_sounds=many("S_Flower_Rustle_"), pick_sound=s("S_Flower_Pickup"))
for flower in ("GoldenFlower",):   # BP_GoldenDaisy / Lotus / Tulip are redirectors to it
    # no Pick Sound: the reward sound plays at that moment
    assign(FLOWERS + flower, rustle_sounds=many("S_Flower_Rustle_"), pick_sound=None,
           shimmer_loop=s("S_GoldenFlower_Shimmer_Loop"), pickup_stage_sound=s("S_GoldenFlower_Pickup"),
           reward_sound=s("S_GoldenFlower_Reward"))

assign("/Game/Characters/Stone/BP_SobbingStone", stop_crying_sound=s("S_Stone_Success"))

ZONES = "/Game/LevelPrototyping/Interactable/"
assign(ZONES + "BP_Updraft", loop_sound=s("S_Updraft_Loop"))
if not lib.does_asset_exist(ZONES + "BP_WindZone"):
    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", lib.load_asset(ZONES + "BP_NenPushZone").generated_class())
    tools.create_asset("BP_WindZone", ZONES[:-1], unreal.Blueprint, factory)
# BP_NenPushZone itself stays silent: in the level it's the rivers' current
assign(ZONES + "BP_WindZone", loop_sound=s("S_WindGust_Loop"), enter_sound=s("S_WindGust_Start"))

WIDGETS = "/Game/UI/Widgets/WBP_"
assign(WIDGETS + "LetterCompose", send_sound=s("S_Mail_Send"), scrap_sound=s("S_Mail_Scrap"),
       send_failed_sound=s("S_Mail_SendFailed"))
assign(WIDGETS + "MailRow", hover_sound=s("S_Mail_RowHover"), click_sound=s("S_Mail_RowClick"))
assign(WIDGETS + "FlowerInventory", open_sound=s("S_Inventory_Open"), close_sound=s("S_Inventory_Close"),
       attach_sound=s("S_Mail_FlowerAttached"))
assign("/Game/Input/UI/WBP_InteractPrompt", show_sound=s("S_UI_Scroll"))


# ---- CommonUI button styles
def slate(sound):
    result = unreal.SlateSound()
    result.set_editor_property("resource_object", sound)
    return result


for style, click in (("BS_Default", "S_UI_Click"), ("BS_Exit", "S_UI_Click"),
                     ("BS_FlowerSlot", "S_UI_Click"), ("BS_Primary", "S_UI_Confirm")):
    assign("/Game/UI/Styles/" + style, hovered_slate_sound=slate(s("S_UI_Hover")), clicked_slate_sound=slate(s(click)))

log("done")
