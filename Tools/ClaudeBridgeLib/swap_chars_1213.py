"""Puts the 13 Dec models into the story: Paulina V2 (M1, M5, M10), Star (M5), Skulker (boss + M10 cutscenes).
Backs up the boss Blueprint and the cutscenes to /Game/_Backups/Characters1213 first."""
import unreal
eal=unreal.EditorAssetLibrary; LA=eal.load_asset
eas=unreal.get_editor_subsystem(unreal.EditorActorSubsystem); les=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
BK="/Game/_Backups/Characters1213/"
for p in ["/Game/Bosses/Skulker/BP_SkulkerBoss","/Game/Cinematics/Act1/LS_M10_Collector","/Game/Cinematics/Act1/LS_M10_FirstShot","/Game/Cinematics/Act1/LS_M10_HuntIsOn"]:
    d=BK+p.split("/")[-1]
    if not eal.does_asset_exist(d): print("backup", d, bool(eal.duplicate_asset(p,d)))
PAUL=("/Game/Characters/Paulina/V2/SK_PaulinaV2","/Game/Characters/Paulina/V2/Animations/A_PaulinaV2_Idle",0.87)
STAR=("/Game/Characters/Star/SK_Star","/Game/Characters/Star/Animations/A_Star_Idle",0.87)
SKUL_SCALE=1.1
def set_npc(a, mesh, idle, sc, label=None, material=None):
    m=a.get_editor_property("mesh")
    m.set_editor_property("override_materials", [material] if material else [])
    m.set_skeletal_mesh_asset(LA(mesh))
    hh=a.get_editor_property("capsule_component").get_unscaled_capsule_half_height()
    m.set_editor_property("relative_scale3d", unreal.Vector(sc,sc,sc))
    m.set_editor_property("relative_location", unreal.Vector(0,0,-hh))
    m.set_editor_property("relative_rotation", unreal.Rotator(0,0,-90))
    an=LA(idle); a.set_editor_property("idle_animation", an)
    try:
        m.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE); m.override_animation_data(an, True, True, 0.0, 1.0)
    except Exception as e: print("preview", e)
    if label: a.set_actor_label(label)
# ---- levels
JOBS={"/Game/ThirdPerson/Maps/CasperHigh/Casper_High":{"M1 Paulina NPC":PAUL,"M5 Paulina":PAUL,"M5 Star (stand-in)":STAR},
      "/Game/ThirdPerson/Maps/NastyBurger/NastyBurger":{"M10 Paulina":PAUL}}
for mp,todo in JOBS.items():
    les.load_level(mp)
    for a in eas.get_all_level_actors():
        lab=a.get_actor_label()
        if lab in todo:
            mesh,idle,sc=todo[lab]
            set_npc(a,mesh,idle,sc,label=("M5 Star" if lab=="M5 Star (stand-in)" else None))
            print("swapped", mp.split("/")[-1], lab)
    print("saved", les.save_current_level())
# ---- Skulker boss Blueprint
bp=LA("/Game/Bosses/Skulker/BP_SkulkerBoss"); cdo=unreal.get_default_object(bp.generated_class())
m=cdo.get_editor_property("mesh")
hh=cdo.get_editor_property("capsule_component").get_unscaled_capsule_half_height()
print("skulker before: scale", m.get_editor_property("relative_scale3d"), "loc", m.get_editor_property("relative_location"), "capsule hh", hh)
m.set_skeletal_mesh_asset(LA("/Game/Characters/Skulker/SK_Skulker"))
m.set_editor_property("anim_class", None)
m.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
pd=m.get_editor_property("animation_data"); pd.set_editor_property("anim_to_play", LA("/Game/Characters/Skulker/Animations/A_Skulker_Shoot")); pd.set_editor_property("saved_looping", True); pd.set_editor_property("saved_playing", True)
m.set_editor_property("animation_data", pd)
m.set_editor_property("relative_scale3d", unreal.Vector(SKUL_SCALE,SKUL_SCALE,SKUL_SCALE))
m.set_editor_property("relative_location", unreal.Vector(0,0,-hh))
print("compile", unreal.DPBlueprintGraphTools.compile_with_report(bp)); print("bp saved", eal.save_asset("/Game/Bosses/Skulker/BP_SkulkerBoss", only_if_is_dirty=False))
# the placed boss in the open world: drop any per-instance mesh overrides
les.load_level("/Game/ThirdPerson/Maps/OpenWorld/OpenWorldMap")
for a in eas.get_all_level_actors():
    if a.get_class().get_name()=="BP_SkulkerBoss_C":
        im=a.get_editor_property("mesh")
        print("instance", a.get_actor_label(), im.get_skeletal_mesh_asset().get_name() if im.get_skeletal_mesh_asset() else None, im.get_editor_property("relative_scale3d"))
        if im.get_skeletal_mesh_asset() and im.get_skeletal_mesh_asset().get_name()!="SK_Skulker":
            im.set_skeletal_mesh_asset(LA("/Game/Characters/Skulker/SK_Skulker")); im.set_editor_property("anim_class",None); im.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
            im.set_editor_property("relative_scale3d", unreal.Vector(SKUL_SCALE,SKUL_SCALE,SKUL_SCALE)); im.set_editor_property("relative_location", unreal.Vector(0,0,-hh))
            im.override_animation_data(LA("/Game/Characters/Skulker/Animations/A_Skulker_Shoot"), True, True, 0.0, 1.0)
            print("  instance fixed")
print("saved", unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True))
# ---- M10 cutscenes
F=lambda s,t: unreal.FrameNumber(int(round(t*s.get_display_rate().numerator/s.get_display_rate().denominator)))
for n in ["LS_M10_Collector","LS_M10_FirstShot","LS_M10_HuntIsOn"]:
    s=LA("/Game/Cinematics/Act1/"+n)
    for b in s.get_bindings():
        if str(b.get_display_name())!="Skulker (stand-in)": continue
        t=b.get_object_template(); c=t.skeletal_mesh_component
        c.set_skeletal_mesh_asset(LA("/Game/Characters/Skulker/SK_Skulker")); c.set_editor_property("anim_class",None)
        c.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
        c.set_editor_property("relative_scale3d", unreal.Vector(SKUL_SCALE,SKUL_SCALE,SKUL_SCALE))
        for tr in b.get_tracks():
            if isinstance(tr, unreal.MovieScene3DTransformTrack):
                for sec in tr.get_sections():
                    ch=sec.get_all_channels()
                    for i in (6,7,8): ch[i].set_default(SKUL_SCALE)
        if not any(isinstance(tr,unreal.MovieSceneSkeletalAnimationTrack) for tr in b.get_tracks()):
            at=b.add_track(unreal.MovieSceneSkeletalAnimationTrack); sec=at.add_section()
            sec.set_range_seconds(s.get_playback_start_seconds(), s.get_playback_end_seconds())
            p=sec.get_editor_property("params"); p.set_editor_property("animation", LA("/Game/Characters/Skulker/Animations/A_Skulker_Shoot")); sec.set_editor_property("params", p)
        b.set_display_name("Skulker")
    print(n, "saved", eal.save_asset("/Game/Cinematics/Act1/"+n, only_if_is_dirty=False))
les.load_level("/Game/ThirdPerson/Maps/FentonWorks/FentonWorks")
