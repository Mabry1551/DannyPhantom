# Danny Phantom fan game: gameplay pass plan (17 Dec 2026)

Written for the coding session that will carry this out. Nothing in this plan has been built. Where a fact below was
read from the code it says so; where it was not checked it is listed under "Find out first".

## 0. Read this first

**Project.** Unreal Engine 5.8.4, `D:\Developement\Games\DannyPhatom`. Blueprint project with a C++ game module
(`Source/DannyPhantom`) and an editor module (`Source/DannyPhantomEditor`). The owner is not a programmer: report in
plain words what changed and what to look at.

**How work is done here.**
- Editor changes go through the Python bridge: write `Saved/ClaudeBridge/inbox/jNNNN.py.tmp`, rename to `.py`, read
  `outbox/jNNNN.log`. Reusable scripts live in `Saved/ClaudeBridge/lib` with a copy in `Tools/ClaudeBridgeLib`.
- C++ builds go through the runner: write `<id> BUILD` to `Saved/ClaudeBridge/runner/request.txt`; result in
  `runner/done.txt`, errors in `Saved/Logs/Claude_Build.log`. A build closes and reopens the editor.
- The design doc is the artifact "Danny Phantom design doc"; add a short section for each feature finished.

**Standing rules (do not break).**
1. Ask before deleting any of the owner's assets. Your own leftovers may go, and must be listed.
2. Never touch a running Play session from Python. Check Play is off and nothing is unsaved before every job and build.
3. Back up a Blueprint before editing it (duplicate into `/Game/_Backups/<Topic>/`).
4. Before removing parts of the owner's Blueprints, say what goes and what replaces it, and wait for a yes.
   For item 3 of this plan the owner already said yes on 17 Dec (see "Decisions" at the end). Anything else of his
   that would have to go still needs asking.
5. Dialogue is written fresh in the characters' voices. Do not copy lines from the show, and no song lyrics.
6. Do not draw or generate the show's characters. Use stand-in shapes, or the owner's imported models.
7. Voices: only the owner's ElevenLabs voices named DannyPhantom, Sam Manson, Tucker Foley, and any others he names.
8. The owner runs git. Remind him to commit after each stage.
9. Smallest change that fully does the job; reuse what exists; list anything skipped or untested at the end.

**Things that already exist and should be reused (checked in code).**
- Missions: `UDPMissionSubsystem`, mission assets in `/Game/Missions/Act1`, objective types (ReachArea, Interact,
  Custom, DefeatGhosts, Cutscene, PlayDialogue, Wait, ReachMap), `ShowTip`, `ShowCallout`, `SetBossBar`.
- Progress: `UDPProgressSubsystem` (powers `EDPPower`, power levels 1 to 3 with `UpgradePower`/`GetUpgradeCost`,
  story flags, zone states `EDPZoneState::Locked/Infested/...`). Upgrades are bought at `ADPUpgradeStation`.
- Combat: `UDPCombatSubsystem` (dodge, melee timing, flashes, shield drain, beam pose), `UDPPlayerGuardSubsystem`
  (short safety windows), `UDPStealthSubsystem::ForceVisible`, the balance table of attacks (rows such as
  `EctoBeam`, `EmberFireball`, `SkulkerBlaster`).
- Bosses: `ADPEmberBoss`, `ADPSkulkerBoss` (+ arena pieces), `ADPLunchLadyBoss`, `ADPPlasmiusDuel`, waves `ADPGhostWave`.
- Power wheels: `UDPPowerWheelSubsystem`; hold time is the setting `DP.WheelHoldSeconds` in `GameEdits/Settings.txt`.
- Town map: `UDPTownMapWidget` (places, the flag `MapAllPlaces`). Map exits: `ADPLevelDoor`. Interaction:
  `UDPInteractableComponent`. Dialogue: `UDPDialogueSubsystem` reading `/Game/DialogueSystem/DT_Dialogue`, voice clips
  in `/Game/Audio/Dialogue/Voice/<RowName>`.
- Driving: `AVehDrivableCar` (the family car already drives: speed, steering, grip, `CarId`, `RequiredMission`).
- Test map: `/Game/ThirdPerson/Maps/TestLab/TestLab`, console `DP.TestFight <name> [part]`. Add a button there for
  every fight or feature below so the owner can try it without playing the story.
- Editor helpers: `unreal.DPBlueprintGraphTools` (export graphs, connect pins, set pin defaults, compile with report),
  `unreal.DPWorldTools` (Niagara system creation and editing, copy/paste actors between maps).
- Niagara and material recipes from the Ghost Zone work: `lib/dec16_ghostzone_fx.py`, `lib/dec16_ghostzone_assets.py`.

## Order of work

Do them in stages; build and hand to the owner for testing after each stage.

| Stage | Items | Why this order |
|---|---|---|
| A. Quick fixes | 5, 6 (diagnosis and base), 7 | Small, low risk, unblock later items |
| B. Combat rules | 7 (all enemies take all attacks), 9, Ember (1) | Later bosses depend on damage working everywhere |
| C. Bosses | 8 (Skulker), Technus (4b) | Biggest code items |
| D. Story and world | 2, 4a (rift), 3 (after the owner's yes) | Touch missions and the owner's Blueprints |
| E. New content | 11 (armour), 12 (car), 10 (sound and music) | Asset-heavy, independent of the rest |

---

## 1. Ember: what happens after her shield breaks

**Wanted.** When the shield breaks, several waves go out in all directions (a new effect based on the pink shield
effect). They always hurt Danny a little. If his shield is up it breaks; if he is invisible or intangible that turns
off and he turns human. Then she fires her waves faster, the pink shields pop out, she jumps off the stage and runs
to a different spot. When beaten she plays her calling animation.

**Where.** `Source/DannyPhantom/Bosses/DPEmberBoss.h/.cpp`, Blueprint `/Game/Bosses/Ember/BP_EmberBoss`, effects in
`/Game/FX/Ember` (`NS_EmberShieldPulse`, `M_EmberShield`), her animations in `/Game/Characters/Ember/Animations`
(24 of them; list them and find the calling one and a jump).

**Steps.**
1. Add a new phase between Shielded and Exposed, for example `ShieldBurst`, lasting about 2.5 s. Entered when the
   shield-hit count is reached (today that point reports the objective and goes straight to Exposed).
2. In that phase fire 3 rings, about 0.6 s apart. Each ring is a flat expanding ring (new Niagara system
   `NS_EmberShieldBurst` made from `NS_EmberShieldPulse`: ring or squashed sphere, pink, fast, fading at the edge),
   out to a radius set in a property (start with 3000).
3. Each ring, when its edge passes Danny (distance check, not physics): deal a small fixed hit through the same
   player-damage path her fireballs use, with a new balance row `EmberShieldBurst` (start at 4). It cannot be dodged
   or blocked. At most one hit per ring.
4. On the first ring that reaches him also: drop his shield (call the Blueprint's own shield-off event), switch off
   invisibility and intangibility, and turn him human. `FirePulse` and `UDPStealthSubsystem::ForceVisible` already
   do part of this; find how the Blueprint turns him human (the event the transform button calls) and call that.
   Give him a 1 s safe window afterwards with `UDPPlayerGuardSubsystem::MakeSafe` so he is not hit while changing.
5. After the last ring: report the shield objective, enter Exposed with a faster fire and strum interval
   (new properties, about 60% of today's `ExposedFireInterval`/`ExposedStrumInterval`).
6. "Pink shields pop out": in Exposed she throws up a short pink bubble every few seconds that blocks shots for
   about 1 s (reuse the Bubble mesh and material; new properties for how often and how long). Shots landing while it
   is up do not count.
7. Leaving the stage: at the start of Exposed she plays a jump animation, launches off the stage, and from then on
   moves between marked points every 8 to 12 s (TargetPoints tagged `EmberSpot01..`, placed around the park; she
   picks one not near Danny, runs there with her run animation, then stands and fires). Needs a navmesh around the
   stage, or simple straight-line movement with a ground trace if navmesh is missing.
8. Beaten: when she enters Weakened, and again after capture begins, play the calling animation once and hold its
   last pose.
9. Place the spots in OpenWorldMap (park) and in the TestLab Ember bay; add a TestLab button "From: shield burst".

**Known (read from `BP_MainCharacter` on 17 Dec).** Its custom events include `Destroy Shield`, `InvisInActive`,
`IntangibleInactive`, `SetFenton`, `SetPhantom`, `GoGhost`, `ActivateShield`, `ActivateInvisibility`,
`Activate Intangibility`, `DannyPunch`, `BasicAttack`. Those are the ones to call for shield-off, invisibility-off,
intangibility-off and turn-human (check each takes no inputs; the C++ calls them by name with `FindFunction`, as
`UDPCombatSubsystem::DefencePressed` already does).

**Find out first.** The names of her jump, run and calling animations.

**Done when.** In TestLab: breaking the shield gives three visible rings, each costs a little health, a raised shield
drops, a hidden Danny becomes visible and human; she then leaves the stage, relocates, fires faster and flashes her
bubble; when worn out she plays the calling animation.

**Note.** The shield bubble was reported as not vanishing after the break. A clear-everything step and a log line
were added on 17 Dec ("Ember: shield visuals cleared"). Confirm with the owner that this is fixed before building on it.

---

## 2. Tutorial section (before Danny has powers)

**Wanted.** Danny can punch even without powers. Ghost encounters are off, and every map location except Fenton
Works is locked.

**Steps.**
1. **Punch.** The punch is driven by `BP_MainCharacter` (montages `Punching_Montage`, `Punching2_Montage`) and timed
   in `UDPCombatSubsystem::TickMelee`, which only acts when the flag `GoneGhost?` is true (checked in code). The
   Blueprint has the events `DannyPunch` and `BasicAttack`; start there. Find
   in the Blueprint why the attack input does nothing as human with no powers (likely the same power check that
   gates ghost attacks, or the Fenton attack wheel only offering finger gun and thermos). Allow a basic punch when
   he is human: the Blueprint plays the punch montage, and `TickMelee` handles the hit for human Danny too, with its
   own balance row `FentonPunch` (low damage, no ghost flash).
2. **Tutorial switch.** Add one story flag, `TutorialOver`, set when mission M2 (the portal) ends. Until it is set:
   - zones spawn no ghosts (`UDPZoneSubsystem`: treat every zone as Locked for spawning);
   - `ADPLevelDoor` exits, bus stops and the town map's travel refuse every destination except Fenton Works, with a
     short line from Danny (new original line, new voice clip);
   - the town map shows other places greyed with a lock.
   Check that M1 itself needs Casper High: if the tutorial missions travel there, allow the places the active
   mission's own steps name (the mission already knows its `ReachMap` targets).
3. Old saves: if any mission after M2 is complete, treat the flag as set.

**Done when.** New game: he can punch as a human, no ghosts appear in town, exits to other maps refuse politely,
and after the portal mission everything opens as it does today.

---

## 3. Replace the old teleport zones and remove the old dialogue from characters (owner approved, 17 Dec)

**Wanted.** The owner's original teleport zones between maps are swapped for the interact exits (`ADPLevelDoor`).
His original dialogue system is removed completely from character interactions.

**Before changing anything, make two lists and put them in your report (the owner has approved the removal, but he
should be able to see exactly what went):**
1. Every `BP_TeleportZone` actor in every map (map, label, where it leads, where it arrives). Use the bridge to open
   each map and list them. Note the ones the missions rely on (arrival tags, `M6_Morning`-style points).
2. Everywhere the old dialogue is used: `AC_Dialogue` and `AC_CutsceneDialogue` components on characters, widgets
   that show the old dialogue box, rows in `DT_Dialogue` that only the old system uses (`Maddie_01`, `Sam_01..15`,
   `Tucker_01..15` and similar), and the Blueprint nodes that start it.
   **Careful:** `DT_Dialogue` itself and the folder `/Game/DialogueSystem` are also used by the new
   `UDPDialogueSubsystem`. Only the old components and their calls go, not the table.

**Steps.**
1. Teleport zones: for each, place an `ADPLevelDoor` at the same spot with the same destination and arrival point and
   a sensible prompt ("Go outside", "Enter Casper High"). Move the old actor to a hidden folder first (do not delete),
   test travel both ways, then delete the old ones (approved) and list each one deleted. Keep the Ghost Zone portal behaviour as it is unless
   the owner says otherwise.
2. Dialogue: characters that only had the old component get a `UDPInteractableComponent` with a `DialogueScene` or
   `RandomScenes` so they still talk. Keep the lines that are the owner's own; lines that are copied from the show
   are rewritten fresh (rule 5). Remove the old components and the nodes that call them, with backups.
3. Compile every touched Blueprint with `compile_with_report` and fix anything that referenced the removed parts.

**Done when.** Every map change is by an interact prompt, no trigger-volume teleports remain, talking to anyone
uses the new dialogue box only, and no Blueprint has compile errors.

---

## 4a. The rift behind Sam's house (unlocks the Ecto Beam)

**Wanted.** Right before the Technus fight, the mini map pops up with a highlighted "go here" icon behind Sam's
house. There the player finds a green rip in space (new effect). Interacting with it unlocks the Ecto Beam. Firing
the Ecto Beam at the rift closes it. A notice says the rift seems to have unlocked a hidden ability.

**Steps.**
1. **Mission.** Add steps to M11 (`DA_M11_GhostInTheMachine`) before its first step, or make a short mission M10b
   that leads into M11 (simpler to test; preferred): play a line, open the town map, go to the rift, interact, close
   it with the beam, then M11 starts as today. **Decided:** the Ecto Beam comes only from the rift. Today it is the
   reward for freeing the Subdivision (`UDPProgressSubsystem::GetZoneRewardPower`, checked in code): change that
   zone's reward to none, and fix any text or map label that promises the beam there. Old saves that already have
   the beam keep it. The owner plans to tie freeing the Subdivision to how the citizens feel and behave later; do
   not design that now, just leave the zone without a power reward.
2. **Map pop-up.** Add to `UDPTownMapWidget` a way to open with one highlighted target: pulsing ring, the label
   "Go here", centred on it. A new objective field `OpenTownMapAtTag` (or a mission step type) triggers it. The map
   closes with its usual buttons; the waypoint stays on the HUD.
3. **Rift actor** `ADPRift` (new C++): Niagara effect + a thin collision box + `UDPInteractableComponent`.
   States: Open (interact prompt "Reach into the rift") → Charged (after interact: unlock `EDPPower::EctoBeam`,
   flash on Danny, `ShowTip` with the hidden-ability text, objective moves on) → Closing (takes about 2 s of Ecto
   Beam contact: the beam's line trace in `BP_MainCharacter` calls `DealAttack` on things it hits; make the rift
   accept that hit and count beam time) → Closed (shrink, burst, sound, actor hides, objective completes).
4. **Effect** `NS_Rift`: a tall jagged green tear. Build it like the Ghost Zone effects: a ribbon or mesh strip with
   a custom material (noise-driven ragged edge, bright green core, dark centre), sparks drifting out, a faint
   distortion sprite. Closing version: the same pulled thin with a flash.
5. Place it behind Sam's house in OpenWorldMap (find the house actor; pick a spot with clear ground) and a copy in
   TestLab with a button.
6. Tutorial tip for the beam: hold the trigger with Ecto Beam picked on the attack wheel.

**Done when.** The map opens by itself showing the spot, the rift is there, interacting gives the beam and the
notice, beaming the rift closes it, and M11 follows.

---

## 4b. Technus encounter, rebuilt

**Wanted.** He has a health bar. He stands in his idle animation at the far side of the room from Danny. When Danny
gets close he teleports away with a new effect. Meanwhile technology in the room comes alive as robot spiders (new
model) that crawl and jump at the player and latch on if they land on him. After all spiders are beaten Technus
fights. The Ecto Beam is what wears him down enough for the thermos. He can also be killed outright: he explodes
and leaves green smoke.

**Today.** He is a stand-in spawned by an `ADPGhostWave` tagged `M11_Boss` in Casper High's gym, after three
"haunted computer" targets (`M11_Terminal`) are smashed. His model is `/Game/Characters/Technus/SK_Technus` with 4
animations (find which is idle).

**Steps.**
1. **New boss class** `ADPTechnusBoss` (C++, modelled on `ADPLunchLadyBoss`, the simplest boss): phases Hidden,
   Taunting (spiders alive), Fighting, Weakened (thermos window), Destroyed. Mission tags as properties. Boss bar
   through `SetBossBar` in every phase (in Taunting show it full with the label "Protected", or show spiders left).
2. **Taunting.** He stands at the room point farthest from Danny (TargetPoints tagged `TechnusSpot01..`; choose the
   farthest at start). If Danny comes within about 600, he teleports to the farthest spot: effect out, 0.3 s gone,
   effect in, a taunt line now and then (new original lines; Technus voice only if the owner names one). He takes
   no damage in this phase; shots fizzle on a screen-static shield.
3. **Teleport effect** `NS_TechnusBlink`: green scan-lines collapsing to a vertical line, a few square "pixel"
   sparks, a short electric crackle. Same recipe as the Ghost Zone effects.
4. **Spiders** `ADPRobotSpider` (C++ character):
   - Model: build from simple parts in the editor (box body from a monitor or tower case, six jointed legs from
     cylinders, a glowing green eye), assembled as a Blueprint with `lib/prop_bp.py`. Legs animate in code (a sine
     gait per leg pair), so no skeleton is needed. Three looks: monitor, tower, keyboard.
   - Spawn: the haunted computers "wake up" one after another and turn into spiders (hide the prop, spawn the
     spider with a pop). 8 to 12 in total, at most 4 alive at once.
   - Move: crawl toward Danny on the navmesh; when 400 to 900 away and with a clear line, crouch for 0.4 s (visible
     tell, a rising whine) and leap on an arc at where he is.
   - Latch: if the leap lands within reach, attach to a socket on Danny (back, chest or leg; up to 3 at once).
     While attached: small damage each second, movement slowed a little per spider, a HUD prompt. Shake off by
     dodging (the B dash throws off one), by going intangible (throws off all, the intended clever answer), or by a
     punch. Thrown spiders are stunned for 1.5 s.
   - "Feel good" rules: a leap that misses leaves the spider stuck for 1 s; never more than one leap in the air at
     once; a 1.5 s grace after a shake-off in which nothing can latch; attached spiders never block the camera
     (keep them small and to the sides).
   - Health: 2 to 3 hits from any attack; they spark and fall apart (reuse an explosion effect, small).
5. **Fighting.** When the last spider dies he drops his protection with a line and attacks: slow homing "bolt"
   projectiles and a floor shock ring he telegraphs. He still blinks away, but only after being hit a few times.
6. **Damage rule.** Only the Ecto Beam lowers his bar by a real amount; other attacks do a token amount and show a
   "use the beam" tip once. At 25% he is Weakened (thermos capture, like the Lunch Lady). If the player keeps
   beaming him to zero he is Destroyed: explosion, lingering green smoke (`NS_TechnusSmoke`, about 10 s), and the
   mission goes on without a capture.
7. **Story fallout (decided).** M11 today ends with catching him and uploading him to the Fentons' secure computer;
   that upload step sets the flag `UpgradesUnlocked`, which opens the shops and the upgrades menu (checked in
   `Economy/Game/DPSecureComputer.cpp`). If the player destroys Technus there is nothing to upload: **the shops and
   upgrades do not open.** So:
   - set a story flag `TechnusDestroyed`; the mission skips the "check in", "bus home" is kept, and the upload step
     is left out; the mission still completes so the story goes on;
   - the secure computer and shopkeepers get a short line for that case (new original lines) so the player
     understands why they are closed;
   - warn the player fairly before it can happen: when Technus reaches the thermos window show a tip such as
     "Catch him. The lab computer could use what is in his head", and Tucker says so once;
   - anything later that assumes `UpgradesUnlocked` (the Dash upgrade in item 6, power levels, shop prices on the
     HUD) must cope with it never being set. Check each place that reads the flag.
   This closes a large part of the game for that playthrough. That is the owner's choice; do not add a back door.
8. Update M11's steps and texts, replace the wave in Casper High with the boss and spots, rebuild the TestLab
   Technus bay, add buttons for each phase.

**Done when.** In TestLab and in M11: health bar visible throughout; he keeps his distance and blinks away; spiders
appear from the computers, leap, latch and can be shaken off; after the spiders he fights; the beam wears him down;
thermos capture and outright destruction both end the fight cleanly and the mission continues either way.

---

## 5. Power wheels open sooner

Change `DP.WheelHoldSeconds` in `GameEdits/Settings.txt` from 1.25 to 0.75, and the default in
`Combat/DPPowerWheel.cpp` to match. Check that a quick tap still fires the power and does not open the wheel; if taps
start opening it by accident, 0.8 is the fallback. No build needed for the settings file alone.

---

## 6. Dash (the B button)

**Why he can already dash (checked in code).** B (and Left Alt) is the input `IA_Dodge`. The player's interact
component sends it to `UDPCombatSubsystem::Dodge()`, which launches him in the direction he is pushing the stick (or
backwards if he is not), at 1500 on the ground or 2600 in the air, makes him safe for 0.4 s, flashes his body cyan
and has a 0.9 s cooldown. So the "dash" is the dodge.

**Wanted.** Keep it working as it does and keep the body effect, make it upgradable so he dashes farther, then
improve the effect and the sound.

**Steps.**
1. Add `EDPPower::Dash` to the powers list (append at the end of the enum so saved games keep working), unlocked
   from the start (level 1 on a new game and when loading an old save).
2. Distance by level: launch speed ×1.0, ×1.35, ×1.7 for levels 1 to 3 (numbers in the balance settings). Level 3
   also shortens the cooldown to 0.7 s.
3. Offer it at the upgrade station (`ADPUpgradeStation`) and in the upgrades menu with a name, icon and costs like
   the other powers.
4. Effect: keep the cyan flash, add a short trail (`NS_DashTrail`: a ribbon or a few after-image sprites along the
   path, cyan to white) that gets longer with level, and a small burst at the start.
5. Sound: a new whoosh (see item 10), pitched slightly higher per level.
6. Rename it "Dash" in the controls screen and tips. The Technus spiders use it as a shake-off (item 4b).

**Done when.** B dashes as before at level 1; buying upgrades makes it visibly longer; trail and sound play.

---

## 7. Every enemy can be hurt by every attack (Skulker ignores the Ecto Beam today)

**How the beam hits (checked in the Blueprint).** In `BP_MainCharacter`, `BeamLoop` line-traces from his hand, checks
the hit actor is valid and has a tag, then calls `DealAttack(Target, "EctoBeam")`. The Ice Beam does the same with
`"IceBeam"`. (On 17 Dec the Ecto Beam was fixed so it deals damage on every tick, not only the first.)

**How damage is delivered (checked in code).** `UDPCombatSubsystem::DealAttack(Target, AttackName, Causer)` in
`Combat/DPCombatSubsystem.cpp` looks the attack up in the balance table and then: hurts the player; or calls
`ReceiveScaledHit` on Skulker and on the Lunch Lady (scaled against the Ecto Orb row); or damages a traffic car; or,
for ghosts on the owner's old stat system, calls their `DamagePawn(Enum)` and sets their health. **Ember is not in
that list**, and neither are hit targets, so check how they take beam hits.

**So Skulker already has a route. Likely reasons the beam still does nothing to him (find which):** the beam's line
trace uses a channel his capsule does not block; the Blueprint's tag check fails because he removes his `Enemy` tag
while cloaked; or the beam's range falls short while he flies.

**Steps.**
1. Put a log line in `DealAttack` for the test (attack, target, result) and fire each attack at Skulker in TestLab
   to see whether the call arrives at all. If it does not, the fault is in the Blueprint's trace or tag check.
2. Build a table: rows = every enemy class (generic ghost, Technus, Plasmius, Ember, Skulker, Lunch Lady, food orbs,
   hit targets, robot spiders later), columns = every attack (punch, finger zap, Ecto Ball, Ecto Beam, Ice Beam, Ice
   Spikes, Ghostly Wail, thermos). Test each pair in TestLab and mark what fails.
3. Make one shared entry point for "player attack X hit actor Y" in C++ and route every attack through it, so a new
   enemy only has to implement one thing. Each boss maps the hit to its own health (`ReceiveScaledHit` with the
   balance row's scale).
4. Bosses keep their deliberate immunities (Ember while shielded, Technus while taunting), but show a clear
   "no effect" spark so it reads as on purpose.
5. Add a TestLab button "Damage check" that spawns one of each enemy in a row.

**Done when.** The table has no unexplained gaps, and Skulker loses health to the Ecto Beam.

---

## 8. Skulker's encounter, updated

**Wanted.** At the very start of the first encounter he uses a sniper instead of the 3-shot burst. A red dot shows
where he is aiming. When the dot has been on Danny for 3 seconds he fires. Only the shield stops the shot. Once
Danny gets close he switches to the 3-shot burst.

**Where.** `Bosses/DPSkulkerBoss.h/.cpp` (moves are chosen in `ChooseMove`, shots in `FireShotAt`), the first
encounter is the street skirmish step `M10_Skirmish`.

**Steps.**
1. New move `Snipe`, used only in the skirmish while Danny is farther than a set distance (start with 1800).
2. Aiming: a thin red line from his weapon and a red dot decal or sprite where it lands (a line trace each frame).
   The dot chases Danny with a little lag so moving fast can shake it; standing still lets it settle.
3. Timer: counts up while the dot is within about 80 of Danny, drains at half speed when it is not. The line gets
   brighter and a rising tone plays as it fills. At 3 s he fires.
4. The shot: instant hit, heavy damage (new balance row `SkulkerSniper`), cannot be dodged by the dash's safe window
   and goes through intangibility; a raised shield absorbs it completely (and loses a chunk of power). Breaking
   line of sight behind a building resets the timer. Then a 2 s reload before he aims again.
5. When Danny closes inside the distance, Skulker drops the sniper (a short holster moment) and uses the existing
   3-shot burst for the rest of the skirmish. If Danny backs far away again he goes back to sniping.
6. First-time tip: "The red dot means he has you. Raise your shield before he fires."
7. The arena fight later keeps today's moves unless the owner asks otherwise. Add a TestLab bay for the skirmish
   with open distance (the current TestLab leaves the street chase out).

**Done when.** At range the dot tracks Danny, three seconds on him means a shot, the shield and cover are the only
answers, and getting close switches him to the burst.

---

## 9. Ice Beam freezes enemies into a block of ice

**Steps.**
1. A freeze component `UDPFrozenComponent` (C++) that any enemy can receive: Ice Beam contact builds a freeze meter
   (about 1.5 s of beam on a normal ghost); when full the enemy is frozen for 4 s.
2. Frozen: movement and attacks stop (pause AI, stop animation by setting the mesh's play rate to 0), an ice block
   mesh appears around it (a chunky faceted crystal sized to the enemy's bounds, translucent blue material with
   frost and a faint refraction), frost particles. A flying ghost hangs in the air.
3. Shatter rule: a punch or Ecto Ball on a frozen enemy does extra damage and breaks the ice early with a shatter
   effect and sound. Otherwise it thaws with cracks in the last second.
4. Bosses do not freeze solid; they are slowed for 2 s and show frost (so fights cannot be skipped).
5. Ice Beam level 2 and 3 freeze faster and longer.
6. Hook it where the Ice Beam's `DealAttack("IceBeam")` lands (item 7's shared entry point).

**Done when.** Holding the Ice Beam on a ghost encases it; it cannot act; hitting it shatters it; bosses only slow.

---

## 10. Sound effects, area ambience and music

**Wanted.** Good sounds for attacking and being hit, jumping, running, background noise per area, and music for
fights and cutscenes.

**How to make them.** The ElevenLabs connector can generate sound effects and music from text descriptions (it was
used for the voices). Generate, download through the editor (the device shell cannot reach the site), convert to
WAV with ffmpeg, import with a script like `lib/dec17_voice_import.py`.

**Budget (decided): at most 8,000 ElevenLabs credits for all sound and music.** About 20,000 were left for the month
on 17 Dec, and voices need some of the rest. Before each batch ask the connector for an estimate (`estimate_only`),
keep a running total in your report, generate one take of each, and stop at 8,000. Sound effects are short and
cheap; music and long loops cost far more, so spend in this order and cut from the bottom when the budget runs out:
1. player sounds (punch, hurt, jump, land, footsteps, dash, each power);
2. enemy and boss sounds needed by items 1, 4b, 8 and 9;
3. one fight track and one boss track (60 to 90 s, loopable);
4. ambience loops for the town (day), Fenton Works and the school;
5. everything else on the list (more ambience, per-boss music, cutscene music, stings).
Whatever is not made is listed for the owner with its estimated cost. Free sources are fine for the rest only if
the licence allows use in a game without conditions (CC0); note the source of each file. Music must be original instrumental: do not ask for the
show's theme or anything "in the style of" a named song.

**List to produce (confirm the list with the owner before generating).**
- Player: punch swing ×3, punch hit ×3, hurt ×3, jump, land, footsteps (pavement, grass, indoor floor; 4 each),
  flight loop, going ghost and back, dash whoosh, each power (zap, ball throw and hit, beam loop and hit, ice beam
  loop, freeze and shatter, shield up, shield hit and break, invisibility, intangibility, wail, thermos open, pull
  and close).
- Enemies: ghost hurt and defeat, Skulker (sniper charge, sniper shot, burst, jets), Ember (strum, wave, shield
  burst), Technus (blink, bolt, explosion), spiders (skitter, leap whine, latch, break), Lunch Lady.
- Ambience loops (60 to 90 s, seamless): town by day, town by night, park, school hall, Nasty Burger, Fenton Works
  house, lab hum, Ghost Zone, Vlad's mansion.
- Music: exploration (calm), tension (ghost near), fight (standard), boss fight (one each for Ember, Skulker,
  Technus, Plasmius, Lunch Lady, or two shared tracks to start), cutscene (warm, tense, sad), victory sting, defeat
  sting.

**Wiring.**
1. The game already plays named sounds through `UGameSoundLibrary::PlayGameSound(name)`; find its table and add the
   new names there so sounds can be swapped without code.
2. Footsteps: animation notifies on the walk and run animations, or a foot-timing check in code, with a ground
   trace choosing the surface.
3. Ambience: one `ADPAmbienceZone` volume type per area that cross-fades its loop in and out; night versions follow
   the town clock.
4. Music: a small music manager with states (explore, tension, fight, boss, cutscene) that cross-fades; fights set
   the state when a boss bar appears or a wave spawns; cutscenes set theirs from the mission step.
5. Volume sliders: make sure sound, music and voice are separate sound classes so the settings menu can mix them.

**Done when.** Every action in the list makes a sound, each area has its own background, and music changes when a
fight or cutscene starts and returns afterwards.

---

## 11. The Danny Phantom armour as a wearable suit

**Wanted.** A real Blueprint for the armour so Danny can wear it; the player's model becomes the suit.

**What exists.** `/Game/Characters/PhantomMech/SK_PhantomMech` with its own skeleton and 9 animations (walk, run,
jumps, dodge roll, vault). The static suit stands in the cryo pod in the Fenton Works lab (`BP_CryoPod`, flag
`MechSuitUnlocked`). This PhantomMech model is the wearable one.

**New animations from the owner (17 Dec), not imported yet.** A newer export of the same model with three idles
added is at `SourceAssets/Characters/PhantomMechAnimated_WithIdles/PhantomMechAnimated_WithIdles.fbx` (animations
inside: `Idle_5`, `Idle_8`, `Idle_10`, plus the nine already in the game). Import **only the three idle animations**
onto the existing skeleton `SK_PhantomMech_Skeleton` as `A_PhantomMech_Idle_5/_8/_10` (animation-only import; do
not re-import the mesh, so the pod and materials are untouched). If the bone names do not match the existing
skeleton, stop and say so before re-importing the whole model. The import script used for the first nine is
`lib/dec17_import_models.py`.

**Approach (preferred): swap the mesh on the existing player, not a second character**, so powers, saving, the
camera and missions keep working.
1. An animation Blueprint for the suit skeleton: idle (one of the three new idles as the main one, the other two
   as occasional variations), walk, run, jump, fall, land, dodge roll on the dash.
2. A component on the player, `UDPArmourComponent` (C++): `EnterSuit()` swaps the skeletal mesh and animation
   Blueprint, adjusts capsule size and camera distance for the bigger body, and applies suit rules; `ExitSuit()`
   puts everything back.
3. Suit rules (confirm with the owner): more health or damage reduction, a heavy punch, slower turning, no
   invisibility or intangibility while worn, its own energy that drains, Ecto Beam and Ball still work from the
   suit's hands (sockets needed on the suit skeleton for the hands).
4. Getting in and out: interact with the opened cryo pod (the pod's canopy already opens on the flag) → short
   step-in moment → the pod shows empty while the suit is worn. Getting out returns the suit to the pod, or leaves
   it standing where he exits (simpler: only at the pod, first version).
5. The mission that unlocks the pod is not written yet; add a TestLab button "Wear the suit" and the console
   command `DP.StoryFlag MechSuitUnlocked 1` for testing.
6. Save: remember whether the suit is worn.

**Done when.** At the pod he can put the suit on, move with its animations, fight, and take it off again, and
nothing about powers or missions breaks either way.

---

## 12. Driving the Fenton vehicle

**Wanted.** Driving mechanics for the Fenton car the owner uploaded.

**What exists.** `AVehDrivableCar` already gives a drivable car (the family car): enter and exit, camera, speed,
steering, grip, handbrake, headlights, `CarId`, a mission gate. The uploaded model is
`/Game/Objects/Vehicles/FentonAssaultVehicle/SM_FentonAssaultVehicle` (one static mesh). It appears on the lab pad
once the flag `AssaultVehicleUnlocked` is set.

**Steps.**
1. Make `BP_FentonAssaultVehicle`, a child of `AVehDrivableCar`, with the uploaded mesh as the body. Because it is
   one mesh, the wheels cannot spin separately; either accept that for now, or ask the owner for the wheels as
   separate pieces (the "tracks and wheels" model has them).
2. Tune it to feel heavy: lower acceleration, higher top speed on straights, wider turning, more grip, a taller
   ride height, a bigger collision box, camera farther back. Seats: driver position and exit points measured from
   the mesh.
3. Extras (decided: all four are wanted eventually). Build them in this order, each behind its own property so it
   can be switched off, and stop after any of them if time runs short: horn; ramming (ghosts and traffic are
   knocked aside, with damage from the balance table); a short boost on a cooldown with a jet effect; a ghost
   shield bubble while driving that drains its own meter. Controls for each go in the driving input context
   (`IMC_Driving`) and the controls screen.
4. Getting it out of the lab: the lab is underground. Simplest: when unlocked it is also parked outside Fenton
   Works (a parking spot beside the family car), and the lab pad shows it as a display. Later: a lift or a garage
   door cutscene.
5. Gate it with the `AssaultVehicleUnlocked` flag; `CarId = "FentonAssaultVehicle"` so the save remembers where it
   was left.
6. Traffic and roads already exist; check it fits the lanes and tunnels (it is wider than the car).

**Done when.** With the flag set, the vehicle is parked outside, can be entered, driven around town, parked and
left, and it is where he left it after a save and load.

---

## Decisions from the owner (17 Dec)

1. Item 3: yes, the old teleport zones and old dialogue components may be removed once the replacements are tested.
2. Item 4a: yes, the Ecto Beam comes only from the rift. Freeing the Subdivision will later be tied to the
   citizens' attitude and world behaviour (not part of this plan).
3. Item 4b: no data core. If Technus is destroyed, the shops and upgrades do not open.
4. Item 10: up to 8,000 ElevenLabs credits for sound and music; do what is possible within that.
5. Item 11: the PhantomMech model is the suit; idle animations were supplied (see item 11).
6. Item 12: all the car extras are wanted eventually.

## To-do later (not in this pass)

- **Flying car.** The owner wants one at some point. When item 12 is built, keep the drive code tidy enough that a
  flying mode (lift off, hover, bank, land) can be added as a second movement mode on the same vehicle class.
- Freeing the Subdivision through the citizens' attitude and behaviour.
- The mission that unlocks the armour pod, and the missions that set `AssaultVehicleUnlocked`.
- Getting the vehicle out of the lab properly (lift or garage door scene).
- The Vlad "Road Trip" mission: a script from an earlier branch (`Tools/ClaudeBridgeLib/road_trip.py`) builds the
  Wisconsin map and rewrites mission M12. It has never been run, and several of its lines read as copied from the
  show and must be rewritten first. Do not run it as part of this plan; ask the owner.
- Eleven old dialogue rows (`Sam_01..05`, `Tucker_01..05`, `M4_Ghost_1`) have no voice clip because they read as
  lines from the show. Item 3 rewrites or retires them; voice the rewritten ones with the owner's voices.

## How each stage ends

For every stage: build, run the relevant TestLab buttons yourself only if the owner is not using the editor
(never touch his Play session), then report in plain words: what changed, what to look at, what was not tested,
anything skipped, and remind him to commit. Update the design doc with one short section per finished item. Wait
for his go-ahead before the next stage.

## How to start (give this to the coding session)

"Read `Tools/Plans/PLAN_2026-12-17_gameplay_pass.md` fully, then section 0 again. Start with Stage A. Before any
build or editor job, check that Play is not running and nothing is unsaved. Report after each stage and wait."

## Not in this plan

A second list about a "DC mission" (airship ammo drops, weapon Blueprints, speedsters, tank drop-off, time slow,
grenadier) was sent and then cancelled. It reads like a different game, so nothing here covers it.

## Progress log

**Stage A, 17 Dec (build b928).**
- Item 5 done: wheels open after 0.75 s (`GameEdits/Settings.txt` and the default in `DPPowerWheel.cpp`).
- Item 6 base done, with one change from the plan: no upgrade stations are placed in any map, so nothing could
  upgrade an `EDPPower::Dash`. The dash is upgraded through the money shop at the lab computer instead (the menu
  players actually use): item `WB_DashBooster` in `DA_Shop_Workbench`, 140, buyable twice, effect `DashLevel`.
  `UDPCombatSubsystem::GetDashLevel` = 1 + bought (or `DP.DashLevel` to force it). Launch speed ×1.2 / ×1.4 (distance
  grows with the square of speed, so about ×1.4 / ×2 the distance), level 3 cooldown 0.7 s, safe window and flash
  stretch with the level. All tunable in Settings.txt. The dodge input has no on-screen name, so nothing to rename.
  Not done yet: the trail effect and new sound (moved to Stage E with item 10).
- Item 7 diagnosis done: the beams trace on the Visibility channel. Character capsules ignore it, so only models with
  a physics asset could be hit, and only the generic ghost has one (Skulker, Ember, Technus, Plasmius and the others
  have none). Fix: `UDPCombatSubsystem::TickEnemyTraceBlock` makes the capsule of every shown character tagged
  `Enemy` or `Boss` block Visibility, and undoes it when hidden, cloaked or untagged. Debug: `DP.LogHits 1` writes
  every hit with how it was dealt (or "NOTHING TAKES IT"). The full attack-by-enemy table is Stage B.
- TestLab: tool buttons (dash level 1/2/3/as bought, show hits on/off), script `lib/dec17_testlab_tools.py`.
- Earlier the same night (b926/b927, before this plan): God Mode sets `GhostPowersEngaged`; the Ecto Beam deals damage
  every tick (one wire added in `BP_MainCharacter`, backup `/Game/_Backups/Beam`); the beam pose is held while a beam
  fires; Ember's shield visuals are all cleared when it breaks.

**Stage B, 17 Dec (builds b929 to b931).**
- Item 7: new interface `IDPHittable` (`Combat/DPHittable.h`) for code enemies; `DealAttack` now handles targets tagged
  `Immune` (grey flash and "NoEffect" sound), beams build up credit on one-hit enemies before a hit counts, and the
  Ghostly Wail goes through `UDPCombatSubsystem::GhostlyWail` (it used to hit Danny himself; swapped in
  `BP_MainCharacter`, backup `/Game/_Backups/Wail`). New balance rows: EmberShieldBurst, WailBoss, SkulkerSniper,
  TechnusBolt, TechnusShock, SpiderBite, SpiderLeap, CarRam (20 → 28 rows). TestLab: "Damage check" buttons spawn
  one of each enemy (`DP.TestDamageRow`).
- Item 9: Ice Beam fills an ice meter (1.5 / 1.1 / 0.8 s by level), then the enemy is frozen in `SM_IceBlock` for
  4 / 5 / 6 s; a punch, ecto orb or finger blast shatters it for double damage (`NS_IceShatter`). Bosses only slow.
- Item 1 (Ember): when her shield breaks she sets off three rings (`SM_EmberBurstRing`, `NS_EmberShieldBurst`) that
  can't be blocked and knock every power off Danny; then she runs between spots, pops a short shield, and plays
  Calling when weakened.

**Stage C, 17 Dec (builds b932 to b934).**
- Item 8 (Skulker): street skirmish starts in a sniper stance: red laser and dot, 3 s lock that breaks behind cover,
  only a raised shield stops the shot (costs 25 power). Close in and he drops the rifle and fights as before.
- Item 4b (Technus): new `ADPTechnusBoss` and `ADPRobotSpider` (code-built bodies: monitor, tower, keyboard). Spiders
  crawl, crouch, leap one at a time, latch on (bites, slow, "SHAKE THEM OFF"); dash, intangibility or a punch throws
  them off. After 10 spiders he fights: green bolts and a floor shock ring you jump over; only the Ecto Beam really
  hurts. Worn down: thermos him. Beam him past zero: destroyed, flag `TechnusDestroyed`, the upload step is skipped
  (`SkipIfStoryFlag`), the lab computer and shops say they will never open. Mission M11 steps are now `M11_Technus`
  and `M11_TechnusCapture` (backup `/Game/_Backups/Technus`). Casper High: the stand-in wave is retired (renamed,
  folder `Missions/M11/Retired`, tag `Retired_M11_Boss`), the three computers are tagged `TechnusSpawn`, six
  `TechnusSpot` points. TestLab Technus bay rebuilt. Technus's lines are text only for now.

**Stage D, 17 Dec (builds b935, b936).**
- Item 2 (tutorial): the attack button as human with any power picked now throws the basic punch (10 wires added in
  `BP_MainCharacter`, backup `/Game/_Backups/Tutorial`); human punches use the soft `FentonPunch` row. Flag
  `TutorialOver` is set by M2's last step (old saves: M2 complete counts). Until then: no roaming ghosts, spawn areas
  or ghost chases; level doors and bus stops refuse every map but Fenton Works and the maps the active mission goes
  to, with Danny's line `Tutorial_Locked`. The town map has no travel of its own, so it needed no lock.
- Item 4a (rift): `ADPRift` (tear mesh `SM_RiftTear` with the boiling `M_Rift`, layered `NS_Rift`, `NS_RiftClose`),
  mission `DA_M10b_TheRift` between M10 and M11 (M10 backup `/Game/_Backups/Rift`), new objective field
  `OpenTownMapAtTag` (the town map opens by itself with a pulsing "Go here"), the Subdivision no longer gives the
  Ecto Beam. Placed behind Sam's house in OpenWorldMap (always loaded, tag `M10b_RiftSpot`); TestLab button "Rift".
- Item 3: list script written (`lib/dec17_teleports_list.py`); swap not done yet (see the morning report).

**Effects, 17 Dec (owner's note: layered Niagara, as rich as the Ghost Zone).** New kit `lib/fxkit.py`: nine HLSL
particle materials in `/Game/FX/Kit` (glow, flash, shock ring, spark streak, smoke, shard, debris, electric arc, beam)
and `layered()`, which builds one system from several emitter templates. Rebuilt on it: rift, rift closing, Technus
blink / burst / smoke, spider break (with mesh debris), ice shatter (with real ice chunks), Ember shield burst, the
vehicle jets and the dash trail (`lib/dec17_fx_rebuild.py`).

**Stage E, 17 Dec (in progress).**
- Sound (item 10): 62 sound effects, 9 ambience loops, 7 music pieces (fight, boss, explore, tension, cutscene,
  victory, defeat) and 8 voice lines generated on ElevenLabs flow `sVfpeTzg8xwDpxNCMeyk`, about 3,600 credits of the
  8,000. Code plays them by name: punch swing and hit, player hurt, ghost hurt, beam and ecto hits, dash; the music
  system gained tension, cutscene and night loops and treats any boss bar as boss music.
- Item 11 (armour): `UDPArmourComponent` + `ADPSuitStation`, console `DP.Suit 1/0`. Animations are chosen in code
  (no animation Blueprint yet). Idle import script `lib/dec17_mech_idles.py`.
- Item 12 (vehicle): `ADPFentonAssaultVehicle` (model as body, heavy tuning, horn, ram, boost with jets, shield
  bubble); controls, Blueprint child and parking spot by `lib/dec17_vehicle_suit.py`.

**Finished, 17–18 Dec evening (builds b939, b942; the editor had frozen on an effect delete at 6 AM).**
- Layered effects built (11 systems). The six rebuilt boss/ice/Ember effects now live in `/Game/FX/Layered` (the code
  points there); the old single-layer ones are left in their old folders, unused, to be deleted later (deleting a
  loaded effect froze the editor once).
- Audio downloaded, converted and imported: 62 `SFX_*` in `/Game/Audio/SFX/Game`, 9 `Amb_*` and 7 `Mus_*`/`Sting_*`
  (looping set), 8 voice clips in `/Game/Audio/Dialogue/Voice`. ElevenLabs spend about 3,600 credits.
- Armour idles imported (`A_PhantomMech_Idle_5/_8/_10`); driving extras mapped (H, Left Shift, Q; pad: left stick
  click, X, left bumper); `SuitPunch` row; `BP_FentonAssaultVehicle`; the vehicle parked beside the family car;
  the model is scaled ×2 (it came in about 1.9 m long).
- Item 3: seven `Door (was BP_TeleportZone…)` doors in Casper High, Nasty Burger, Sam's house, Vlad's mansion and the
  open world, each replacing its zone; zones moved to `Retired/TeleportZones`, not deleted. The Ghost Zone zone is
  kept. Old dialogue: still in 2 placed actors and these Blueprints: BP_FriendParentClass, BP_MaddieFriendParentClass_Child,
  BP_JackFriendParentClass_Child, BP_SamAI, BP_Sam, BP_Jack, BP_Maddie, BP_EvilDanny (AC_Dialogue) and BP_MainCharacter
  (AC_CutsceneDialogue). Not removed yet: it needs a play test first.
