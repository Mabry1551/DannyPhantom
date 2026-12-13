COMBAT BALANCE - how to change how hard things hit
====================================================

WHERE
  Content Browser:  Balance / DT_Attacks      (double-click it; no Blueprints to open)
  One row per attack. Change a number, press Save, press Play.

WHAT THE COLUMNS MEAN
  Row name    What the game looks up. Do not rename a row.
  Label, Who  For people reading the table.
  Damage      Health taken per hit (per tick for the two beams).
              Danny has 100 health. An ordinary ghost has 100. A stand-in boss has 400 or 500.
  Shove       How far the target is thrown back. 1 = normal. The finisher uses 2.2.
  PowerCost   What the power costs Danny today, written down from the Blueprint.
  Cooldown    Written down for reference.
              PowerCost and Cooldown are NOT live yet: changing them here changes nothing in the game.
  Effect      The extra reaction a ghost plays: 0 none, 1 slowed (ecto beam), 2 iced (ice beam), 3 frozen for 6 s (ice spikes).
  Notes       Anything worth remembering.

ROWS THAT END IN _Enemy
  The same orb is fired by Danny and by ghosts. "EctoOrb" is what it does to a ghost; "EctoOrb_Enemy" is what it does to Danny.

SEEING THE NUMBERS WHILE YOU PLAY
  Console:  DP.ShowDamage 1     every hit floats a number and the attack's row name over the target.

GLOBAL DIALS (still there, on top of the table)
  Config/DefaultGame.ini, section [DannyPhantom.Balance]:  DamageToPlayer, DamageToEnemies, DamageToBosses.

WHAT USES THE TABLE
  Danny:    finger blast, ecto orb, ecto beam, ice beam, ice spikes, punch one, punch two, the finisher.
  Enemies:  ghost orbs, Plasmius's orb, Ember's fireball and guitar wave, Skulker's blaster, charge and rocket.
  Skulker keeps his own health; the table scales each hit against the ecto orb (an orb is one "normal" hit on him).

WHAT DOES NOT USE IT YET
  Ghostly wail (its Blueprint sends the hit to Danny himself; it needs fixing before it can be tuned).
  The thermos pull (it is a capture, not an attack).
  Ember (she counts hits, not damage) and the loudspeakers.
  Plasmius taking damage (his Blueprint has no damage event at all yet).

ADDING AN ATTACK
  Add a row. In a Blueprint, where the hit lands, call "Deal Attack" (Danny Phantom > Combat), give it the target and the row name.
  From C++:  UDPCombatSubsystem::DealAttack(this, Target, TEXT("RowName"), this);
  A projectile shared by several enemies: give the spawned projectile the actor tag  Attack:RowName  and it uses that row.

OTHER SWITCHES
  DP.Melee 0            punches go back to animation only
  DP.EnemyWarnings 0    enemies on foot stop glowing / taking turns
  DP.EnemyAttackers N   how many enemies on foot may attack at once (default 2)

Set up by Tools/ClaudeBridgeLib/balance_setup.py. Blueprint backups from before the change: Content/_Backups/Damage.
