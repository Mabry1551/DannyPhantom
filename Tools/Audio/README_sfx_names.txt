GAME SOUND EFFECTS - how to swap in your own
=============================================

Every small game sound is looked up by NAME at the moment it plays:

    /Game/Audio/SFX/Game/SFX_<Name>

To replace one, import your sound into Content/Audio/SFX/Game and give it the same name
(for example SFX_CoinPickup), replacing the placeholder. Nothing else needs changing.
If a sound is missing the game just stays quiet for it - it won't break.
(Folder and prefix can be changed in Config/DefaultGame.ini under [GameSounds] Folder= / Prefix=.)

The placeholders are simple synthesised beeps and thuds (original, made by
Tools/Audio/make_placeholder_sfx.py). Their .wav files are in SourceAssets/Audio/SFX/Game.

Names and when they play
------------------------
Money and shops : CoinPickup, MoneyEarned, MoneySpent, ShopOpen, ShopClose, CantAfford
Menus           : MenuOpen, MenuBack, MenuMove, ItemEquip (wardrobe), WheelOpen, WheelClose, WheelSelect
Mission HUD     : TipShown, CalloutShown, ObjectiveComplete, MissionComplete, Checkpoint, Caught
Town            : ZoneEntered, ZoneFreed, BusArrive, DoorChange
Combat          : Dodge, LockOn, LockOff, ShieldBlock, OrbRise (Lunch Lady's food orbs)
Thermos         : ThermosCapture, ThermosEmpty, PortalSendBack (ghost flying into the portal)
Driving / cars  : CarDoorIn, CarDoorOut, CarHorn, CarDamage, CarExplosion
Objects         : CratePickUp, CratePutDown, GeneratorStart, LampSwitch
Overshadow      : OvershadowEnter (diving into a person), OvershadowExit (leaving them)
Skulker         : BeaconFire (he fires a radar beacon at invisible Danny), BeaconStick (it clamps on)

Tips: keep them short (under 1 s for UI sounds). 2D sounds (menus, HUD) play even while paused.
