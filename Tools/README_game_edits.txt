GAME EDITS - for whoever works on the tool itself
=================================================
The person's instructions are in GameEdits/START HERE.txt. This note is about how it is built.

What it is
  Content/Python/game_edits.py   reads the GameEdits folder and applies it to the map open in the editor
  Content/Python/init_unreal.py  starts it and calls its tick() once per editor frame (it looks at the folder once a second)
  GameEdits/                     the person's text files, dropped-in sounds and models, and the undo notebook
  Tools/GameEditsTests/          a stand-in "unreal" module and tests for the logic

How it keeps things reversible
  - Anything it adds gets the tags "GameEdit" and "GE:<id>" (id = map / file / kind of block / block name).
    Applying again updates that same actor. When the block is gone, the actor is removed.
  - Before it changes something that was already in the map, it writes the old value into GameEdits/_memory/memory.json
    and puts it back when the line is gone. The same for [Kind ...] defaults and settings.
  - Settings are set in the running editor and also kept between two marker lines at the end of
    Config/DefaultEngine.ini, under [ConsoleVariables], so they hold when the game starts outside the editor.
  - It saves only if the editor had no unsaved changes before it started. Otherwise it says so in Results.txt.

Adding a new kind of block
  Add the word to VERBS and MAP_VERBS, write a do_<kind> method on MapApplier next to the others, add it to the
  handlers in MapApplier.run, describe it in GameEdits/START HERE.txt and add a check to Tools/GameEditsTests/run_tests.py.

Testing
  python Tools/GameEditsTests/run_tests.py
  The tests run outside Unreal against fake_unreal.py. They prove the reading, matching, undo and bookkeeping.
  They cannot prove the real editor accepts each call, so try a new block in the editor too and read Results.txt
  and the Output Log (lines start with [GameEdits]).
