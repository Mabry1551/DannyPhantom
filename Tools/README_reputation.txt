REPUTATION SYSTEM - how it works and how to reuse it
====================================================

What it measures
----------------
Every value runs from -100 (terrified / hostile) to +100 (adoring).
  Town    - what the whole town feels about the player.
  Area    - each area's feeling ON TOP of the town's (here: the zones, e.g. "Park").
  Person  - each person's own memory of what they saw the player do, ON TOP of both.
A person's opinion = Town + their Area + their own memory (clamped to -100..100).
Their own memory fades back toward 0 as play time passes (DriftSeconds), so people drift
toward their area's and the town's mood unless they keep seeing things.

Reactions (from a person's opinion; bands set in Config/DefaultGame.ini [Reputation])
  Flee      opinion <= FleeBelow (-40)     scream and run
  Wary      opinion <= WaryBelow (-10)     stop and stare, walk off if he comes close
  Neutral   below FriendlyAbove (15)       a quick look now and then
  Friendly  below FanAbove (45)            wave / cheer
  Fan       FanAbove and up                walk over, say hello, will talk to him as Phantom

Events
------
Events are rows of /Game/Balance/DT_ReputationEvents (row name = event name):
  TownChange     added to the town
  AreaChange     added to the area the event happened in
  WitnessChange  added to each person who can SEE the spot (line of sight) within...
  WitnessRadius  ...this many cm (0 = only the one person the game names, e.g. the one who screamed)
Edit the numbers freely; the C++ has the same starting numbers built in for any row that is missing.
Events with a "once key" (a boss, a zone, a mission) only ever count once per save.

Events this game sends, and from where:
  GhostDefeated        a ghost beaten in a fight            Combat/DPCombatSubsystem.cpp
  PersonProtected      ...with people close by              Combat/DPCombatSubsystem.cpp
  GhostCaptured        a ghost caught in the thermos        Core/DPThermosSubsystem.cpp
  BossBeaten           Ember / Lunch Lady caught, Skulker driven off (once each)
  ZoneFreed            a zone's payoff (once per zone)      World/DPZoneSubsystem.cpp
  MissionComplete      any mission finished (once each)     Reputation/DPReputationGlue.cpp
  SeenAsGhost          a person panics at the sight of him  World/DPCitizens.cpp
  ScaredPeople         three or more people panic at once   World/DPCitizens.cpp
  CarDestroyed         a car blown up                       World/DPTraffic.cpp
  PropertyDamage       a car damaged until it smokes        World/DPTraffic.cpp
  OvershadowWitnessed  seen going into someone              Powers/DPOvershadowSubsystem.cpp
  Caught               seen changing form (witness only)    Core/DPSecretSubsystem.cpp
                       (note: being caught reloads the last save, which also undoes this)

Who counts as a person
----------------------
Any actor with the tag RepPerson. Its id is the tag "RepId:<id>" if it has one (spawned people
need this so they are the same person after a reload), otherwise <map name>/<actor name>.
Townspeople get "RepId:<map>/<route name>_<number>" - the same place on the same route is the
same person each time. Up to MaxPeople are remembered; the one not thought about for longest goes first.

In this game
------------
- Saved with story progress (FDPProgressData.Reputation). Saves from before reputation start from
  the story so far (missions done, zones freed, bosses beaten), worked out once when loaded.
- A new game starts at StartTown (-50): the town is afraid of the ghost boy.
- The story flag TownTrustsPhantom is set when the town reaches TrustAbove (75) and cleared
  again if it falls 15 below that. That flag turns off the "caught changing form" rule.
- Cars swerve away from ghost Danny where the mood (town + zone) is Wary or worse.
- HUD: a short line above the money when the town or a zone changes ("The Park trusts you more").
- Town map: "How the town feels about Phantom" along the bottom.
- Console: DP.ShowOpinions 1 draws each nearby person's opinion and reaction over their head.

Reusing it in another game
--------------------------
1. Copy Source/<Module>/Reputation/RepTypes.h, RepSubsystem.h and RepSubsystem.cpp.
   Change DANNYPHANTOM_API to your module's API macro. Leave DPReputationGlue.* behind
   (it is this game's wiring).
2. Make a DataTable with the row struct RepEventRow and your own event rows; copy the
   [Reputation] block from Config/DefaultGame.ini and point EventTable at your table.
3. Tag your NPCs RepPerson (and RepId:<something stable> for spawned ones).
4. Send events:  URepSubsystem::Get(this)->ApplyEvent("GhostDefeated", Where, AreaName, Witness, OnceKey);
   AreaName is any name you like for a region (or None). Blueprint can call ApplyEvent too.
5. React:  Rep->ReactionFor(Rep->GetOpinion(NPC, AreaName))  ->  Flee / Wary / Neutral / Friendly / Fan.
6. Save:   put an FRepSaveData in your save game; copy GetData() in when saving, SetData() when
   loading, call StartNew() for a new game.
7. Optional: bind OnChanged (event, town change, area, area change) to show your own HUD line.

Setup script: Tools/ClaudeBridgeLib/reputation_setup.py (makes the table; only adds missing rows).
