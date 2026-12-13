ZONES, THE TOWN MAP AND TIME CARDS
==================================

ZONES
- Each zone is a box in the open world map (Outliner folder "Zones", actors named "Zone - ..."). Move or resize the box to change the zone.
- On each box you can change: how many ghosts roam while it is haunted, how long before a beaten one is replaced,
  which ghost roams, which missions keep it quiet, and how busy the pavements are while haunted and once freed.
- A zone's state is worked out from the story, not stored by hand:
    Quiet      before the going-ghost mission (M4) is finished
    Haunted    after M4, until the mission that frees it is finished
    Contested  while the mission that frees it is running
    Freed      once that mission is finished
- Which mission frees which zone, the zone names and the money paid are in
  Source/DannyPhantom/World/DPZoneSubsystem.cpp (ZoneFreedBy, ZoneName, ZoneReward). Today:
    The Park -> M8 (Ember)      Nasty Burger Block -> M9      East Side -> M10 (Skulker)      School Road -> M11
  The Fenton Works Neighbourhood, the Subdivision and Sam's Neighbourhood stay haunted for later episodes.
- Console: DP.Zones 0/1 (everything), DP.ZoneGhosts 0/1 (roaming ghosts), DP.ZoneHaze 0/1 (green tint).

TOWN MAP
- Opens with the View/Back button on a controller or M on the keyboard; B, Esc or M closes it.
- Roads and named places come from Content/Data/TownMap.json. After re-baking the roads, copy the "segments" from
  Tools/Roads/road_network.json into that file again (the first lines of zones_setup.py's run notes show how it was made)
  and edit the "pois" list to add or move places (kind: home, shop, bus, place).
- For a packaged game, add Content/Data to "Additional Non-Asset Directories to Copy" in the packaging settings.

TIME CARDS
- Every mission step has a "Time Card" text. If filled in, a dark card with that line ("The next day") shows for
  about three seconds as the step begins.

SCRIPT
- Tools/ClaudeBridgeLib/zones_setup.py re-creates the zone boxes, the map button, the lines and the park cutscenes.
