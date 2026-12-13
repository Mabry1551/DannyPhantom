# Continuity audit, 12 Dec 2026

A script read every mission step (M1 to M12) and every story character, talk point, trigger, wave, placement, crowd, vehicle and mission prop in Fenton Works, Casper High, Nasty Burger, Vlad's mansion, Sam's house, the beach and the open world. Step-by-step table: timeline.csv (waves only spawn on their own step; props held below the floor by a placement are listed but out of sight). Nothing was play-tested.

## Gaps found and fixed (12)

**Story people missing (2)**
- Mom and Dad never appeared in Open Season: their copies inherited the portal mission's "parents left" flag. Flag cleared (this is why Jack was missing).
- "Dad is waiting by the van" had no Dad. Added Dad beside the family van for Open Season; gone once the van leaves (new flag M10_VanLeft on "Get in the van").

**Same person twice (2)**
- Trophy and van-ride scenes: the scene's Jack stood beside the placed Jack. New C++ rule: when a scene brings its own copy, the placed actor tagged DP_<Name> hides for the scene.
- Dad in the kitchen twice in M9, M11, M12. The Open Season copy is now Open Season only.

**Family not acting like they live there (2)**
- Dad stood still M9 to M12; the household Dad now walks lab, living room and garage, and "Ask Dad about the car" follows him.
- Dad's lab spot was a metre above the floor; moved onto the floor.

**Left behind or there too early (3)**
- Gym speaker stacks, punch table and bowl: now only during M5.
- Park loudspeakers stood there from the start: now only during the park concert.
- Stakeout van and Dad at the salvage yard all day: now appear from the van ride.

**Vanishing in view (2)**
- Sam and Tucker (end of M9) and Tucker (end of M11) now walk off.

**Prompt clash (1)**
- Two invitation prompts on the same spot on the last Open Season morning; the first stops once that morning starts (M10_Morning2).

**Unused leftovers removed (3, Claude's own):** "M10 Portal" talk point, retired Lunch Lady stand-in wave, retired Skulker stand-in wave.

## Checked and fine
- Time cards match where Danny wakes.
- Following friends hide during cutscenes.
- Ember, Skulker and the Lunch Lady show only in their own missions.
- Crowds, dance and football pieces, and Nasty Burger fight pieces are mission-only.
- The old park arena pieces are gone.

## For you to decide
1. Two Mr. Lancers at school in M1 (your BP_Lancer near (2300, -3150) and Claude's M1 Mr. Lancer in the classroom). Which stays?
2. BP_SamAI is always in Sam's house, even when the story has Sam elsewhere. Only home when no mission has her elsewhere?
3. The Ops Center on top of Fenton Works is hidden until flag FentonOpsCenterBuilt, but in the show it is there from the start. The Ops Center pass will fix this unless you want it hidden.
4. When M9 ends, Open Season's Sam, Tucker, Dash and Paulina appear briefly in the Nasty Burger before the night scene loads. OK, or start Open Season elsewhere?
