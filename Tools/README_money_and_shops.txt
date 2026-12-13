MONEY AND SHOPS - how it works and how to add to it
===================================================

The code is in Source/DannyPhantom/Economy.
  Eco*            generic: wallet, shop data, shop counter, buy menu. Nothing in these knows about this game,
                  so the folder can be copied into another project.
  Game/DP*        the glue for THIS game: what each item effect does, the HUD readout, the interact prompt,
                  the coin pickup.

ADD AN ITEM TO A SHOP
  1. Open the shop's data asset in Content/Economy/Shops (for example DA_Shop_NastyBurger).
  2. Add an entry to Items and fill in:
       Item Id        a unique short name, e.g. NB_Shake (used to count how many were bought)
       Name, Description, Price
       Colour or Icon the square shown beside the name
       Effect         what it does (see the list below)
       Amount         how much of the effect
       Max Purchases  0 = can be bought any number of times; 1 or more = stock limit for the whole save
       Required Flag  leave as None, or a story flag that must be set before the item is offered
  3. Save. No code or build is needed.

EFFECTS THIS GAME UNDERSTANDS (Economy/Game/DPEconomyGlue.cpp)
  Health            restores Amount health straight away (refused when health is already full)
  ThermosReach      the thermos reaches Amount centimetres further, for good
  CaptureThreshold  named ghosts can be captured Amount sooner (0.05 = at 25% health instead of 20%)
  Armour            every hit hurts Amount less (0.10 = 10% less), down to half damage at most
  StoryFlag         sets the story flag written in Param (the hook for outfits: e.g. Outfit_BeachShirt)
  A new effect needs a few lines in DPEconomyGlue.cpp (CanBuy for a reason to refuse, Apply or ApplyUpgrades
  for what it does).

ADD A SHOP
  1. Right-click in the Content Browser > Miscellaneous > Data Asset > EcoShopData. Give it a name, a greeting
     and items.
  2. Drag a DPShopCounter into the level where the player should stand. Set its Shop to the new data asset and
     set the prompt text on its Interactable ("Order food").
  The counter works for Danny Fenton only and steps aside while a mission step needs the interact button.

ADD MONEY TO A LEVEL
  Drag in a DPMoneyPickup and set Amount. Each one can be collected once per save.

GIVE MONEY FROM ELSEWHERE
  Mission data assets have Reward Money (paid when the mission ends).
  From a Blueprint: get the Eco Wallet Subsystem and call Add Money (amount, reason) or Collect Pickup
  (a unique name, amount, reason) for something that must only ever pay once.
  Emptying the thermos at the portal pays per ghost (settings on the thermos subsystem: 15 each, 60 for a
  named ghost).

WHERE IT IS SAVED
  Inside the story progress, so money, purchases and collected coins follow the same checkpoints and save
  slots as missions do. Dying and reloading a checkpoint puts the wallet back to what it was at that checkpoint.

REBUILD THE FOUR SHOPS, REWARDS AND COINS
  Tools/ClaudeBridgeLib/economy_setup.py (it only replaces its own pieces).
