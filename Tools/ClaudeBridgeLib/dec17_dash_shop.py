"""Dec 17: adds the Dash Booster to the lab computer's shop (Fenton Upgrades). Each one bought adds 1 to the effect
"DashLevel", which the dash reads (level 1 to 3). Safe to run again. Backs the shop up first."""
import unreal
eal = unreal.EditorAssetLibrary
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(): raise RuntimeError("Play mode is running")
P = "/Game/Economy/Shops/DA_Shop_Workbench"; B = "/Game/_Backups/Dash/DA_Shop_Workbench"
if not eal.does_asset_exist(B): print("backup:", bool(eal.duplicate_asset(P, B)), eal.save_asset(B, only_if_is_dirty=False))
shop = eal.load_asset(P); items = list(shop.get_editor_property("items"))
if any(str(i.get_editor_property("item_id")) == "WB_DashBooster" for i in items):
    print("Dash Booster already in the shop")
else:
    it = unreal.EcoShopItem()
    for k, v in (("item_id", "WB_DashBooster"), ("name", unreal.Text("Dash Booster")),
                 ("description", unreal.Text("A tuned ecto-coil for Danny's dash: he shoots farther each time he dashes. Fits twice.")),
                 ("price", 140), ("colour", unreal.LinearColor(0.3, 0.9, 1.0, 1.0)), ("effect", "DashLevel"), ("amount", 1.0), ("max_purchases", 2)):
        it.set_editor_property(k, v)
    items.append(it); shop.set_editor_property("items", items)
    print("added; saved:", eal.save_asset(P, only_if_is_dirty=False))
print([str(i.get_editor_property("item_id")) for i in eal.load_asset(P).get_editor_property("items")])
ia = eal.load_asset("/Game/ThirdPerson/Input/Actions/IA_Dodge")
for k in ("action_description", "player_mappable_key_settings"):
    try: print(k, ia.get_editor_property(k))
    except Exception as ex: print(k, "-", str(ex)[:80])
