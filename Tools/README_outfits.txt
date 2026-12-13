OUTFITS - how to add one
========================

What exists
-----------
- Outfit files live in Content/Outfits (one "Fit Outfit Data" asset per outfit).
- The wardrobe in Danny's bedroom opens the menu. Two tabs: Danny (form name "Human") and Phantom (form name "Ghost").
- The game keeps the chosen outfit on Danny through every change of form, level load and reload,
  and saves one choice per form with the story progress.
- Console: DP.Outfits 0 leaves the body alone (for testing), DP.Outfits 1 turns it back on.

The one rule: same skeleton
---------------------------
Anything Danny wears must be skinned to the skeleton of the body it goes on:
  Danny (Human)   -> DannyFenton_Skeleton   (body: Characters/danny/DannyFenton/DannyFenton1)
  Phantom (Ghost) -> DannyPhantom_Skeleton  (body: Characters/danny/DannyPhantom/DannyPhantom)
On import, pick that skeleton in the import window instead of letting Unreal make a new one.
If the skeleton is different the outfit is refused and the log says so ("does not use the body's skeleton").

A) A whole new model (the simple way)
-------------------------------------
1. Import your model as a Skeletal Mesh, choosing the right skeleton above.
2. In Content/Outfits: right-click > Miscellaneous > Data Asset > "Fit Outfit Data". Name it OF_Human_<Name> or OF_Ghost_<Name>.
3. Fill in: Display Name, Description, Form (Human or Ghost), Swatch colour (or a Picture), Sort Order,
   and put your model in "Whole Mesh".
4. Unlock: Free, or Flag / Bought with an Unlock Flag and an Unlock Hint (the hint is shown while it is locked).
That is all. It appears in the wardrobe the next time you press Play.

Note for Phantom whole models: invisibility fades the body's FIRST material. Give your model's first material
slot a material made from Content/Outfits/Materials/M_Body_Ghost_Recolour (or from the game's own
M_PhantomInvisibleTopDownMAT) and list it under "Materials" (slot 0), or the new suit will not fade.

B) Separate clothes (parts)
---------------------------
1. Model each piece (head, top, legs, shoes, accessory ...) skinned to the body's skeleton, and import each as a
   Skeletal Mesh on that skeleton.
2. Make a "Fit Outfit Data" asset as above, leave Whole Mesh empty, and add one entry per piece under "Parts":
   Slot (any name you like, e.g. top), Mesh, and optional Materials.
The pieces follow the body's bones automatically. Parts do not fade with invisibility yet.

C) A colour variant of the existing body
----------------------------------------
1. In Content/Outfits/Materials, right-click M_Body_Human_Recolour (or M_Body_Ghost_Recolour) > Create Material Instance.
2. Open it and tick the settings in the "Recolour" group:
     HueA / WidthA / StrA / ColA   recolour everything of one colour (HueA 0.6 = blue, 0.0 = red, 0.33 = green)
     HueB / WidthB / StrB / ColB   a second colour
     DarkMax / StrDark / DarkCol   recolour the black and dark grey parts (Phantom's suit)
     LightMin / StrLight / LightCol recolour the white and light grey parts (Danny's shirt, Phantom's trim and hair)
   Str = 0 means off, 1 means fully recoloured.
3. Make a "Fit Outfit Data" asset and add your instance under "Materials" with Slot Index 0.

Unlock flags the game understands
---------------------------------
  Mission:M8          that mission is finished
  Tokens:3            at least 3 hidden tokens found
  anything else       a story flag - a shop item with Effect "StoryFlag" and Param <flag> sets it when bought
                      (the Beach Shirt at the beach shack sets Outfit_BeachShirt)

Naming
------
  OF_Human_<Name>, OF_Ghost_<Name>   outfit data assets
  MI_Human_<Name>, MI_Ghost_<Name>   their materials
Do not rename an outfit asset after players have saves: the save remembers it by name
(or fill in "Outfit Id" once and never change it).

Rebuild the first set
---------------------
Tools/ClaudeBridgeLib/outfits_setup.py makes the colourable copies, the first ten outfits and the wardrobe again.

For another game
----------------
Source/DannyPhantom/Outfits holds the generic half (FitOutfitData, FitOutfitSubsystem, FitWardrobeMenuWidget,
FitWardrobe). The Game folder inside it is this game's half: which forms exist, what a flag means, the
interact prompt, and keeping the outfit on through this game's transformation.
