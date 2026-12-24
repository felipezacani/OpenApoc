# Upstream PR candidates

Fork changes that could go to `OpenApoc/OpenApoc`, recorded while upstream PRs are held back
(decision 4 in [vanilla-plan.md](vanilla-plan.md)). Each entry is cut to become **one isolated PR**:
branched from `upstream/master`, one rule or bug, its own spec and test files, no shared lists
touched (rules in vanilla-plan.md, "Upstream PR candidates: keep them isolated").

Our upstream PRs already open are #1790-#1811; they are not repeated here.

## How to read an entry

- **Branch / title:** the proposed upstream branch and PR title.
- **Fork commits:** the commits on fork `master` that hold the change.
- **Scope:** what the PR would change, in a few lines.
- **Spec file:** the `doc/<topic>-spec.md` the PR would add, and where its text comes from in the
  fork's `doc/`.
- **Test:** the fork test, and how to register it upstream (upstream lists tests in
  `tests/CMakeLists.txt` `TEST_LIST` or in a block like `test_serialize`'s, until candidate 0
  merges).
- **Upstream code:** the same as the fork's, or how it differs and what must be rewritten.
- **Depends on:** other candidates or open PRs it needs first ("none" for most).
- **Status:** candidate, not opened.

## Infrastructure

### ci/auto-register-tests: Register game state tests by name

- **Fork commits:** 5386aaba
- **Scope:** `tests/CMakeLists.txt` finds every `tests/test_og_*.cpp` and registers it with the
  game state arguments `test_serialize` uses, so independent PRs add tests without editing the
  shared list.
- **Spec file:** none; the description explains the conflict it avoids.
- **Test:** the build itself; a `test_og_*.cpp` file appears in `ctest -N`.
- **Upstream code:** upstream's `tests/CMakeLists.txt` also has `TEST_SUPPORT_SOURCES` and a
  `test_starting_base` special case; keep those, and add `${TEST_SUPPORT_SOURCES}` to the globbed
  executables.
- **Depends on:** none.
- **Status:** candidate, not opened.

## Battle units: aiming, time units, morale, psionics, promotions

<!-- lane: battle units. Entries below this line. -->

## Battle end and recovery

<!-- lane: battle end. Entries below this line. -->

## City

<!-- lane: city. Entries below this line. -->

### fix/beam-weapon-ammo: Vehicle weapons with no ammunition item never run dry

- **Fork commits:** "City: Weapons with no ammunition item never run dry"
- **Scope:** the extractor gives vehicle weapons whose original ammunition item is -1 (the three
  Disruptor Beams, the Plasma Defense Array) `max_ammo` 0, which the game already treats as
  unlimited. UFOs no longer run out after 100-450 shots.
- **Spec file:** doc/beam-weapon-ammo-spec.md, from doc/city-rules-spec.md section 2
- **Test:** tests/test_og_beam_weapons.cpp (upstream: add to TEST_LIST or a test_serialize-style
  block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (tools/extractors/extract_vehicle_equipment.cpp).
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-fuel-rate: Fuel burns and refuels as in the original

- **Fork commits:** "City: Fuel burns and refuels as in the original"
- **Scope:** every 5 minutes an X-COM craft out in the city burns its weight / 50 points from a
  tank of 1000 x the engine's capacity, moving or not; one step or less left sends it home and
  refuses a launch; refuelling adds one unit of stores (1000 points) per 5 minutes with the
  original's messages; old saves' fuel is converted on load; the stats screen shows fuel in %.
- **Spec file:** doc/fuel-spec.md, from doc/city-rules-spec.md section 1
- **Test:** tests/test_og_fuel.cpp, plus the launch check in tests/test_messages.cpp (fork-only
  test; upstream: fold the launch check into test_og_fuel.cpp). Upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges.
- **Upstream code:** differs: upstream warns at 2 units left but has no return home and no
  launch refusal (those come with the fork's game-sequence work, #1798); write `burnFuel` on
  upstream's `updateEachSecond` code and leave the low-fuel order to #1798. Upstream already has
  the owner fix (795eb522).
- **Depends on:** #1798 for the low-fuel return home and launch refusal parts.
- **Status:** candidate, not opened.

### pr/og-investigate-refusal: Refuse to investigate or raid a building below 10% intact

- **Fork commits:** "City: Refuse to investigate or raid a destroyed building"
- **Scope:** `Building::isDestroyed` (human city, below 10% intact); the building screen refuses
  Investigate and Raid with their own texts when it is true, instead of only when no part is left.
- **Spec file:** doc/investigate-refusal-spec.md, from doc/city-rules-spec.md section 4
- **Test:** tests/test_og_building_destroyed.cpp (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** upstream's buildingscreen.cpp is the same; upstream has no
  `isAtLeastTenPercentIntact`/`originalStructure` (they come with #1738).
- **Depends on:** #1738 (the 10% measure).
- **Status:** candidate, not opened.

### pr/og-base-loss: Lose a base as the original does

- **Fork commits:** "City: Lose a base as the original does"
- **Scope:** a base is lost once its building is below 10% intact; `Base::die` no longer kills
  the people and craft inside or collapses the building; it unassigns the base's research
  (progress kept), removes its labs and workshops, and rehomes X-COM craft and people round robin
  to the remaining bases. Killing everyone when the crew quarters fall becomes the option
  `OpenApoc.NewFeature.CrewQuartersCollapseKills`, off by default.
- **Spec file:** doc/base-loss-spec.md, from doc/city-rules-spec.md section 3
- **Test:** tests/test_og_base_loss.cpp (upstream: add to TEST_LIST or a test_serialize-style
  block until ci/auto-register-tests merges)
- **Upstream code:** base.cpp and building.cpp are the same as the fork's apart from the 10%
  measure (`isAtLeastTenPercentIntact`, from #1738) and `Building::isDestroyed` (from
  pr/og-investigate-refusal); without them, the PR can keep the `!isAlive()` trigger and change
  only `Base::die`. The fork's all-out attack (#1810) does not touch this code.
- **Depends on:** #1738 for the 10% trigger; pr/og-investigate-refusal for `isDestroyed`
  (or carry the one-line helper).
- **Status:** candidate, not opened.

### pr/og-ufo-production-stop: Stop UFO production once the Control Chamber is won

- **Fork commits:** "City: Stop UFO production once the Control Chamber is won"
- **Scope:** `GameState::updateUfoGrowth` returns at once when the Control Chamber's
  `researchUnlock` topic is complete. No new state.
- **Spec file:** doc/ufo-production-spec.md, from doc/first-infestation-spec.md section 2 (the
  stop rule)
- **Test:** tests/test_og_ufo_production.cpp (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** differs: upstream has 48e25160 and 7dc7f36c (#1730, #1786), which stop
  growth when every `spawnsUfos` building (the Organic Factory) is destroyed. The PR replaces that
  check with the Control Chamber rule and explains why (the original never reads the buildings'
  tiles; winning the Organic Factory changes nothing); it can drop or keep the unused
  `spawnsUfos` field. The rest of upstream's `updateUfoGrowth` is the same.
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-city-damage-score: Score "damage to city" per hit by X-COM or the aliens (#776)

- **Fork commits:** "City: Score damage to the city per hit, as the original does"
- **Scope:** `Scenery::scoreHit`, called from `handleCollision`: every projectile hit by an X-COM
  or alien craft on a building's tile in the human city costs the tile's value; `Scenery::die` no
  longer scores destroyed tiles (any cause, roads included).
- **Spec file:** doc/city-damage-score-spec.md, from doc/city-rules-spec.md section 5
- **Test:** tests/test_og_city_damage_score.cpp (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** the score lines in `Scenery::die` are the same; upstream's
  `handleCollision` differs only in its relation code (the fork's #1802), which the PR leaves
  alone: add the `scoreHit` call before `applyDamage`.
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-infiltration-graph: Infiltration graph on the original's scale, days and curves

- **Fork commits:** "City: Draw the infiltration graph as the original does"
- **Scope:** the graph shows 0..200 (not 0..100, which clipped every organisation over 100), 56
  days at 6 pixels a day, as B-spline curves, placed on the original's clip rectangle
  (`data/forms/city/infiltration.form`); organisations keep 55 past days instead of every day.
- **Spec file:** doc/infiltration-graph-spec.md, from doc/city-rules-spec.md section 6
- **Test:** tests/test_og_infiltration_history.cpp (the history length); the graph itself was
  checked on screen. Upstream: add to TEST_LIST or a test_serialize-style block until
  ci/auto-register-tests merges.
- **Upstream code:** same as the fork's (infiltrationscreen.cpp, the form, organisation.cpp's
  history function).
- **Depends on:** none.
- **Status:** candidate, not opened.

### opt/nightly-scenery-repair: Make nightly building repair an option

- **Fork commits:** "City: Nightly building repair becomes an option, off by default"
- **Scope:** `City::dailyLoop` runs `repairScenery` only with the new option
  `OpenApoc.NewFeature.NightlySceneryRepair`. Upstream would likely want the option **on** by
  default (it is upstream's own feature); the PR's point is the switch and the documentation that
  the original never repairs the city.
- **Spec file:** doc/scenery-repair-spec.md, from doc/city-rules-spec.md section 13
- **Test:** the repair part of tests/test_og_city_extras.cpp (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (city.cpp `dailyLoop`, options.cpp/.h, moreoptions.cpp).
- **Depends on:** none.
- **Status:** candidate, not opened.

### opt/rescue-wreck-towing: Make towing crashed vehicles an option

- **Fork commits:** "City: Towing wrecks home becomes an option, off by default"
- **Scope:** `VehicleMission::canRecoverVehicle` and the city view's recovery order allow towing a
  crashed non-alien vehicle only with `OpenApoc.NewFeature.RescueWreckTowing`. Upstream would
  likely want it on by default; the PR documents that the original has no towing.
- **Spec file:** doc/wreck-towing-spec.md, from doc/city-rules-spec.md section 13
- **Test:** the towing part of tests/test_og_city_extras.cpp (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (vehiclemission.cpp `canRecoverVehicle`, cityview.cpp).
- **Depends on:** none.
- **Status:** candidate, not opened.

### opt/vehicle-weapon-toggle: Make the vehicle weapon switches an option

- **Fork commits:** "City: The vehicle weapon switches become an option, off by default"
- **Scope:** `VEquipment::canFire` ignores `disabled` and the city view hides the weapon switches
  unless `OpenApoc.NewFeature.VehicleWeaponToggle` is on. Upstream would likely want it on by
  default; the PR documents that the original has no such switch.
- **Spec file:** doc/vehicle-weapon-toggle-spec.md, from doc/city-rules-spec.md section 13
- **Test:** the weapon part of tests/test_og_city_extras.cpp (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (vequipment.cpp `canFire`, cityview.cpp).
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-tile-damage-threshold: A city tile breaks when the damage reaches its constitution

- **Fork commits:** "City: A tile breaks when the damage reaches its constitution"
- **Scope:** `Scenery::applyDamage`: destroy at damage >= constitution (was >), never for
  constitution 255.
- **Spec file:** doc/city-tile-damage-spec.md, from doc/city-rules-spec.md section 14
- **Test:** tests/test_og_tile_damage.cpp (upstream: add to TEST_LIST or a test_serialize-style
  block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (scenery.cpp `applyDamage`).
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-building-workforce: Damage does not lower a building's workforce

- **Fork commits:** "City: Damage no longer lowers a building's workforce"
- **Scope:** removes `Building::updateWorkforce` and its daily call in `City::dailyLoop`; the
  maximum set by `initBuilding` stays.
- **Spec file:** doc/building-workforce-spec.md, from doc/city-rules-spec.md section 14
- **Test:** tests/test_og_building_workforce.cpp (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (city.cpp `dailyLoop`, building.cpp/.h).
- **Depends on:** none.
- **Status:** candidate, not opened.

### doc/og-shield-shifter: Document the shield and Dimension Shifter differences (no code change)

- **Fork commits:** "City: Record the shield and Shifter differences as deliberate"
- **Scope:** documentation and a guard test only. Upstream already behaves like the fork (excess-only
  shield, Shifter grants gate passage); the PR would add the spec and the test so the choice is
  visible, and correct nothing.
- **Spec file:** doc/shield-and-gates-spec.md, from doc/city-rules-spec.md section 12 (also the
  altitude note in section 14: no difference)
- **Test:** tests/test_og_shield_shifter.cpp (upstream: add to TEST_LIST or a test_serialize-style
  block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (vehicle.cpp `applyDamage`, `hasDimensionShifter`).
- **Depends on:** none. Low priority; only if upstream wants the record.
- **Status:** candidate, not opened.

### pr/og-out-of-fuel-crew: Out of fuel explodes and reports the crew killed

- **Fork commits:** "City: Out of fuel, an explosion and the crew reported killed"
- **Scope:** with `CrashingOutOfFuel` off, the craft explodes (doodad and sound) before it is
  removed; `Vehicle::die` kills its agents with `Agent::die(state, false)`, so each of the
  player's agents killed aboard gets "Unit killed", whatever removed the craft.
- **Spec file:** doc/fuel-spec.md (with pr/og-fuel-rate), from doc/city-rules-spec.md section 1
- **Test:** the out-of-fuel part of tests/test_og_fuel.cpp (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** `Vehicle::die`'s agent loop is the same; upstream's out-of-fuel code differs
  (no `burnFuel`; the silent `die` sits in `updateEachSecond`), so the explosion goes there.
- **Depends on:** pr/og-fuel-rate for the test (or rewrite the test on upstream's fuel ticks).
- **Status:** candidate, not opened.

### pr/og-gate-refused-wait: A craft that cannot pass a gate waits on it

- **Fork commits:** "City: A craft that cannot pass a gate waits on it"
- **Scope:** `VehicleMission::update`, GotoPortal finished, without a way through and with
  `CrashingDimensionGate` off: no `takePositionNearPortal`; the mission ends and the craft stays.
- **Spec file:** doc/dimension-gates-spec.md, from doc/city-rules-spec.md section 11
- **Test:** tests/test_og_gate_rules.cpp, the waiting part (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (vehiclemission.cpp GotoPortal).
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-building-defence-cooldown: Defenders launch only with the attack report, 30-second cooldown

- **Fork commits:** "City: Building defenders launch only with the attack report"
- **Scope:** `Building::underAttack` returns unless the attacker is hostile, the human city is
  shown and the cooldown has run out; then the message and `VehicleAI::defendBuilding`.
  `TICKS_ATTACK_EVENT_TIMEOUT` becomes 30 game seconds (was one hour).
- **Spec file:** doc/building-defence-spec.md, from doc/vehicle-ai-spec.md section 10
- **Test:** tests/test_og_building_defence.cpp (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** differs: upstream's `underAttack` sends every capable vehicle parked in the
  building on patrol and has no `VehicleAI::defendBuilding`; the PR there is the cooldown value,
  the human-city test and launching only when the message is raised.
- **Depends on:** the fork's vehicle AI (pr for doc/vehicle-ai-spec.md 10) for the defence itself.
- **Status:** candidate, not opened.

### pr/og-road-vehicle-off-road: A road vehicle whose tile is not a road is destroyed

- **Fork commits:** "City: A road vehicle off the road is destroyed"
- **Scope:** `GroundVehicleMover::update`: for Road-type vehicles, a non-road owning tile destroys
  the vehicle (an empty tile still falls with `CrashingGroundVehicles`). ATVs keep the old test.
- **Spec file:** doc/road-vehicles-spec.md, from doc/city-rules-spec.md section 14
- **Test:** the off-road part of tests/test_og_tile_damage.cpp (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (vehicle.cpp `GroundVehicleMover::update`).
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-gate-arrival-route: Craft arriving in the alien dimension fly to the next building

- **Fork commits:** "City: Craft arriving in the alien dimension fly to the next building"
- **Scope:** ArriveFromDimensionGate start: the player's craft in the alien dimension gets a
  GotoBuilding to `VehicleMission::nextRaidableAlienBuilding` (first building with its access
  researched and its unlock topic not complete), else a GotoLocation within 5 tiles. Fixes #761.
- **Spec file:** doc/dimension-gates-spec.md, from doc/city-rules-spec.md section 11
- **Test:** tests/test_og_gate_rules.cpp, the arrival part (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (vehiclemission.cpp ArriveFromDimensionGate start).
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-alien-fleet-refresh: The alien fleet is back at full strength on each visit

- **Fork commits:** "City: The alien fleet is back at full strength on each visit"
- **Scope:** new `GameState::remakeAlienFleet`, called from `setCurrentCity` for the alien
  dimension: every alien craft there gets its default equipment (full health, shield, ammo), loses
  its orders and targets, gets the organisation-fighter profile and a new random free spot.
  Fixes #1317.
- **Spec file:** doc/alien-dimension-fleet-spec.md, from doc/city-rules-spec.md section 11
- **Test:** tests/test_og_alien_fleet.cpp (upstream: add to TEST_LIST or a test_serialize-style
  block until ci/auto-register-tests merges)
- **Upstream code:** differs: upstream's `setCurrentCity` is the same, but its AI profiles and
  `aiTarget`/`lastAttacker`/`givingUp` are fork-only; upstream would clear missions and restore
  equipment only.
- **Depends on:** the fork's vehicle AI for the profile part.
- **Status:** candidate, not opened.

### pr/og-vehicle-numbers: Vehicle numbers and "UFO n" names as in the original

- **Fork commits:** "City: Vehicle numbers and UFO names as in the original"
- **Scope:** new `Vehicle::newName` used by `City::createVehicle` and the skirmish: X-COM craft
  numbered per type (`VehicleType::numCreated`, now X-COM only), all others by the new saved
  `GameState::vehicleSerial`; an alien UFO of an unresearched type is named "UFO n" when made.
  The city view shows the stored name instead of a bare "UFO". Fixes #1404.
- **Spec file:** doc/vehicle-names-spec.md, from doc/city-rules-spec.md section 14
- **Test:** tests/test_og_vehicle_names.cpp (upstream: add to TEST_LIST or a test_serialize-style
  block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (city.cpp `createVehicle`, skirmish.cpp, cityview.cpp's
  hostile panel, gamestate.h and the serialize xml).
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-crash-landing: Craft glide down below the crash constitution; wreck lifetime

- **Fork commits:** "City: Craft glide down below the crash constitution; wrecks last 12-29 minutes"
- **Scope:** `Vehicle::applyDamage`: strictly below `crash_health`, `crash()` for every type (no
  physics fall); `Vehicle::crash`: Flying types get the Crash mission like UFOs; the Crash
  mission only refuses ground types; the landing search covers the map (radius 100, bounds
  checked). `VehicleMission::selfDestruct`: (50 + random(75)) x 2000 ticks for every type (the
  per-type table goes). `VehicleAI::canBeTargeted` allows health equal to the threshold.
- **Spec file:** doc/crash-landing-spec.md, from doc/city-rules-spec.md section 9
- **Test:** tests/test_og_crash.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** applyDamage, crash, the Crash mission, findTileToLandOn and selfDestruct are
  the same; `VehicleAI::canBeTargeted` is fork-only (drop that line upstream).
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-gate-placement: Dimension gates placed and moved as in the original

- **Fork commits:** "City: Dimension gates placed and moved as in the original"
- **Scope:** `City::canPlacePortal` (3 x 3 x 3 box, scenery only), the human city's initial gates
  (uniform over the map, levels 3..8) and their move at each incursion (5 tries within
  2 x week + 15, redrawn inside 10..130, levels 3..9); the unused `curPortalPosList` member goes.
- **Spec file:** doc/dimension-gates-spec.md, from doc/city-rules-spec.md section 11
- **Test:** tests/test_og_gate_rules.cpp, the placement part (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (city.cpp `generatePortals`, `canPlacePortal`, city.h).
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-multi-bomb: The Multi-Bomb splits at up to six hostile craft

- **Fork commits:** "City: The Multi-Bomb splits at up to six hostile craft"
- **Scope:** the extractor reads the 25th weapon record (`VEHICLE_WEAPON_DATA_OFFSET_END`) and
  builds the fragment type from the bomb's split record through a new `fillWeapon` helper, with
  one `splitIntoTypes` entry; the hand-typed fragment leaves
  `data/common_patch/gamestate/vehicle_equipment.xml`. `City::handleProjectileHit`: on expiry,
  one fragment per hostile craft within the fragment's range, at most six, no sound.
- **Spec file:** doc/multi-bomb-spec.md, from doc/city-rules-spec.md section 7
- **Test:** tests/test_og_multi_bomb.cpp (upstream: add to TEST_LIST or a test_serialize-style
  block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (extractor, common/vequipment.h, the patch file,
  city.cpp's split).
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-vehicle-acceleration: Acceleration and top speed from the first engine; a speed ramp

- **Fork commits:** "City: Vehicles speed up and slow down by their acceleration"
- **Scope:** `VehicleType::getAcceleration` / `getSpeed`: the type's values for types with a
  speed of their own, else the first engine only (acceleration power / weight clamped 1..10, top
  speed + 4 under 350 weight). Vehicles get a saved `currentSpeed` (and `speedTicks`) that
  `Vehicle::updateSpeed` moves towards the wanted speed by the acceleration every 8 ticks; the
  flying and ground movers rescale their velocity to it each update; launching sets min(4, top).
- **Spec file:** doc/vehicle-acceleration-spec.md, from doc/city-rules-spec.md section 8
- **Test:** tests/test_og_vehicle_acceleration.cpp (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** the vehicletype.h part is the same (a clean PR on its own). The ramp differs:
  `wantedSpeed`/`getMoveSpeed` are the fork's vehicle AI; upstream would ramp towards
  `getSpeed()` in the same mover lines.
- **Depends on:** the fork's vehicle AI for the wanted speed (ramp part only).
- **Status:** candidate, not opened.

### pr/og-people-travel: People walk first and call a Transtellar taxi only when no tube leads there

- **Fork commits:** "City: People walk first and call a taxi only when no tube leads there"
- **Scope:** `AgentMission::start` routes before leaving the building; with no route,
  `requestTaxi` (refused when Transtellar is hostile either way, message for the player only) and
  `callTaxi` (one Transtellar Autotaxi per agent, Airtaxi for rank 6, needs a road route or a
  landing pad). Staff no longer forced into taxis; `Agent::hire`/`transfer` walk;
  `Building::updateCargo` drops its agent ferries; the closest-building loop fix; no automatic
  return while refused with no tube home; `AllowSoldierTaxiUse` default off.
- **Spec file:** doc/people-travel-spec.md, from doc/city-rules-spec.md section 10
- **Test:** tests/test_og_people_travel.cpp (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same in agentmission.cpp/.h, agent.cpp and building.cpp (upstream's ferry
  code is the fork's); the option default differs (upstream on).
- **Depends on:** pr/og-out-of-fuel-crew for "Unit killed" when a taxi is destroyed (optional).
- **Status:** candidate, not opened.

## Bases

<!-- lane: bases. Entries below this line. -->

## Data and battle maps

<!-- lane: data and maps. Entries below this line. -->

## Ufopaedia and agent screens

<!-- lane: ufopaedia. Entries below this line. -->

## Explosions, fire, smoke and gas

<!-- lane: hazards. Entries below this line. -->

## Option defaults and extras

<!-- lane: options. Entries below this line. -->
