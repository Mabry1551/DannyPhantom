"""Lists story characters and stand-ins in every map and cutscene (read only)."""
import unreal
eal=unreal.EditorAssetLibrary; ar=unreal.AssetRegistryHelpers.get_asset_registry()
KW=["paulina","dash","star","valerie","skulker","technus","spectra","kitty","johnny","dani","dan ","danphantom","evil","lunch","stand-in","standin","stand in","bertrand","vlad","plasmius"]
STAND=["TutorialTPP","SKM_Manny","SKM_Quinn","GenericGhost","SK_Mannequin","Quinn","Manny"]
maps=sorted(str(a.package_name) for a in ar.get_assets_by_path("/Game/ThirdPerson/Maps", recursive=True) if str(a.asset_class_path.asset_name)=="World")
print("maps", maps)
eas=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
for m in maps:
    if "MainMenu" in m: continue
    les.load_level(m)
    rows=[]
    for a in eas.get_all_level_actors():
        lab=a.get_actor_label(); cls=a.get_class().get_name()
        meshes=[]
        for c in a.get_components_by_class(unreal.SkeletalMeshComponent):
            sm=c.get_skeletal_mesh_asset()
            if sm: meshes.append(sm.get_name())
        hit=any(k in lab.lower() for k in KW) or any(any(s.lower() in x.lower() for s in STAND) for x in meshes)
        if hit and (meshes or "NPC" in cls or "Boss" in cls):
            extra=""
            try: extra=" only=%s"%list(a.get_editor_property("only_during_missions"))
            except Exception: pass
            rows.append("  %-38s %-26s %s%s"%(lab[:38],cls[:26],meshes,extra))
    print("MAP",m.split("/")[-1],len(rows)); print("\n".join(rows[:60]))
print("--- cutscenes")
for a in ar.get_assets_by_path("/Game/Cinematics", recursive=True):
    if str(a.asset_class_path.asset_name)!="LevelSequence": continue
    s=eal.load_asset(str(a.package_name)); out=[]
    for b in s.get_bindings():
        n=str(b.get_display_name())
        try:
            t=b.get_object_template()
        except Exception: t=None
        mesh=None
        if t:
            for c in t.get_components_by_class(unreal.SkeletalMeshComponent):
                if c.get_skeletal_mesh_asset(): mesh=c.get_skeletal_mesh_asset().get_name()
        if any(k in n.lower() for k in KW) or (mesh and any(x.lower() in mesh.lower() for x in STAND)):
            out.append("%s(%s)"%(n,mesh))
    if out: print(" ",str(a.asset_name),out)
les.load_level("/Game/ThirdPerson/Maps/FentonWorks/FentonWorks")
