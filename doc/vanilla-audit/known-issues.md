# Known issues: what the OpenApoc project already knows is missing or different

Area: cross-check for the other agents. Sources: the open upstream issues of OpenApoc/OpenApoc
(273 open, read 2026-12-24; 250 most recent closed skimmed), the open upstream PRs (54), the
upstream commits not on the fork (`git log master..upstream/master`, 46 commits), the roadmap
issues #263/#264/#265/#941, FIXME/TODO/"not implemented" comments in the fork (game/, forms/,
tools/extractors/, framework/: 272 hits, grouped below), the fork's NewFeature option defaults, and
the fork's doc/ specs, plans and `git log -300` to cross off what the fork already fixed.

Fork state checked: master @ 400d4878. Upstream @ f2c6c5e7
(2026-12-23). No RE workspace used; "original" claims below come from the issue text, the upstream
PR text, or the fork's own specs, as marked in the confidence column.

Closed issues: of the last 250, only one was closed "not planned" (#1667, modding rework), so
nothing missing hides there.

## 1. Table

Columns: still open on the fork = yes / no (fixed in commit) / unknown (not checked in code).
Impact on play: H / M / L. Confidence: about the gap being real on the fork and being a real
difference from the original.

### 1a. Still open on the fork, and worth another agent's attention

| # | Item | Area | Source | Still open on the fork? | Impact | Confidence |
|---|---|---|---|---|---|---|
| 1 | Damage to city score counts every destroyed tile in the human city, whoever destroyed it (organisations' fights, UFO-vs-org) | City score | #776; `game/state/city/scenery.cpp:1333`, `:1414` | **yes**; documented but still wrong: game-sequence-spec.md 5.3 says category 6 changes only when X-COM or aliens damage a building, yet says "categories 0-6 match" | H (weekly score drives funding) | high (code), medium (original rule from fork spec) |
| 2 | Organisations' vehicles burn fuel and, with CrashingOutOfFuel on by default, fall or crash when empty; the original burns fuel for X-COM craft only | City vehicles | upstream 795eb522 (#1782), not on fork; `game/state/city/vehicle.cpp:2220-2265` | **yes** | M-H (police, taxis, illegal flyers drop out of the sky over time) | high (code), medium-high (spec 0x62780 says X-COM craft) |
| 3 | UFO production goes on after the Organic Factory is destroyed | Alien campaign | #1717, upstream #1730 (48e25160) not on fork; `game/state/gamestate.cpp:2110` | **yes** (no factory check) | H if the original stops it | low: the fork's first-infestation-spec 2 has a weekly table only; 0x6EDD0 (production) and 0xF3C78 (set after a function-7 win) not analysed |
| 4 | Alien-dimension battles end when the aliens are dead; objective features/units are not required | Battle end | #1065, #1737, #1720; open PR #1756; `game/state/battle/battle.cpp:2452` (`checkMissionEnd` never reads `buildingDisabled`) | no: **fixed** (battle-end-spec.md 4) | H (alien buildings fall without their objectives) | high (code); medium-high (original per #1781, TACP 0x25310) |
| 5 | Objective feature lists differ from the original for 4 alien buildings (Megapod Chamber, Organic Factory, Maintenance Factory, Dimension Gate Generator) | Extractor | open PR #1781 (TACP table 0x281FA8 read by 0x25310); `tools/extractors/extractors.cpp:121-131` | no: **fixed**, lists read from TACP (battle-end-spec.md 4) | M (matters once #4 is fixed) | medium (PR author's RE, not re-checked) |
| 6 | Worn armour is never restored after a battle; only re-buying/stowing it resets it (new item gets the type value) | Base / battle aftermath | #717; `game/state/shared/agent.cpp:711` only place armour is set; no repair step | no: **fixed**, the original keeps no wear (battle-end-spec.md 6) | H (armour degrades for the rest of the campaign) | high (code), not checked in the original |
| 7 | Armour is dropped to the floor when a unit is stunned (not only on death) | Battle | #739; `game/state/battle/battleunit.cpp:4723-4732` (`dropDown`) | no: **fixed**; the original drops only a primed item in hand on a stun, all but armour on death (battle-end-spec.md 7) | M | high (code), original not checked |
| 8 | Brainsucker pods dropped by a dead carrier never hatch: only launcher-fired pods are primed | Battle | #1746, #1328 (PR #1757 hatch tile); `game/state/shared/aequipment.cpp:761` | **yes** | M | high (code); issue cites a TACP per-tick scan without priming (medium) |
| 9 | Alien-dimension reinforcements: 4 random units every interval, "proper algorithm" missing | Battle | `game/state/battle/battle.cpp:2642` FIXME; briefings-and-front-end-spec side finding (timer 0x24409C, per-function values) | no: **fixed** (battle-end-spec.md 8) | M | high (code), spawn rule of the original unknown |
| 10 | No alien-containment overflow prompt; containment can exceed 100 % | Base | #369, #1203; `battle.cpp:3510` ("Implement feature: Enforce containment limits") | **yes** | M | medium (original per issue) |
| 11 | Cargo limits after battle not enforced (EnforceCargoLimits defaults off, and its battle half is a stub) | Battle aftermath | #1461, #1785; `battle.cpp:3508-3516`; `framework/options.cpp` default false | **yes** | M | **Audit wrong** (settled 2026-12-24): the original has no cargo-space limit for loot either; it needs a cargo or bio-transport module on a craft at the site (section 3, gaps found) |
| 12 | Infiltration graph: straight lines, organisations appear only when their button is pressed and only with data; the original draws curves from game start with its own update interval | City screens | #1211, #1537, #263.2; `game/ui/city/infiltrationscreen.cpp:49` "TODO: Make curved lines" | **yes**; no fork spec covers this screen | M (main feedback on the alien threat) | high (code), medium (original per issue screenshots) |
| 13 | X-COM base turrets: no plasma turret (laser stands in), disruptor uses Devastator damage | Base defence | #750; `data/common_patch/gamestate/agent_equipment.xml:83`, `:149` | **yes** | L-M | medium |
| 14 | "Vanilla mode" option not implemented; many NewFeature options that change rules are on by default (see section 3) | Options | `game/ui/general/moreoptions.cpp:74`; `framework/options.cpp:338-420` | **Fixed** (section 3) | M-H in sum | high (defaults), medium (each one's difference) |
| 15 | Alien-dimension gates not linked to the human city's, re-placed at each load/switch | Alien dimension | #264.7; the city.cpp FIXME was stale (the alien city's gates are its fixed `initial_portals`) and is removed | **yes** | L-M | medium |
| 16 | Hidden alien "mushrooms" outside alien buildings that preview next week's UFOs | Alien dimension | #264.13; no code found ("mushroom", growth visuals) | likely yes | L | low (feature claimed by the roadmap only) |
| 17 | Large UFO bombing attack the day after X-COM first enters the alien dimension | Alien campaign | #263.27 | unknown (no fork spec mentions it) | H if real | low (roadmap claim; not in the fork's specs) |
| 18 | Map generator: building battles now use the original's size (5f642cea), but sector placement is OpenApoc's; other map kinds still use OpenApoc's size steps | Battle maps | #630, #1572, #1349, #1346, #1111, #634; `game/state/rules/battle/battlemap.cpp:712-746`; README "Not fixed yet" | partly (size fixed; placement **fixed** 2026-12-24, maps-agents-ufopaedia.md, battle-maps-spec.md) | M | high |
| 19 | Fire and smoke spread chance and blocking are made up | Battle hazards | `game/state/battle/battlehazard.h:10` (HAZARD_SPREAD_CHANCE 10), `battlehazard.cpp:194`; #1344 (fire on alien ship maps harmless) | **yes** | M | high (code says made up) |
| 20 | No falling damage to units; falling-object damage value unverified | Battle | `battleunit.cpp:2982` ("Deal fall damage"), `battlemappart.cpp:1233` | no: **fixed** (fall damage, `BattleUnit::getFallDamage`, battle-rules-spec.md 8) | L-M | high |
| 21 | Last enemies mind-controlled do not end the mission | Battle end | #1736 | no: **fixed** (battle-end-spec.md 7) | L-M | medium |
| 22 | Stunned last enemy can wake during the end countdown and cancel the win; countdown counted in frames | Battle end | #1772 (PR #1773), #1765 (PR #1767) | #1772 part **fixed** (battle-end-spec.md 7); #1765 countdown not in this lane | L-M | medium |
| 23 | Right-click on an item in the equip screens should open its Ufopaedia entry | UI | #1571; no Ufopaedia call in `game/ui/general/aequipscreen.cpp` | **yes** | L | high |
| 24 | Ufopaedia armour entries show no armour values/weight; building entries not implemented | Ufopaedia | #428; `game/ui/ufopaedia/ufopaediacategoryview.cpp:506`, `:530` | **yes** | L | high |
| 25 | Vehicle numbers come from one global counter per vehicle type (all owners), so a new X-COM Valkyrie can be "91" | City | #1404; `game/state/city/city.cpp:841` | **yes** (UFO2P `0x5D210`: X-COM per type, others one shared serial; unknown UFOs "UFO n"). **Fixed**: "City: Vehicle numbers and UFO names as in the original" (doc/city-rules-spec.md 14) | L | high |
| 26 | Agents in the field who cannot path to a building just report "unable to reach" (no walk to nearest building) | City agents | `game/state/city/agentmission.cpp:423`; #1195 (taxi) | **yes** | L-M | high (code) |
| 27 | Player agents auto-fire on chrysalises and eggs; target choice for automatic fire is OpenApoc's | Battle | #777, #778; README "Engine's automatic fire target choice (0x614C0)" | yes (documented in battle-ai-plan Phase 3) | M | medium |
| 28 | Panic/berserk still OpenApoc's; guards never panic-fire or re-arm from the floor | Battle AI | #611, #359; README "Morale" | yes (documented) | M | medium |
| 29 | Speed 1 in the original may be half the update rate ("POSSIBLE FIXME"); tick-rate assumptions not unified everywhere | Timing | `game/ui/tileview/cityview.cpp:2089`; #997 (PR #1688), #685, #1324 | unknown | M | low |
| 30 | City vehicle weapons reload instantly | City vehicles | `game/state/city/vequipment.cpp:217` TODO | no: **fixed** (reload takes half to one and a half times the delay, README "Vehicle AI") | L | low |

### 1b. Reported upstream, not checked against the fork's code (bugs and claims to verify)

| # | Item | Area | Source | Still open on the fork? | Impact | Confidence |
|---|---|---|---|---|---|---|
| 31 | Shooting large units (Megaspawn, Psimorph) from the side almost always misses | Battle | #1713 | unknown | M | medium (well measured report) |
| 32 | Line of sight: rooms not revealed, UFO tiles visible without LOS, units vanish on the player's turn, dead units visible in hidden areas | Battle | #356, #1348, #497, #1345, #307, #398 | unknown | M | medium |
| 33 | Cannot shoot through some doorways, at units under stairs, at a Brainsucker on stairs, at turned Multiworms | Battle | #1403, #1448, #1353, #1705 | unknown | M | medium |
| 34 | UFO doors do not open/close automatically; some UFO and building grav lifts and teleporters broken | Battle maps | #1351, #633, #1696 (PR #1697), #1558 | unknown | M | medium |
| 35 | Hyperworms have unlimited reaction attacks | Battle | #1324 | unknown | M | low |
| 36 | Right-click target: agents do not ready weapons or attack the marked target at once | Battle UI | #357, #1395 | unknown | M | medium |
| 37 | Holding the fire button on a forced target should keep firing (RT and TB) | Battle UI | #1058 (closed #1389 may cover part) | unknown | L-M | medium |
| 38 | New orders during "execute remaining orders" at end of turn | Battle UI | #1435; `game/ui/tileview/battleview.cpp:176` | unknown | L-M | medium |
| 39 | Manual fire on a tile with a stunned enemy should shoot down at it | Battle UI | #1332 | unknown | L | medium |
| 40 | Fire-mode buttons and "Do not fire": radio behaviour, not applied at once | Battle UI | #1213, #734 | unknown | L-M | medium |
| 41 | Brainsuckers jump higher in the original (3-4 levels) | Battle | #1384 | unknown | L | low |
| 42 | Ammunition: partial clips refilled at mission end, guns start half empty, MAC preloaded with random ammo, HE size and wall hits | Battle / base | #738, #519, #1216, #685, #1336, #767, #637 | unknown | L-M | medium |
| 43 | UFO damage and shields kept between alien-dimension visits | Alien dimension | #1317 | **yes** (UFO2P `0x70710` deletes the fleet on leaving, `0x6DE50` makes it new on entering). **Fixed**: "City: The alien fleet is back at full strength on each visit" (doc/city-rules-spec.md 11) | M | high |
| 44 | Craft entering the alien dimension should auto-route to the next building (first visit: Sleeping Chamber) | Alien dimension | #761 | **yes** (UFO2P `0x6EEF0`: the first researched, unwon alien building; the human city sends it home, which OpenApoc did). **Fixed**: "City: Craft arriving in the alien dimension fly to the next building" (doc/city-rules-spec.md 11) | M | high |
| 45 | Gate generator: opposite pillar disabled with its pair, lasers removed; alien building collapse incomplete | Alien dimension | #764, #765, #763, #264.11 | unknown | L | low |
| 46 | Battle message log names unit types (e.g. "Building Security") instead of the organisation | Battle UI | #1751 | unknown | L | medium |
| 47 | Civilian deaths and X-COM's mission rating; civilian hostility by relation | Battle score | #410 | unknown | M | low |
| 48 | Equipment lists sorted alphabetically, not by the original's category/clip/name | UI | #740 | unknown | L | medium |
| 49 | Agent names: not all of the original's names/variations generated | Agents | #751 | unknown | L | low |
| 50 | Destroyed buildings can launch vehicles; raid vehicle cap | City | #335, #999 (PR #1752) | unknown (fork's vehicle AI replaced building defence, 661202f8) | L-M | low |
| 51 | Flying vehicles keep their altitude until they re-enter a building | City | #300 | unknown | L | medium |
| 52 | Roofed landing pads: craft hover forever; taxis stuck | City | #1800 (PR #1801) | unknown | M | medium |
| 53 | Rebuilding destroyed city tiles from the owner's finances | City | #1141 | unknown (OpenApoc's construction-vehicle repair) | L-M | low (original rule not checked) |
| 54 | Ground vehicles: one lane, no two-way roads/overtaking; superhuman map isolated lower highway | City | #785 (PR #1693), #1750 | unknown | L | low |
| 55 | Agent assignment screen differs from the original (scrolling, drag) | UI | #1201 | yes (tracked in the user's OG discrepancy notes) | L | medium |
| 56 | Wounds should penalise movement and aim | Battle | #265.6 | unknown | M | low |

### 1c. Already fixed on the fork (upstream issues still open)

| Item | Source | Fixed on the fork in |
|---|---|---|
| Training far too fast, battle experience | #613, #263.1 | af037fa1, 3d3af60c |
| Organisation relations second value, swings, Transtellar | #1457, #263.7 | 2a4143b4 (also upstream #1685 merged) |
| Organisations buy/sell vehicles, negative income, raid size, illegal flyer frequency | #1000, #1053, #999, #1714, #264.15/17 | 119bc98d (original's events and purchases); #1714 not re-checked in play |
| Parking X-COM craft/agents in others' buildings affects relations | #1055 | not an original rule: organisations-spec 4 lists every relation cause and parking is not one |
| Recruits: human/hybrid/android proportions | #1076 | 119bc98d (organisations-spec 8) |
| End screens, victory/defeat, takeover screen, daily report | #264.5, #264.6, #264.25 | fd2cb721, 87de2f24, f2d04ee2, 4a7f8fdc |
| Dynamic / action music | #618, #264.21 | e9194594, b31b62e4 |
| Ambient alien sounds during the player's turn | #1703 | 05302d33, b31b62e4 (likely; cries follow the original's table) |
| Briefing texts | #549 | 3dd6ff41 |
| Base destroyed message | #1198 | 6517c0f6 |
| Aliens moving between buildings, crashed UFO aliens relocating | #697, #263.3, #265.10-11, #433 | 2273241e, 18f41b6c |
| Gates move (the original: at each incursion, not weekly) | #429, #264.8 | be7ae149 |
| Craft return time from the alien dimension | #753 | be7ae149 (the original's day model) |
| All-out attack after the Control Chamber | #263.26 | dda9f0a2 |
| Overspawn | #263.28 | d8f9f4d4 |
| Laser/plasma defence arrays shoot projectiles | #1088 | d74a5e3f |
| Organisation craft retreat when damaged | #264.18 | 0471b9ff |
| Battle AI (cover, grenades, target choice, explosive spam) | #265.1-5, #265.8, #1329, #340 | 0a117b5b and later (original's AI); morale still OpenApoc's |
| Alien building damage counted as city damage | #1589 | 239e6029 |
| Infiltration faster on harder difficulty | PR #1784 | on the fork through #1738 (`organisation.cpp:542`) |
| Unresearched alien vehicle equipment can be fitted | #1059 | `vequipscreen.cpp:341` checks research (fixed before the fork's history window) |
| Alien bombs/missiles named before research | #735 | `transactioncontrol.cpp:648` shows "Alien Artifact" (code check only) |
| Map size for building battles | #1572 (part) | 5f642cea |

## 2. Gaps in more detail

**1. Damage to city.** The original (fork spec game-sequence-spec.md 5.3) takes the tile's value off
category 6 only when X-COM or the aliens damage a building. OpenApoc subtracts it in
`Scenery::die` and `Scenery::collapse` for any destroyed tile outside `CITYMAP_ALIEN`, with no
check of who caused it, so organisation wars (frequent from week 4, #1714) lower X-COM's weekly
score and so the funding. The spec's OpenApoc paragraph claims categories 0-6 match, so this is a
documented-but-still-wrong item. Whether the original also counts roads and whether it counts
damage or destruction were not checked.

**2. Fuel.** `Vehicle::updateEachSecond` burns fuel for every owner. Only X-COM's low-fuel branch
sends a craft home; at zero every owner's vehicle falls or crashes (CrashingOutOfFuel, default on)
or dies. Upstream fixed this on 2026-12-22 (795eb522, "only the player's vehicles use fuel, as only
they are refuelled"); the fork never merged it. The fork's own spec (0x62780) also says X-COM
craft.

**3. UFO production after the Organic Factory.** Upstream stops growth once the factory is
destroyed (#1730, plus #1786 for the first week). The fork has neither; its weekly UFO growth
(`GameState::updateUfoGrowth`) has no building check. The fork's spec has a weekly production table
only and leaves 0xF3C78 (set after winning a function-7 building) and the production routine
0x6EDD0 unread, so whether the original stops production is open. This is the most valuable item
to settle in UFO2P.

Settled 2026-12-24: the original stops production for good when X-COM wins the **Control
Chamber**, not when the Organic Factory falls (doc/first-infestation-spec.md 2); upstream's rule
is not taken. **Fixed** on the fork: "City: Stop UFO production once the Control Chamber is won".

**4-5. Alien building objectives.** `Battle::checkMissionEnd` declares a win once no hostile
organisation has a conscious unit able to move; `buildingDisabled` only changes the end message.
PR #1756 gates the win on the objectives; PR #1781 corrects four objective lists from TACP
(table 0x281FA8, check 0x25310). Neither is on the fork.

**6-7. Armour.** Armour items keep their worn value forever; only a fresh item (from the base
store) gets the type's full value. With the fork's every-hit wear (damage-spec.md), a few battles
strip armour for good. Whether the original repairs armour between battles is not in
damage-spec.md. Separately, `dropDown` drops armour as well as hand items, for death and stun
alike.

**8. Pods.** `AEquipment::fire` primes a launched pod (proximity, one turn); a pod carried as ammo
and dropped is never primed, so it never hatches.

**9. Reinforcements.** `Battle::spawnReinforcements` spawns 4 random reinforcement types at
random spawner parts, every `reinforcementsInterval` (from map data). The original's timer per
building function is known (briefings spec, 0x24409C); its spawn count and choice are not.

**12. Infiltration graph.** No fork spec covers the infiltration screen (UFO2P); the TODO and the
issues say curves, initial content and update interval differ.

**14. Option defaults.** See section 3. **Fixed** (see section 3).

## 3. NewFeature options on by default that change rules (framework/options.cpp)

`moreoptions.cpp:74` has a "TODO: Implement vanilla mode" with a list that is never used. A new
install plays with these OpenApoc rules switched on (their own descriptions):

- Battle: InstantExplosionDamage (explosions damage instantly), PayloadExplosion (ammunition
  explodes when blown up), NoInstantThrows (throwing needs facing and pose), GravliftLineOfFire
  (gravlift floors do not block fire/sight), AllowForceFiringParallel, AutoReload and LoadSameAmmo,
  RunAndKneel (all units run and kneel by default), AdvancedInventoryControls (unloading clips,
  quick equip), DisplayUnitPaths, AdditionalUnitIcons.
- City: ArmoredRoads, CrashingGroundVehicles, CrashingDimensionGate, CrashingOutOfFuel,
  AllowNearbyVehicleLootPickup, AllowBuildingLootDeposit, ATVUFOMission, StoreDroppedEquipment,
  AllowManualCityTeleporters, AllowManualCargoFerry, CallExistingFerry, AllowSoldierTaxiUse,
  FerryChecksRelationshipWhenBuying, AllowAttackingOwnedVehicles, OpenApocCityControls (left click
  on own base opens the base screen, #1778), EnableAgentTemplates.
- Off by default: EnforceCargoLimits (gap 11), CollapseRaidedBuilding, ScrambleOnUnintentionalHit,
  StunHostileAction, RaidHostileAction, UFODamageModel.

Which of these differ from the original was not checked one by one. The ones most likely to change
play: InstantExplosionDamage, PayloadExplosion, GravliftLineOfFire, the three Crashing options,
ArmoredRoads, loot pick-up/deposit and EnforceCargoLimits off.

**Fixed** (b0a1cd0e "Options: rule-changing options default to the original"; b266b9d2 "Raids
drop the owner's attitude to -60, as in the original"; 48d2c54a "More Options: reset to defaults"). Every option was checked
against the GOG programs one by one; the results, the new defaults and the questions to ask are in
[../openapoc-extras.md](../openapoc-extras.md). 23 defaults changed (all from on to off); three stay
on although the original differs from both settings, because "on" is closer
(InstantExplosionDamage, PayloadExplosion, AllowNearbyVehicleLootPickup). RaidHostileAction
matched neither setting: off now applies the original's -60. The unused "vanilla mode" list was
replaced by a "Reset to defaults" button, since the defaults now are the original's.

Corrections to the list above: EnforceCargoLimits off is right (the original has no cargo-space
limit for loot; see item 11); DisplayUnitPaths, AdditionalUnitIcons and EnableAgentTemplates change
no rule and stay on.

Gaps found while checking the options (not options; left for the lanes named):

- Loot needs a cargo module (items) or a bio-transport module (aliens) on a craft at the site, else
  it is lost without a message; no space limit; only containment is checked at the base (UFO2P
  `0xB2E80`-`0xB42FC`). OpenApoc never requires the modules. At a UFO crash only the landing craft
  takes loot (`0x244088`). Battle end.
- Purchases are carried by the seller's own Airtrans from its building nearest the base
  (factories first), deleted on arrival; failures refund the money with "Industrial Action" or
  "Vehicle Licensing Problem" (UFO2P `0x8FC30`, `0x911E0`, `0x915E0`, `0x91450`). OpenApoc uses
  Transtellar and has neither refund. Transfers refused while Transtellar is hostile (25.27).
  Bases.
- Killing a unit changes relations in the battle program (TACP `0x60080`): the victim's
  organisation's attitude to the killer's drops by 3 x V (V / 2 if already hostile), V = unit byte
  +0x44; the victim's allies lose V / 2 towards the killer, its enemies gain V / 4. An organisation
  not hostile to X-COM that hits an X-COM unit makes X-COM's attitude to it -50 (`0x5DBB0`). The
  city program reads the battle's table back (UFO2P `0xB2AB9`), so the changes persist. OpenApoc
  uses fixed -30 / -5 / -5 / +2 (`battleunit.cpp:4925-4952`); what V holds was not traced. Battle
  units (or battle end).
- Out of fuel: the original adds an explosion and "Unit killed" for each agent aboard; a road
  vehicle also dies when its tile becomes a non-road tile; a craft that cannot pass a gate waits on
  it (no 2-tile shift); defenders launch only with the "Building under attack" message and its
  cooldown; an ordered attack on a non-hostile vehicle does nothing in Evasive or Defensive mode.
  City.
- Firing at a tile aims at the map part's aim offset (record +0x37..+0x39, the extractor's
  `unused01`); a kneeling unit throws without standing up; destroyed ammunition and grenades on the
  ground follow the rules in openapoc-extras.md (PayloadExplosion). Battle units, hazards.
  The aim offset and the kneeling throw are **Fixed** on the fork (units lane: "Battle: A shot at a
  tile aims at the map part's aim offset", "Battle: Throw range, accuracy and stance as in the
  original").
- Every projectile impact plays EXPLOSN1 in the city; OpenApoc plays EXPLOSN2 for guided weapons.
  City (low).

## 4. Code comments, grouped (what matters for play)

Of 272 hits, most are rendering, framework, form and extractor unit questions. The ones that point
at missing or non-original behaviour:

- Battle rules: reinforcements (battle.cpp:2642), cargo/containment limits (battle.cpp:3513),
  hazard spread made up (battlehazard.h:10, battlehazard.cpp:194), no unit fall damage
  (battleunit.cpp:2982), falling-object damage unverified (battlemappart.cpp:1233), body-part
  choice and stun constants "ensure correct" (battleunit.cpp:1902, battleunit.h:45-51), neutrals
  giving way (battleunitmission.cpp:2296), teleporters unused by group moves and path finding
  (pathfinding.cpp:847, battleunit.cpp:4455), "Actually read this option" for explosion spread
  (battleexplosion.cpp:285), clicking an item in the battle UI should activate it
  (battleview.cpp:994).
- City rules: subversion (vehiclemission.cpp:2534, known Phase 3), agent fallback to the nearest
  building (agentmission.cpp:423), building/base death and occupants dying (building.cpp:1031),
  alien-city gates (city.cpp:382), vehicle turning speed and cloak "ensure correct"
  (vehicle.cpp:3251, 3295), seized cargo should change relations by its worth (vehicle.cpp:4046;
  seizure is an OpenApoc extra), instant vehicle weapon reload (vequipment.cpp:217), the unarmed
  park bought without funds (organisation.cpp:644, kept on purpose by organisations-spec 6), space
  liner cap (organisation.cpp:1257).
- UI: infiltration curves (infiltrationscreen.cpp:49), Ufopaedia armour/buildings
  (ufopaediacategoryview.cpp:506, 530), research list colour for oversized topics
  (researchselect.cpp:238), recruit screen border (recruitscreen.cpp:365), the vanilla-mode list
  (moreoptions.cpp:74), stats colours guessed (agentsheet.cpp:13).
- Stale or harmless: the city "temporary HACK" comment (city.cpp:229, code below it is gone), the
  teleporter cheat in `orderTeleport` (battleview.cpp:2907, only reached in teleport mode),
  `research.cpp:300`.
- Extractor: weapon and equipment units "what units?" (common/vequipment.h:42-50), doodad timings
  "ENSURE CORRECT" (extract_doodads.cpp:166-229), agent equipment values to confirm
  (extract_agent_equipment.cpp:253). These matter only if a number turns out wrong.

## 5. Upstream changes not on the fork

Commits on upstream master missing from fork master that touch original behaviour: 795eb522
(fuel, gap 2), 48e25160/7dc7f36c (UFO growth, gap 3), 511d23f2 (only the owner's vehicles launch
when a building is attacked; likely superseded by the fork's building defence), e6ddf6ab/79e8d178
(ATV recovery option removed, offroad mod), the item falling fixes (00f41083, 1d93723f, 518d4772),
47ef604c/4f009257 (starting base planner, OpenApoc extra).

Open upstream PRs by others that fix behaviour and are not on the fork: #1756 (objectives),
#1781 (objective lists), #1757 (pod hatching tile), #1773 (no stun recovery after the outcome),
#1767 (end delay in ticks), #1752 (raids from destroyed buildings), #1727, #1697, #1700 (doors,
gravlift, zero-cost slopes), #1754 (shots straight up/down), #1753 (findSupport diagonals), #1801
(roofed pads), #1788 (loot pick-up), #1688 (tick rate), #1693 (two-way roads).

## 6. Open questions and not done

- Not checked in the original: armour repair between battles (6), armour drop on stun (7), UFO
  production after the Organic Factory (3), the bombing attack after the first alien-dimension
  entry (17), UFO mushrooms (16), alien-dimension auto-route (44) and UFO repair (43), vehicle
  numbering (25), containment overflow (10), cargo limits (11), unit fall damage (20).
- The 1b items were taken from the issues without reading the fork's code for each; several are
  engine bugs rather than rule differences.
- Which of the default-on NewFeature options differ from the original was not settled one by one.
