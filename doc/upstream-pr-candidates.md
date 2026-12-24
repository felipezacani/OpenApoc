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

## Bases

<!-- lane: bases. Entries below this line. -->

## Data and battle maps

<!-- lane: data and maps. Entries below this line. -->

### fix/power-station-map: Extractor: Power Station battles use the Power Station map

- **Fork commits:** 4e6a847d Extractor: Power Station battles use the Power Station map
- **Scope:** one index in `extract_buildings.cpp`: the Space Ship map substitution was on function 31
  (Power Station) instead of 30.
- **Spec file:** doc/power-station-map-spec.md, from doc/battle-maps-spec.md section 1
- **Test:** tests/test_og_power_station_map.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (upstream has the same `case 31:` line).
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/recruit-stamina-strength: X-COM recruits get the original's stamina and strength

- **Fork commits:** 1761bafc X-COM recruits get the original's stamina and strength
- **Scope:** stamina and strength ranges of the human, hybrid and android agent types in
  `data/common_patch/gamestate/agent_types.xml`.
- **Spec file:** doc/recruit-stats-spec.md, from doc/extracted-data-spec.md section 1
- **Test:** tests/test_og_recruit_stats.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (the patch file does not differ).
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/airguard-burst: Airguard Anti-Air Cannon fires one projectile per shot

- **Fork commits:** b741c234 Airguard Anti-Air Cannon fires one projectile per shot
- **Scope:** the cannon's burst in `data/common_patch/gamestate/vehicle_equipment.xml` from 2 to 1.
- **Spec file:** doc/vehicle-weapon-burst-spec.md, from doc/extracted-data-spec.md section 2
- **Test:** tests/test_og_vehicle_weapon_burst.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/projectile-trail-rows: Extractor: projectile trail rows start with their length

- **Fork commits:** ca9ed75c Extractor: projectile trail rows start with their length
- **Scope:** the trail sprite row struct and its two readers: byte 0 is the length, not a sprite.
- **Spec file:** doc/projectile-trails-spec.md, from doc/extracted-data-spec.md section 3
- **Test:** tests/test_og_projectile_trails.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** same reader code upstream; the fork's `extract_agent_equipment.cpp` differs elsewhere (other
  lanes), so apply the hunk by hand.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/equipment-set-empty-rows: Equipment sets keep their empty rows

- **Fork commits:** d7a8a08a Equipment sets keep their empty rows
- **Scope:** the extractor keeps the empty rows of the score-based equipment sets and
  `EquipmentSet::generateEquipmentList` gives nothing for an empty row.
- **Spec file:** doc/equipment-sets-spec.md, from doc/extracted-data-spec.md section 4
- **Test:** tests/test_og_equipment_sets.cpp; the fork also adjusted tests/test_battle_ai.cpp, which
  upstream does not have (drop that hunk) (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** same `generateEquipmentList` upstream; `extract_agent_equipment.cpp` differs elsewhere.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/android-damage-row: X-COM androids take damage by the human row

- **Fork commits:** 0f7fc191 X-COM androids take damage by the human row
- **Scope:** the android agent type's damage modifier in `data/common_patch/gamestate/agent_types.xml`.
- **Spec file:** doc/android-damage-spec.md, from doc/extracted-data-spec.md section 5
- **Test:** tests/test_og_android_damage.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/takeover-equipment-tier: Taken-over organisations arm their people three tiers higher

- **Fork commits:** 5365a984 Taken-over organisations arm their people three tiers higher
- **Scope:** `Agent` creation adds 3 to the equipment tier of an organisation with `takenOver` set.
- **Spec file:** doc/takeover-tier-spec.md, from doc/extracted-data-spec.md section 6
- **Test:** tests/test_og_takeover_tier.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** same code at upstream `agent.cpp:171`; the file differs elsewhere, apply by hand.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/base-defence-defenders: Base defence takes the original's defenders

- **Fork commits:** 3b00d624 Base defence takes the original's defenders
- **Scope:** `BattleMap::getBaseDefenders`: agents in the base (and soldiers in vehicles parked there)
  take part, each role cut in proportion when they exceed the places left by the turrets.
- **Spec file:** doc/base-defenders-spec.md, from doc/battle-maps-spec.md section 2
- **Test:** tests/test_og_base_defenders.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** differs: the fork's `battlemap.cpp` has 300 other changed lines; rewrite the caller in
  upstream's `createBattle` base-defence branch.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/base-turrets: Base turrets carry the original's weapons and armour

- **Fork commits:** 3e93a377 Base turrets carry the original's weapons and armour
- **Scope:** the two turret agent types (plasma gun with a spare pod, disruptor gun; armour 35), the
  removal of the made-up turret weapons, the map code to type mapping, and the spare pod in
  the turret's left hand.
- **Spec file:** doc/base-turrets-spec.md, from doc/battle-maps-spec.md section 3
- **Test:** tests/test_og_base_turrets.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** differs: `agent_equipment.xml` and `battlemap.cpp` differ upstream; redo the guardian loop
  hunk by hand.
- **Depends on:** fix/base-defence-defenders (shares the turret place count)
- **Status:** candidate, not opened.

### fix/alien-filler-sectors: Extractor: alien dimension maps take their filler sectors

- **Fork commits:** 49e425dc Extractor: alien dimension maps take their filler sectors
- **Scope:** `extract_battlescape_map.cpp` adds the 59alien1 or 60alien2 sectors to the nine alien
  building maps, as the original does.
- **Spec file:** doc/alien-filler-sectors-spec.md, from doc/battle-maps-spec.md section 4
- **Test:** tests/test_og_alien_maps.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** differs by 28 lines elsewhere in the file; the helpers are new and apply cleanly.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/map-generator: Battle maps: place sectors by the original's rules

- **Fork commits:** 56d3689d Battle maps: place sectors by the original's rules
- **Scope:** new `BattleMap::generateOriginalMap`: mandatory sectors largest first, optional ones
  by copies left, random origin then first fit; `createBattle` uses it.
- **Spec file:** doc/battle-map-generator-spec.md, from doc/battle-maps-spec.md section 5
- **Test:** tests/test_og_map_generator.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** differs: `battlemap.cpp` and `generateMap`'s signature differ upstream; rewrite the call site.
- **Depends on:** fix/alien-filler-sectors (the test uses an alien map)
- **Status:** candidate, not opened.

### fix/alien-big-room-entrances: Alien dimension: a big room closes the map edges it touches

- **Fork commits:** 8a71b50f Alien dimension: a big room closes the map edges it touches
- **Scope:** new saved `Battle::closedEntrances`, set by `fillMap` for 2x2 alien sectors and used by the
  spawn and reinforcement checks.
- **Spec file:** doc/alien-entrances-spec.md, from doc/battle-maps-spec.md section 6
- **Test:** tests/test_og_alien_maps.cpp (the entrance part) (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** differs: `battle.cpp` (1300 lines) and `gamestate_serialize.xml` differ; the reinforcement
  code the mask feeds is fork-only, so upstream gets the spawn check only.
- **Depends on:** fix/alien-filler-sectors, fix/map-generator
- **Status:** candidate, not opened.

### fix/vehicle-ammo-capacity: Ufopaedia: vehicle weapons show the original's ammo capacity

- **Fork commits:** 149a90a7 Ufopaedia: vehicle weapons show the original's ammo capacity
- **Scope:** extract the vehicle weapon record's divisor into saved `VEquipmentType::ammo_capacity_divisor`
  and show `getShownAmmoCapacity()` on the Ufopaedia page; combat unchanged.
- **Spec file:** doc/vehicle-ammo-capacity-spec.md, from doc/extracted-data-spec.md section 7
- **Test:** tests/test_og_vehicle_ammo_capacity.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** state code the same; `ufopaediacategoryview.cpp` differs by 145 lines, redo the page hunk.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/base-defence-map: Base defence: the map is the used part of the base

- **Fork commits:** 47292960 Base defence: the map is the used part of the base
- **Scope:** `generateBase` uses the bounding box of the used cells cut to 36, construction sites for
  facilities being built, and a zero-initialised corridor array.
- **Spec file:** doc/base-defence-map-spec.md, from doc/battle-maps-spec.md section 7
- **Test:** tests/test_og_base_defence_map.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** differs: `battlemap.cpp` differs upstream; `generateBase` itself is close, apply by hand.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/vehicle-armour-sides: Extractor: vehicle armour by the original's side order

- **Fork commits:** 3b57ec07 Extractor: vehicle armour by the original's side order
- **Scope:** the order of the six armour words in `tools/extractors/common/vehicle.h`.
- **Spec file:** doc/vehicle-armour-spec.md, from doc/extracted-data-spec.md section 8
- **Test:** tests/test_og_vehicle_armour.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** differs by 4 lines elsewhere in the struct; the field order change applies by hand.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/doodad-frames: Extractor: doodads take the original's frames and timing

- **Fork commits:** 168d4d22 Extractor: doodads take the original's frames and timing
- **Scope:** read the city and battle doodad frame tables from the executables and show each frame for 2
  ticks.
- **Spec file:** doc/doodad-animations-spec.md, from doc/extracted-data-spec.md section 9
- **Test:** tests/test_og_doodads.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** `extract_doodads.cpp` is the same; `ufo2p.*` and `tacp.*` differ elsewhere, add the two chunks
  by hand.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/base-minimap-cells: Base minimap: mark only the cells of a base's building

- **Fork commits:** 4eda11ed Base minimap: mark only the cells of a base's building
- **Scope:** `BaseGraphics::drawMinimap` marks the base buildings' basement cells only.
- **Spec file:** doc/base-minimap-spec.md, from doc/extracted-data-spec.md section 10
- **Test:** tests/test_og_base_minimap.cpp, which links `OpenApoc_GameUI` (one `if` in the test
  CMake loop) (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** differs by 18 lines elsewhere in the file; apply by hand.
- **Depends on:** none
- **Status:** candidate, not opened.

## Ufopaedia and agent screens

<!-- lane: ufopaedia. Entries below this line. -->

## Explosions, fire, smoke and gas

<!-- lane: hazards. Entries below this line. -->

## Option defaults and extras

<!-- lane: options. Entries below this line. -->
