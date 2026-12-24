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

## Ufopaedia and agent screens

<!-- lane: ufopaedia. Entries below this line. -->

## Explosions, fire, smoke and gas

<!-- lane: hazards. Entries below this line. -->

### pr/og-item-fire-resist: Extract the item fire resistance

- **Fork commits:** 9813cd27 (fields), a8e3f365 (its use: items lying in fire)
- **Scope:** the extractor's `AgentEquipmentData::unknown01` (item field +0x0E) is renamed
  `fire_resist` and stored as `AEquipmentType::fire_resist`, with its serializer entry.
- **Spec file:** none of its own; section 5 of `doc/explosions-and-hazards-spec.md` explains the
  field.
- **Test:** `tests/test_og_hazards.cpp` `checkItemsInFire` reads the values (Megapol armour 0,
  Marsec 50, X-COM 100, disruptor shield 200); upstream: a small `test_og_item_fire_resist.cpp`
  with just those checks, in `TEST_LIST` until ci/auto-register-tests merges.
- **Upstream code:** the same; upstream's `aequipmenttype.h` lacks the fork's `bioOffspring`
  member, which does not touch these lines.
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-map-part-damage: Damage map parts by the original's constitution rule

- **Fork commits:** a8e3f365 (`BattleMapPart::applyDamageDirect` and its use in `applyDamage`)
- **Scope:** a part of constitution 255 is never damaged; damage at or above the constitution
  breaks it (OpenApoc needed more than); what is left over breaks the damaged part in the same hit.
- **Spec file:** `doc/map-part-damage-spec.md`, from section 6.1 of
  `doc/explosions-and-hazards-spec.md`.
- **Test:** the `applyDamageDirect` checks of `checkTerrainDamage` in
  `tests/test_og_explosions.cpp`, moved to `test_og_map_part_damage.cpp` (same small fixed map).
- **Upstream code:** the same, without the fork's `mapPartsDamaged` counter in `die()`.
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-explosions-and-hazards: Explosions, fire, smoke and gas as in the original

- **Fork commits:** a8e3f365, 59b8a1fe (test)
- **Scope:** replaces the flood-fill `BattleExplosion` with the original's ray grid, delay,
  thresholds and effects by kind; replaces the lifetime-based `BattleHazard` with the original's
  hazard byte map (fire ageing, fire and gas spread, crash-site smoke, sight costs); unit effects
  (burning counter, smoke, both gases, fire tiles, turn-based applications on time unit spending);
  items in fire; the tile hazard cleared when its last ground and feature go. Old saves are
  converted (`Battle::hazardModel`).
- **Spec file:** `doc/explosions-and-hazards-spec.md` as it is (sections 1-5, 6.2, 7-9).
- **Test:** `tests/test_og_explosions.cpp` and `tests/test_og_hazards.cpp` (minus the parts moved
  to the other candidates); upstream: both in `TEST_LIST` until ci/auto-register-tests merges.
- **Upstream code:** `battleexplosion.*`, `battlehazard.*` and the tile objects are the same as the
  fork's before this change, so they apply as they are. `battle.cpp`, `battleunit.cpp` and
  `battlemap.cpp` differ a lot from upstream: the hunks (initBattle, update, updateTBEnd, endTurn,
  addExplosion; applyDamage, spendTU, the hazard functions; the crash-site AutoConvert) must be
  re-applied by hand. Upstream's `applyDamage` has no battle AI `unitHit` call.
- **Depends on:** pr/og-item-fire-resist, pr/og-map-part-damage.
- **Status:** candidate, not opened.

### pr/og-falling-debris: Falling debris damage as in the original

- **Fork commits:** a8e3f365 (`BattleMapPart::getDebrisDamage`, landing in `updateFalling`)
- **Scope:** debris hits units for fall speed x weight x 4 x 80..120% (OpenApoc: a flat 50),
  damages the ground and feature it lands on, and leaves smoke of 5 x weight + 0..10 unless it
  explodes.
- **Spec file:** `doc/falling-debris-spec.md`, from section 6.3 of
  `doc/explosions-and-hazards-spec.md`.
- **Test:** `checkDebris` in `tests/test_og_hazards.cpp`, moved to `test_og_falling_debris.cpp`.
- **Upstream code:** the same; without the hazard candidate the landing smoke would use
  upstream's `placeHazard` instead of `BattleHazardMap::addSmoke`.
- **Depends on:** pr/og-map-part-damage; pr/og-explosions-and-hazards for the smoke rule.
- **Status:** candidate, not opened.

## Option defaults and extras

<!-- lane: options. Entries below this line. -->
