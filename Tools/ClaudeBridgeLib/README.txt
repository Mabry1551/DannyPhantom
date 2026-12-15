Copies of Claude's editor scripts (school builder, mission placement, cutscene builders, mission cleanup).
They normally live in Saved/ClaudeBridge/lib, which git ignores. On a new computer, copy these .py files
into Saved/ClaudeBridge/lib after opening the project once.

road_trip.py is different: it is run once by hand and builds the whole road trip mission (M12): the dialogue lines,
the new Wisconsin map, this mission's pieces in Wisconsin, VladsMansion, FentonWorks and OpenWorldMap, five cutscenes
and the mission's steps. Before running it: compile the game (it needs the new DPPlasmiusDuel) and save or discard
any unsaved map changes. To run it: copy it into Saved/ClaudeBridge/inbox while the editor is open (its output goes to
Saved/ClaudeBridge/outbox/road_trip.log), or use Tools > Execute Python Script. It can be run again safely.
It finds cine.py and blockout.py in Saved/ClaudeBridge/lib, or in this folder if they are not there.
