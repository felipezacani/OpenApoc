# OpenApoc's extras that change play

Features OpenApoc adds on top of the original that change how the game plays. Decision 2 in
[vanilla-plan.md](vanilla-plan.md): the fork follows the original, so each extra here is **off by
default** in the fork but kept as an option, and documented so it can be discussed with other
players and developers.

Each entry: what it does, what the original does, the fork's default, upstream's default, and the
question to ask. "Original" always means the final (GOG) programs, `UFO2P` for the city and `TACP`
for battles; addresses are evidence for readers of the original, not code to copy.

Checked 2026-12-24 (fork `feat/og-vanilla-options` from master `b50498bc`, upstream `f2c6c5e7`).
Upstream's defaults are the fork's old ones for every option (the two `options.cpp` files differ
only in the fork-only `ATVUFOMission` and in options that are not about play).

## How a player gets these defaults

- A new install gets them: the defaults are in `framework/options.cpp`.
- **An existing settings file from an older OpenApoc is brought up to date once.** The options
  whose default changed to the original's are reset (unless given on the command line), the file
  is marked with `Framework.SettingsVersion = 1`, and the main menu says how many were turned off
  (the list goes to the log). Options turned back on after that stay on (`Options::upgradeSettings`,
  test_og_settings_upgrade). **Reset page** in More Options puts the options of the page shown back
  to their defaults; on the Cityscape and Battlescape pages that is the original's rules. The settings file is `settings.conf`, by default in
  OpenApoc's preferences folder, for example `~/Library/Application Support/OpenApoc/OpenApoc/` on
  macOS, `~/.local/share/OpenApoc/OpenApoc/` on Linux, `%APPDATA%\OpenApoc\OpenApoc\` on Windows;
  next to the program when a `portable.txt` file is there.
- The button replaced the "vanilla mode" switch that was planned in `moreoptions.cpp` (a TODO with
  an unused list): with the original's rules as the defaults, resetting the rule pages is the
  vanilla mode.
- The rule for the defaults: an option that changes the rules defaults to what the original does.
  An option that only helps the player see or order things (more information on screen, extra
  shortcuts) may stay on; each one is listed with the reason. Options that replace one of the
  original's own sounds, screen layouts or controls follow the original.
- `MaxTileRepair` and `SceneryRepairCostFactor` are settings of the nightly repair below and are
  left as they are; the repair itself has its own switch, `NightlySceneryRepair`.

## Summary

| Option | What it does | Original | Fork default | Upstream default |
|---|---|---|---|---|
| **Battle** | | | | |
| InstantExplosionDamage | blasts hurt at once, without the original's short delay | one pass after a delay | off | on |
| PayloadExplosion | destroyed items go off as in the original | yes | on | on |
| NoInstantThrows | stand and turn before throwing | throws at once, stance kept | off | on |
| GravliftLineOfFire | lift floor pads never block fire or sight | they block | off | on |
| AllowForceFiringParallel | fire at a tile at muzzle height | aims at the tile's aim point | off | on |
| AutoReload | free reload from own clips when empty | yes | on | on |
| LoadSameAmmo | auto reload only with the last ammo type | any compatible clip after it | off | on |
| RunAndKneel | player units start running and kneeling | walking, standing | off | on |
| AdvancedInventoryControls | unload clips; shift-click quick moves | no | off | on |
| UFODamageModel (X-COM 1 damage) | 0-200 % damage | 50-150 % | off | off |
| StunHostileAction (mod) | stunning hurts relations | no | off | off |
| GravliftSounds | lift sound | never played | off | on |
| DebugHotkeys | F1 switches on OpenApoc's debug hotkeys (cheats) | no debug mode | off | (fork only; upstream always on) |
| InstantPrimingRealTime | "Activates now." on the real-time priming panel | turn-based only; real time starts at 0.25 s | off | always (no option) |
| PanicDropsItems | a panicking or frozen unit drops what it holds half the time | keeps its items | off | always (no option) |
| **City vehicles** | | | | |
| CrashingGroundVehicles | car falls when its road goes | destroyed at once | off (= original) | on |
| CrashingDimensionGate | craft that cannot pass a gate crashes | it waits on the gate | off (= original) | on |
| CrashingOutOfFuel | empty craft falls or crashes | destroyed, crew killed | off (= original) | on |
| ArmoredRoads | roads take 20 less damage | no road armour | off | on |
| InvulnerableRoads (mod) | roads take no damage | no | off | off |
| ATVUFOMission | all-terrain vehicles start UFO recoveries | only flyers | off | (fork only) |
| AllowAttackingOwnedVehicles | Ctrl-attack your own craft | order just follows | off | on |
| AlternateVehicleShieldSound | shield hit sound | impact sound only | off | on |
| OpenApocCityControls | OpenApoc's city controls | original controls | off | on |
| ScrambleOnUnintentionalHit | stray hits make owners launch | deliberate hits only | off | off |
| CollapseRaidedBuilding | won raid collapses the building | no | off | off |
| RaidHostileAction (mod) | raid sets owner to -100 | owner to -60 if higher | off (gives -60) | off (no change) |
| AllowManualCityTeleporters | agents and craft teleport on order | no | off | on |
| AllowSoldierTaxiUse | soldiers wait for a taxi at once | tubes first, taxi as fallback | off (= original) | on |
| CrewQuartersCollapseKills | agents die when a building's crew quarters go | nobody killed | off | on (no option) |
| NightlySceneryRepair | rebuilds the city at the owners' cost | never | off | on (no option) |
| RescueWreckTowing | wrecks carried home and repaired | wrecks stay | off | on (no option) |
| VehicleWeaponToggle | switch a craft's weapons off | always on | off | on (no option) |
| **Purchases, transfers, loot** | | | | |
| FerryChecksRelationshipWhenBuying | Transtellar must like you to deliver purchases | Transtellar not involved | off | on |
| AllowManualCargoFerry | own craft carry cargo and people | never | off | on |
| CallExistingFerry | deliveries wait for an existing ferry | a new carrier each time | off | on |
| StoreDroppedEquipment | dropped items sent to a base | lost (with a warning) | off | on |
| EnforceCargoLimits | loot limited by cargo space | no space limit | off | off |
| AllowNearbyVehicleLootPickup | all craft at the site take loot | yes for buildings, not UFOs | on (closer) | on |
| AllowBuildingLootDeposit | leftover loot kept in the building | lost | off | on |
| MarketOnRight | market stock on the right | on the left | off | on |
| **Saves** | | | | |
| Autosave | saves to the Autosave slot each new day in the city and at each battle's start | no autosave | off | (fork only) |

Options kept on as help for the player, and options that are not about play, are at the end.

## Battle

### InstantExplosionDamage (`OpenApoc.NewFeature.InstantExplosionDamage`)
- **What it does (fork):** the blast is the original's ray cast in both settings
  ([explosions-and-hazards-spec.md](explosions-and-hazards-spec.md) section 2). Off: its effect
  comes after the original's delay, (power / falloff) / 2 x 2 + 11 ticks of 1/36 s for high
  explosive and incendiary blasts and one tick for the others (`battle.cpp` `addExplosion`,
  `BattleExplosion::delayTicks`). On: the effect comes at once. The picture is shown at once
  either way.
- **What it did before (upstream):** OpenApoc's blast grows from tile to tile (two rings every 8
  ticks). On: each tile is damaged as the blast reaches it. Off: all damage waits until the blast
  has stopped growing.
- **Original:** everything in reach (map parts, units, items on the ground, fire and smoke) is
  damaged in one pass when the delay runs out (TACP `0x58BE0`, `0x7C600` -> `0x7C690` ->
  `0x7C9C0`).
- **Fork default:** off (the original). **Upstream default:** on.
- **Question:** none; the original is clear.

### PayloadExplosion (`OpenApoc.NewFeature.PayloadExplosion`)
- **What it does (fork):** on: an item destroyed by damage does what the original's item removal
  does (TACP `0x59540` with its "set off" flag;
  [explosions-and-hazards-spec.md](explosions-and-hazards-spec.md) section 5.1):
  - a grenade or mine: one in three nothing, one in three its blast, one in three its blast with
    doubled falloff;
  - a loaded gun or a clip: each round has a 1 in 9 chance to fire one shot in a random
    direction; explosive rounds explode where they land;
  - six items blow up with a fixed power and falloff from the item table (+0x0F, +0x10, now
    extracted as `destroyed_blast_power` and `destroyed_blast_depletion`): Power Sword, Dimension
    Missile, Energy Pod and Entropy Pod when empty (the Vortex Mine and the popper's bomb have
    values too but go off as grenades);
  - triggers: blasts and fire on items on the ground, the entropy enzyme eating carried items, a
    carried shield used up by a hit (`AEquipment::destroyedByDamage`).
  Off: only grenades go off, at full power; guns and clips do nothing.
- **What it did before (upstream):** on: a weapon or clip lying on the ground destroyed by a blast
  or fire exploded once at full power if its ammunition was explosive, otherwise fired up to 10
  rounds upwards; grenades always exploded at full power.
- **Original:** as "on" above.
- **Fork default:** on (the original). **Upstream default:** on.
- **Question:** none on the rule. The shot direction leans one way in the original (spec 7.10,
  not copied).

### NoInstantThrows (`OpenApoc.NewFeature.NoInstantThrows`)
- **What it does:** OpenApoc's throw always stands the unit up and turns it step by step first.
  On: a throw order waits for the unit's current move or turn. Off: if the unit is busy and can
  afford the throw, its moves are dropped, it faces the target at once and stands up at once
  (`battleunit.cpp:5983-5994`).
- **Original:** the throw happens as soon as the order is processed and the time units (20 %),
  range and arc checks pass; facing snaps to the target and the stance is kept, so a kneeling unit
  throws from the kneel (TACP `0x3EF22`-`0x3F370`, `0x4F190`). "Off" is closer; neither keeps the
  kneel.
- **Fork default:** off. **Upstream default:** on.
- **Question:** in the original, does a kneeling soldier throw without standing up? (The code says
  yes.)

### GravliftLineOfFire (`OpenApoc.NewFeature.GravliftLineOfFire`)
- **What it does:** on: map parts that are both a floor and a gravlift never block fire or sight
  (`tileobject_battlemappart.cpp:108-118`). An upstream developer added it as a deliberate
  deviation: a unit can pass through the pad, so blocking shots seemed a wart.
- **Original:** the tile data gives gravlift floor pads an ordinary floor in both the line-of-fire
  and line-of-sight voxel maps, so they block like any floor. The original's trace code was not
  read; this rests on the data (confidence medium).
- **Fork default:** off. **Upstream default:** on.
- **Question:** can you shoot or see through a gravlift shaft in the original? Is blocking a bug
  worth fixing or part of the map design (lifts as cover)?

### AllowForceFiringParallel (`OpenApoc.NewFeature.AllowForceFiringParallel`)
- **What it does:** on: firing at an empty tile aims at the tile's centre at the shooter's muzzle
  height (parallel to the ground); Alt + click aims at the ground. Off: always the ground point
  (`battleview.cpp:2937-2944`, `battleunit.cpp:3526-3546`).
- **Original:** firing at a tile aims at the tile plus an aim offset from its map part: the
  feature's if the tile has one, else the ground's, which is the centre just above the floor
  (TACP order 0x0C, `0x3E73B`; map part record +0x37..+0x39, which OpenApoc's extractor reads as
  `unused01`). The shooter's height plays no part; there is no modifier key.
- **Fork default:** off. **Upstream default:** on.
- **Question:** none on the rule. Using the map parts' aim offsets is a separate gap.

### AutoReload and LoadSameAmmo (`OpenApoc.NewFeature.AutoReload`, `.LoadSameAmmo`)
- **What they do:** AutoReload on: empty weapons are reloaded for free from the unit's own clips at
  battle start and when a weapon empties (`battle.cpp:3004`, `aequipment.cpp:842`,
  `battleunit.cpp:3559-3590`). LoadSameAmmo on: only the ammunition type last loaded is used; off:
  that type first, then any compatible clip (`aequipment.cpp:291-327`).
- **Original:** `0x578E0` reloads for free from the unit's own clips, the last loaded type first,
  then any compatible clip; after the shot that empties the weapon, for every unit, in real time
  and turn based, and at battle start.
- **Fork default:** AutoReload on, LoadSameAmmo off. **Upstream default:** both on.
- **Question:** none.

### RunAndKneel (`OpenApoc.NewFeature.RunAndKneel`)
- **What it does:** on: the player's units start each battle running and in kneel mode
  (`battle.cpp:1553-1570`).
- **Original:** every unit, the player's included, starts standing, walking, cautious, on snap fire,
  with kneel off (TACP `0x14F60`, constants `0x15369`-`0x153B1`).
- **Fork default:** off. **Upstream default:** on.
- **Question:** none.

### AdvancedInventoryControls (`OpenApoc.NewFeature.AdvancedInventoryControls`)
- **What it does:** on: in the agent and vehicle equipment screens Ctrl + click on a loaded weapon
  takes out only its clip (unloading), and Shift + click sends an item straight to the ground or
  the base, or into the agent or vehicle (`aequipscreen.cpp:568-603, 1315-1345`,
  `vequipscreen.cpp:315-345`).
- **Original:** in the battle inventory every pick-up takes the whole item with its clip and no path
  takes a clip out; loading a different ammunition pushes the old rounds out as a clip. The base
  equipment screen (city program) was not read (confidence medium).
- **Fork default:** off. **Upstream default:** on.
- **Question:** can the original's base equipment screen unload a weapon? Should the quick moves
  (Shift + click), which change no rule, get their own option and stay on?

### UFODamageModel (`OpenApoc.NewFeature.UFODamageModel`)
- **What it does:** on: non-explosive hits deal 0-200 % of their power, as in X-COM: UFO Defense
  (`battleunit.cpp:1738`).
- **Original:** 50-150 % ([damage-spec.md](damage-spec.md)).
- **Fork default:** off. **Upstream default:** off.
- **Question:** none.

### StunHostileAction (mod, `OpenApoc.Mod.StunHostileAction`)
- **What it does:** on: knocking out a unit lowers its organisation's attitude to the attacker's
  (-20, or -3 if already hostile), with knock-on changes for allies and enemies
  (`battleunit.cpp:5033-5070`).
- **Original:** stun damage and the knock-out write no relation (TACP `0x5FEA0`, `0x5FC20`).
- **Fork default:** off. **Upstream default:** off.
- **Question:** none.

### GravliftSounds (`OpenApoc.NewFeature.GravliftSounds`)
- **What it does:** on: a unit going straight up or down a lift plays its gravlift sound
  (`battleunit.cpp:3077-3085`).
- **Original:** GRAVLIFT has no play site ([music-spec.md](music-spec.md)).
- **Fork default:** off. **Upstream default:** on.
- **Question:** none; a sound only.

### DebugHotkeys (`OpenApoc.NewFeature.DebugHotkeys`)
- **What it does:** on: F1 in the battle and city views switches `debugHotkeyMode`, which turns
  on OpenApoc's developer hotkeys (killing, stunning, moving and teleporting units, revealing the
  map and others in `TileView`, `BattleTileView` and `BattleView`). Off: F1 does nothing there.
- **Original:** no debug mode or cheat keys.
- **Fork default:** off. **Upstream default:** none; F1 always switches the mode, so any player
  can reach the cheats.
- **Question:** none; a developer tool.
### InstantPrimingRealTime (`OpenApoc.NewFeature.InstantPrimingRealTime`)
- **What it does:** on: the real-time priming panel's delay slider goes down to "Activates now.",
  as OpenApoc always allowed; it still opens at a quarter second. Players use it to set off a
  carried explosive at once (a suicide charge) instead of setting the shortest delay and dropping
  it.
- **Original:** "Activates now." only in turn-based play; the real-time delay starts at a quarter
  second (TACP `0x591F0`, [briefings-and-front-end-spec.md](briefings-and-front-end-spec.md) 4).
- **Fork default:** off. **Upstream default:** no option, always allowed; FilmBoy84 asked on
  upstream #1811 (2026-12-24) to keep it in real time with the slider opening at the original's
  quarter second.
- **Question:** none; asked and answered upstream.

### PanicDropsItems (`OpenApoc.NewFeature.PanicDropsItems`)
- **What it does:** on: a unit that panics or freezes drops what it holds half of the time
  (`BattleUnit` morale states, `battleunit.cpp`).
- **Original:** the morale states change what a unit does, not what it holds
  ([morale-spec.md](morale-spec.md)).
- **Fork default:** off (new in the morale work). **Upstream default:** no option, always done.
- **Question:** does any version of the original make panicking units drop their weapons? Players
  often remember it from the first X-COM game.

## City vehicles

### CrashingGroundVehicles (`OpenApoc.NewFeature.CrashingGroundVehicles`)
- **What it does:** a ground vehicle whose tile has no scenery left. On: it falls physically. Off:
  it is destroyed at once, with an explosion and "Vehicle destroyed" (`vehicle.cpp:441-454`).
- **Original:** the road step (UFO2P `0x33CF0` -> `0x34B90`, every tick) destroys a road vehicle
  whose tile is not a road tile: "Vehicle destroyed: name" (24.39), everyone aboard killed
  (`0x58040`), an explosion; no fall, no owner test. Most road tiles turn into nothing or a non-road
  tile when destroyed (78 of 85 in CITYMAP.DAT).
- **Fork default:** off, which is the original's rule: a road vehicle on a tile that is no longer
  a road (or empty) is destroyed (commit "City: A road vehicle off the road is destroyed",
  [city-rules-spec.md](city-rules-spec.md) 14). On, a vehicle over an empty tile falls instead.
  **Upstream default:** on.
- **Question:** none.

### CrashingDimensionGate (`OpenApoc.NewFeature.CrashingDimensionGate`)
- **What it does:** a craft that cannot cross a dimension gate reaching one. On: it crashes. Off: it
  waits on the gate, as in the original (commit "City: A craft that cannot pass a gate waits on
  it", [city-rules-spec.md](city-rules-spec.md) 11; before, it moved to a random point within 2
  tiles).
- **Original:** the player can order a craft onto a gate (UFO2P `0x4C740`, `0x4B1B0` case 4). At the
  gate (`0x3AC90`, test `0x3AD45`) a craft that cannot pass simply stays on the gate tile: no crash,
  no damage, no message.
- **Fork default:** off (= original). **Upstream default:** on.
- **Question:** none.

### CrashingOutOfFuel (`OpenApoc.NewFeature.CrashingOutOfFuel`)
- **What it does:** an X-COM craft whose fuel reaches zero (the fork burns fuel for X-COM only). On:
  ground vehicles crash, flyers fall. Off: an explosion, "Vehicle out of fuel", the vehicle is
  removed and each agent aboard is reported killed, as in the original (commit "City: Out of fuel,
  an explosion and the crew reported killed", [city-rules-spec.md](city-rules-spec.md) 1).
- **Original:** UFO2P `0x62780`: an explosion, "Vehicle out of fuel: name" (24.30), the vehicle is
  removed (`0x58040`) and every agent aboard is killed with "Unit killed: name" (24.47, via
  `0x58190` -> `0x7AED0`); road and air craft alike. Nothing lands.
- **Fork default:** off (= original). **Upstream default:** on.
- **Question:** none.

### ArmoredRoads and InvulnerableRoads (`OpenApoc.NewFeature.ArmoredRoads`, `OpenApoc.Mod.InvulnerableRoads`)
- **What they do:** ArmoredRoads takes 20 off every hit on a road tile; the InvulnerableRoads mod
  makes roads take no damage (`scenery.cpp:1225-1235`).
- **Original:** tile damage (UFO2P `0x5B840`) treats every tile alike: damage / 2 + random(damage),
  destroyed when it reaches the constitution, unless that is 255; falling debris (`0x80030`) has no
  road exception either. Most road tiles have constitution 15 (75 of 85), none 255.
- **Fork default:** both off. **Upstream default:** ArmoredRoads on, InvulnerableRoads off.
- **Question:** were roads meant to be this fragile? (With armour 20, a road of constitution 15 is
  nearly immune to light weapons.)

### ATVUFOMission (`OpenApoc.NewFeature.ATVUFOMission`)
- **What it does:** lets all-terrain (ATV) ground vehicles start a UFO crash-site recovery
  (`vehiclemission.cpp:3178-3191`). Fork only.
- **Original:** the crash-site battle starts only for an X-COM flyer carrying agents that has an
  order on a landed wreck (UFO2P `0x3B4A0`-`0x3B575`, flyer test `0x3B51A`). No original vehicle is
  an ATV, so with the original's data the option does nothing either way.
- **Fork default:** off. **Upstream default:** no such option.
- **Question:** none; only matters for mods with ATV types.

### AllowAttackingOwnedVehicles (`OpenApoc.NewFeature.AllowAttackingOwnedVehicles`)
- **What it does:** with an attack-vehicle order given with Ctrl on an X-COM craft: on, the selected
  craft attack it; off, they follow it (`cityview.cpp:1045-1105`).
- **Original:** the attack order accepts any vehicle, but the targeting (UFO2P `0x5899A`-`0x58A31`)
  fires only at a vehicle of another owner that is hostile, or any other owner's in Standard or
  Aggressive mode; an order on your own craft just follows it.
- **Fork default:** off. **Upstream default:** on.
- **Side finding:** OpenApoc attacks an ordered non-hostile vehicle in every attack mode; the
  original does not in Evasive or Defensive mode.
- **Question:** none.

### AlternateVehicleShieldSound (`OpenApoc.NewFeature.AlternateVehicleShieldSound`)
- **What it does:** on: a hit on a vehicle's shield plays SHLDHIT1 instead of the impact sound
  (`vehicle.cpp:2615-2622`).
- **Original:** no call plays SHLDHIT1 (sound 0x2F); every projectile impact plays EXPLOSN1 (0x2C),
  shield or not (UFO2P `0x54990`). Confidence medium (a negative result).
- **Fork default:** off. **Upstream default:** on.
- **Gap left:** OpenApoc plays EXPLOSN2 for guided weapons; the original EXPLOSN1 for all.
- **Question:** none; a sound only.

### OpenApocCityControls (`OpenApoc.NewFeature.OpenApocCityControls`)
- **What it does:** on: OpenApoc's control scheme: Shift / Alt + Shift click gives move and attack
  orders without the order buttons, Alt opens Ufopaedia pages, a left click on your own base opens
  the base screen (right click the building screen), clicks on projectiles in manual control; the
  right button no longer centres the view, and M opens the message log instead of manual control
  (`cityview.cpp:209-470, 1835, 1854`, `vanillaControls`). Off: the original's scheme, where a left
  click on any building opens the building screen and orders come from the order modes.
- **Original:** a click on any building, your bases included, opens the building screen (UFO2P
  `0x4B1B0` cases 0 and 1, `0x71AF0`); orders come only from the order modes.
- **Fork default:** off: it replaces the original's controls rather than adding to them.
  **Upstream default:** on.
- **Question:** should the fork keep the original's controls and offer OpenApoc's as a choice, as
  now, or are OpenApoc's shortcuts worth having on top of the original's clicks?

### ScrambleOnUnintentionalHit (`OpenApoc.NewFeature.ScrambleOnUnintentionalHit`)
- **What it does:** on: any hit on a building, not only a deliberate one, makes the owner react
  (`scenery.cpp:1185-1200`, `Building::underAttack`).
- **Original:** defenders are launched (UFO2P `0x5C520`, at `0x5619B`) only for a deliberate attack by
  a hostile attacker in the human city, together with the "Building under attack" message, which
  sets a cooldown of 1080 ticks; an accidental hit only changes the relation
  ([organisations-spec.md](organisations-spec.md) 4).
- **Fork default:** off. **Upstream default:** off.
- **Gap left:** OpenApoc launches defenders on every deliberate hit; only its message has a cooldown.
- **Question:** none.

### CollapseRaidedBuilding (`OpenApoc.NewFeature.CollapseRaidedBuilding`)
- **What it does:** on: a won raid collapses the building (`battle.cpp:3892`).
- **Original:** after a building battle or raid in the human city the owner only pays 50 x D and its
  attitude changes by D (UFO2P `0xB3FA0`); buildings are cleared only after a won battle in the
  alien dimension (`0xB4A50`, called at `0xB3FFD`).
- **Fork default:** off. **Upstream default:** off.
- **Question:** none.

### RaidHostileAction (mod, `OpenApoc.Mod.RaidHostileAction`)
- **What it does:** on: starting a raid sets the owner's attitude to X-COM to -100
  (`buildingscreen.cpp`). Off, before 2026-12-24: no change at the start.
- **Original:** the Raid button (UFO2P `0x717E1`, battle kind 3 for an organisation's building in
  the human city, `0x718B8`-`0x718DA`) and the battle set-up (`0xACDC0`) drop the owner's attitude to
  X-COM to -60 if it was higher, without ripple. Neither setting did that.
- **Fork default:** off, which now applies the original's -60 (`Organisation::raidedByPlayer`).
  **Upstream default:** off (no change).
- **Question:** none.

### AllowManualCityTeleporters (`OpenApoc.NewFeature.AllowManualCityTeleporters`)
- **What it does:** on: soldiers ordered with Ctrl who carry a teleporter, and craft fitted with one,
  teleport to their destination in the city (`cityview.cpp:588, 614`).
- **Original:** agents travel only through the tubes or by taxi (UFO2P `0x32DD0`, `0x30540`,
  `0x7A890`); no item check, and the teleport sound is never played in the city. Craft teleport
  only by the AI's emergency jump (`0x3C620`), never on an order.
- **Fork default:** off. **Upstream default:** on.
- **Question:** none.

### AllowSoldierTaxiUse (`OpenApoc.NewFeature.AllowSoldierTaxiUse`)
- **What it does:** on: a soldier sent somewhere from the city view or an alert waits for a
  Transtellar taxi at once instead of walking (`alertscreen.cpp:108`, `cityview.cpp:631`). Off:
  soldiers walk like everyone else and take a taxi only when no tube leads there. There is no time
  limit on the wait (OpenApoc's 3-hour `PICKUP_TIMEOUT` is never acted on).
- **Original:** everyone walks the tubes first; a Transtellar taxi, one per person (an Autotaxi, an
  Airtaxi for rank 6), only when there is no route, refused when Transtellar is hostile either way
  ([city-rules-spec.md](city-rules-spec.md) 10, [vanilla-audit/city.md](vanilla-audit/city.md)
  C1-C3; the fallback is now in the fork for everyone).
- **Fork default:** off (= original). **Upstream default:** on.
- **Question:** none.

### CrewQuartersCollapseKills (`OpenApoc.NewFeature.CrewQuartersCollapseKills`)
- **What it does:** on: every agent in a building dies when the building's crew-quarters tile is
  destroyed (`Building::buildingPartChange`). Off: nobody is killed.
- **Original:** damage to a building kills nobody; losing a base below 10% intact rehomes its craft
  and people, who stay where they are ([city-rules-spec.md](city-rules-spec.md) 3).
- **Fork default:** off. **Upstream default:** always on (no option).
- **Question:** none (an OpenApoc invention, no trace in UFO2P).

## Purchases, transfers and loot

How the original moves goods (UFO2P): a purchase is carried by an **Airtrans of the seller**,
created in the seller's building nearest the base (factories first), flown to the base and deleted
on arrival; bought vehicles fly or drive themselves. A transfer is carried by a new **Transtellar
Airtrans** created at the source base. When a carrier cannot be made or routed, the money is refunded
with "Industrial Action" (or "Vehicle Licensing Problem" for vehicles). X-COM craft never carry
purchases or transfers; they carry only battle loot. (`0x8FC30`, `0x911E0`, `0x915E0`, `0x91450`,
`0xA1990`, `0xA28C0`, `0x5F5E0`, `0x91A00`.)

### FerryChecksRelationshipWhenBuying (`OpenApoc.NewFeature.FerryChecksRelationshipWhenBuying`)
- **What it does:** on: purchases need a transport company (Transtellar) not hostile to the seller
  or to X-COM; otherwise the buy screen refuses (or asks "Proceed?" with AllowManualCargoFerry), and
  ferries refuse to load bought goods (`organisation.cpp:98`, `building.cpp:255, 457, 579`,
  `vehicle.cpp:1638`). Off: purchases skip the check; transfers and loot are always checked.
- **Original:** Transtellar takes no part in purchases. The only relation test is the seller's
  attitude to X-COM when the quantity is raised: "Order canceled by the hostile manufacturer."
  (22.70, `0x8ECA0`), which OpenApoc has whatever the option. Transfers on the equipment and alien
  tabs are refused while Transtellar is hostile (25.27).
- **Fork default:** off. **Upstream default:** on.
- **Gap left:** OpenApoc still carries purchases on Transtellar's vehicles, not the seller's.
- **Question:** none.

### AllowManualCargoFerry (`OpenApoc.NewFeature.AllowManualCargoFerry`)
- **What it does:** on: X-COM craft in a building load X-COM-bound cargo there and pick up agents
  waiting for transport; the buy/sell and transfer screens offer "Proceed?" when no ferry will come
  (`building.cpp:690, 723`, `buyandsellscreen.cpp:256, 364`, `transferscreen.cpp:426`).
- **Original:** no code path or button lets X-COM craft carry purchases or transfers. The only cargo
  choice is "Keep on board" for aliens brought to a base without containment. Strings 19.4/19.5/
  20.4/20.5 ("No Transports available", "There are no transport crafts available to deliver all
  of your new stock.") have no use site: likely left over from a cut design.
- **Fork default:** off. **Upstream default:** on.
- **Question:** has anyone seen "There are no transport crafts available to deliver all of your new
  stock." in the original? Can non-soldier staff board an X-COM craft there (not checked)?

### CallExistingFerry (`OpenApoc.NewFeature.CallExistingFerry`)
- **What it does:** on: the goods wait in the source building and an idle Transtellar ferry
  anywhere in the city is sent to fetch them (two flights); with none idle the screens warn "No free
  transport ... Proceed?". Off: an Airtrans is created at once in the source building
  (`building.cpp:213`, `organisation.cpp:119`, `buyandsellscreen.cpp:329`, `transferscreen.cpp:391`).
- **Original:** a new carrier is created at the source every time (reused only while loading the
  same order) and deleted on arrival; a delivery is never refused for lack of a free transport.
- **Fork default:** off. **Upstream default:** on.
- **Gap left:** the carrier's owner (seller, not Transtellar), the seller's building (nearest the
  base, factories first, not random), and whether OpenApoc's ferry disappears after delivery.
- **Question:** none.

### StoreDroppedEquipment (`OpenApoc.NewFeature.StoreDroppedEquipment`)
- **What it does:** on: equipment an agent leaves on the floor of the equipment screen away from a
  base is shipped as cargo to a base (the vehicle's, the current one, or the agent's home base)
  instead of being lost; both settings first warn that it will be lost (`aequipscreen.cpp:1712-1826`).
- **Original:** the same warning ("You will lose any equipment left on the floor...", 37.400); on
  Yes the floor is emptied and the items are gone.
- **Fork default:** off. **Upstream default:** on.
- **Question:** none.

### EnforceCargoLimits (`OpenApoc.NewFeature.EnforceCargoLimits`)
- **What it does:** on: after a battle, loot that does not fit into the craft's cargo and bio space
  is meant to be left behind; the "leave behind" window is a stub and every remainder still goes
  onto the first craft (`battle.cpp:3509, 3652, 3711, 3770`, `vehicle.cpp:1662`,
  `vehiclesheet.cpp:118`).
- **Original:** no space limit: each kind of loot goes, all of it, onto the first X-COM craft at the
  site that has a cargo module (items) or a bio-transport module (aliens) fitted; with no such craft
  it is lost without a message (UFO2P `0xB2E80`-`0xB42FC`). The briefing says so for aliens ("A
  Bio-Transport module must be at the investigation site ..."). Only alien containment is checked
  when unloading at the base; stores can overfill.
- **Fork default:** off. **Upstream default:** off.
- **Gap left:** OpenApoc does not require the modules (loot is never lost for want of one).
- **Question:** none.

### AllowNearbyVehicleLootPickup (`OpenApoc.NewFeature.AllowNearbyVehicleLootPickup`)
- **What it does:** on: after a battle, every X-COM craft at the site may take loot, not only the
  mission's craft (`battle.cpp:4312`).
- **Original:** for a building battle every X-COM craft parked in the building takes loot (as "on",
  except that OpenApoc tries the mission craft first); for a UFO crash only the craft that landed
  (UFO2P `0x244088`), as "off".
- **Fork default:** on (closer for the more common building battles). **Upstream default:** on.
- **Gap left:** the UFO crash-site case.
- **Question:** none.

### AllowBuildingLootDeposit (`OpenApoc.NewFeature.AllowBuildingLootDeposit`)
- **What it does:** meant to leave loot that no craft can carry in the building for later. Its code
  runs only when no loot is left over, so it currently does nothing (`battle.cpp:3559-3592`).
- **Original:** loot with no carrier is lost.
- **Fork default:** off (fixing the dead code would make "on" differ from the original).
  **Upstream default:** on.
- **Question:** none.

### MarketOnRight (`OpenApoc.NewFeature.MarketOnRight`)
- **What it does:** on: the buy/sell screen shows the market's stock on the right
  (`buyandsellscreen.cpp:76`, `transactioncontrol.cpp:715`).
- **Original:** market stock on the left, the base's on the right (worked out from the purchase
  code; confidence medium).
- **Fork default:** off (it replaces the original's layout). **Upstream default:** on.
- **Question:** none.

## Saves

### Autosave (`OpenApoc.NewFeature.Autosave`)
- **What it does:** on: the game saves itself to the "Autosave" slot, which the load list shows
  with the other saves (`SaveManager::autosave`, `savemanager.cpp`):
  - at the start of each game day in the city, in the first city step of the new day
    (`CityView::update`). Not on a night the city switches dimension at midnight: a save made
    just before the switch would load without it. A day that ends during a battle saves in the
    second city step after the battle, once the battle's results are in;
  - at the start of each battle, once the pre-start screen's OK has placed the units
    (`battleprestart.cpp`). Loading it starts the battle again from the beginning. A save in the
    city just before the battle was not used: the event that started the battle (a base
    defence, for one) is already gone in it, so loading it would skip the battle.
  There is one slot; each autosave replaces the last. No quicksave or quickload key was added.
- **Original:** no autosave. The city program keeps an unused routine that names the save
  "Debug Autosave" (UFO2P `0xA5F20`); nothing calls it.
- **Fork default:** off. **Upstream default:** no such option.
- **Question:** none.

## City extras that became options

Always on upstream (no option); the city work made each an option, off by default.

### Nightly building repair (`OpenApoc.NewFeature.NightlySceneryRepair`)
- **What it does:** `City::dailyLoop` -> `City::repairScenery` (`city.cpp:308-320, 496-680`), human
  city only, every night:
  - every damaged (not destroyed) tile is restored, its owner (the building's owner, the Government
    for roads and common property) paying the tile's value if it can;
  - destroyed tiles are rebuilt, lowest first (a tile needs its support), by "construction
    vehicles" (any vehicle whose name contains "Construction"), at most `MaxTileRepair` (5) tiles a
    vehicle a night, the owner paying the value x `SceneryRepairCostFactor` (10). Each owner's own
    vehicles serve its buildings first, then vehicles of organisations friendly to it (above 24);
  - it writes both settings into the settings file every night.
- **Original:** the city is never repaired: damage, destroyed buildings and their lost economy are
  permanent ([vanilla-audit/city.md](vanilla-audit/city.md) B1; a negative result, confidence
  medium).
- **Fork default:** off. **Upstream default:** always on.
- **Question:** did anyone see a destroyed building come back in the original? Without repair,
  organisation wars leave the city in ruins over a long campaign: is that the intended feel?

### Rescue craft towing wrecks (`OpenApoc.NewFeature.RescueWreckTowing`)
- **What it does:** craft of the types the extractor marks as rescue-capable (Annihilator,
  Valkyrie, Retaliator, Hawk, Rescue Transport, Construction Vehicle) recover crashed non-UFO
  vehicles. Idle organisation rescue craft are sent automatically to their own wrecks, then their
  allies' (`organisation.cpp:455-523`); X-COM's can be ordered to (`cityview.cpp:1075-1087`). The
  rescuer carries the wreck to the wreck's home building, where it is repaired; each fitted item
  not in use has a 10 % chance of being scrapped for 25 % of its price (`vehicle.cpp:1471-1545`).
- **Original:** not found. A downed craft glides to the nearest ground spot and stays a wreck for
  about 12-29 minutes ([vanilla-audit/city.md](vanilla-audit/city.md) B6, B7, B17).
- **Fork default:** off. **Upstream default:** always on.
- **Question:** does any version of the original recover crashed non-alien craft?

### Weapon on/off toggle (`OpenApoc.NewFeature.VehicleWeaponToggle`)
- **What it does:** in the city view the player switches each weapon of a selected X-COM craft off
  and on (`cityview.cpp:1150-1170`, `VEquipment::disabled`); a switched-off weapon never fires
  (`VEquipment::canFire`). With the option off the switches are hidden and every weapon fires.
- **Original:** each weapon has a switch (+0x126) that is always on; nothing changes it
  ([vehicle-ai-spec.md](vehicle-ai-spec.md) 2, [vanilla-audit/city.md](vanilla-audit/city.md) A 2.8).
- **Fork default:** off. **Upstream default:** always on.
- **Question:** is this an unfinished feature of the original (the switch exists) or only
  OpenApoc's?

## Raised in upstream review (2026-12-24)

Upstream's reviewer (FilmBoy84) would like OpenApoc to go beyond the original in a few places.
The fork follows the original in each; they are listed here so the choice is visible, and each
could become an option, off by default in the fork, if upstream takes it:

- **Sounds** (upstream #1809, [music-spec.md](music-spec.md)): a death sound for the Multiworm
  (the original's is silent, Hyperworm release included); both walk sounds of the aliens whose
  table lists two, alternated on the original's step timing (the original reads only the first);
  PSIMORPH.RAW when a Psimorph attacks (the original never plays it). BUTTON1, which neither
  original program plays, stays extracted for mods.
- **Dimension gates** (upstream #1795): mod settings for how often and how far gates move (the
  final release moves them at each incursion, every one to three days at random; the
  pre-releases moved them by a timer).
- **Front end** (upstream #1807): the main menu names OpenApoc in its version line, so the
  original's picture is never shown without the program's name (done on the fork too).
- **Police and city traffic** (upstream #1803): whether the original's vehicle purchase and police
  replacement rules keep the city's traffic up over a long campaign; checked on the fork with a
  half-year simulation (see the reply on #1803).

## Kept on: help for the player, no rule change

| Option | Default | Original | Why it stays |
|---|---|---|---|
| DisplayUnitPaths | on | not settled (the original has a waypoint order; whether it draws a path was not checked) | shows the planned path; changes no rule |
| AdditionalUnitIcons | on | no such icons; a "Unit critically wounded" message instead | extra information on the portraits |
| BattlescapeVertScroll | on | no mouse wheel (a DOS program) | an extra input; the original's controls still work |
| EnableAgentTemplates | on | no saved loadouts | saves clicks when equipping; changes nothing in play |
| ShowCurrentDimensionVehicles | on | probably the same (each dimension is shown on its own) | display |
| ShowNonXCOMVehiclesPrefix | on | no "* " mark on other owners' vehicles | tells the player's craft from others in lists |
| formatAsCurrency | on | plain numbers, no separators | readability |
| DebugCommandsVisible | on | none | shows the debug menu only when F1 is pressed; a developer tool |

Question for everyone: should these helpers stay on in a fork that plays like the original?

## Not about play

Off by default and left off: `NoScrollSounds`, `SkipTurboMovement` (speed), `IsoOnlyFollow`,
`LeftClickIconEquip`, `SingleSquadSelect` (the last three are controls, not checked against the
original). `SeedRng` (on) seeds the random generator from the clock at a new game; tests switch it
off.

`Framework.FrameInterpolation` (on since 2026-12-26, by the project's choice; off before): the
game updates 60 times a second whatever the frame rate,
and draws between updates (the camera and everything that moves) at the display's refresh rate,
so motion is smooth at 120 Hz and above with the same art. `Framework.TargetFPS` then caps
drawing only; its default, 0, means automatic: the window display's refresh rate, or vsync alone
with `Framework.SwapInterval=1`. Without the option, 0 means 60 and any other value is the game
speed, as before. With mirrored displays SDL can report the slower display's rate (on this Mac,
60 Hz while the screen runs at 120): `SwapInterval=1` then follows the real one. The original runs
its own fixed rate ([frame-interpolation-plan.md](frame-interpolation-plan.md)). It is on by
default, with `Framework.SwapInterval=1` (vsync, also the default since 2026-12-26), because a
timer at 60 frames a second next to a display refreshing on its own clock shows frames for one
or three refreshes instead of two, depending on how the two line up when the game starts: a
stutter while scrolling, seen on this Mac. With interpolation and vsync, frames follow the
display's real refreshes and the game still updates 60 times a second. Vsync alone, without
interpolation, would tie the game's speed to the display's rate, which SDL can misreport.

Display options of the `SDL_GPU` renderer, all off by default (the original draws a fixed 640x480
screen; [renderers.md](renderers.md), "Scaling"): `Framework.Screen.ScaleFilter` (`linear`, the
default, as before; `nearest`; `sharp`, whole pixels blended only where two meet; `scanlines`;
`crt`; `scale2x`), `Framework.Screen.IntegerScale` (whole-number scaling with black bars) and
`Framework.Screen.HighDPI` (the display's full pixel density). The window can also be resized,
and full screen and the scale change while the game runs; all of these are on the Display page
of More Options.

The More Options screen (OpenApoc's own; since 2026-12-26) has five pages chosen by tabs:
Display, Interface (screens, sounds and controls that leave the rules alone), Cityscape and
Battlescape (rules, under headings), and Debug. Each option has a short name; the line at the
bottom gives its full description while the mouse is over it. Choices of one value (screen
mode, scale, filter) are rows of buttons of which one is pressed in. Nothing is saved until the
screen closes; **Reset page** sets the page shown back to its defaults. The original's own Options
screen is unchanged.

The Cheats screen (OpenApoc's own, from the Options screen) is laid out the same way: settings
on the left (Combat: damage dealt and taken, aliens in battles, infinite ammo; Agents: stat
growth in training), kept in the settings file; actions on the right (Funds, Research,
Relations, Time), which change the game at once; a description line; and **Reset settings**,
which puts the settings back to 100% and infinite ammo off.

Zoom (OpenApoc extra; the original has none): in the city and in battle, `+` and `-` (or `=`
and the keypad's), or the mouse wheel, draw the map at 0.5x, 0.75x, 1x, 1.5x, 2x or 3x; the
screens over it keep their size. In battle the wheel changes the level while
`OpenApoc.NewFeature.BattlescapeVertScroll` is on (its default), so there Ctrl and the wheel
zoom. The wheel zooms round the point under the mouse, a step at most every 0.15 s (a trackpad
swipe sends many scroll steps), and the keys round the screen's centre. A game starts at 1x, as the
original; later city views and battles of the same game keep the last zoom (not saved). Edge scrolling stops when the mouse leaves the
window or the window loses focus.
