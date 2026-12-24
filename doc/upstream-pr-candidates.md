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

Common to every entry below: the rule text comes from the fork's `doc/battle-end-spec.md`; each PR
carries only its own section as `doc/battle-end-<topic>-spec.md`. Tests are blocks of
`tests/test_og_battle_end.cpp` (one function per rule, named in the entry) unless stated; upstream,
copy the set-up helpers (`prepare`, `startBattle`, `unitsOf`) and the one function into a test of
its own. Upstream's hostility bands are `x < -50` (the fork's organisations work made them
`x <= -50`, the original's); entries that test hostility say so.

### fix/battle-unconscious-agents-lost: Battle: Unconscious agents are lost unless X-COM wins

- **Fork commits:** 0265423c Battle: Unconscious agents are lost unless X-COM wins
- **Scope:** `Battle::finishBattle`: after a loss or an abort, unconscious player agents still on
  the map die, and what dead agents carried is not recovered.
- **Spec file:** doc/battle-end-unconscious-spec.md, from battle-end-spec.md section 1
- **Test:** `checkUnconsciousAgents` (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's; the surrounding loop is upstream's.
- **Depends on:** none.
- **Status:** candidate, not opened.

### fix/battle-abort-rule: Battle: Abort loses the agents the original loses

- **Fork commits:** 10964ab2 Battle: Abort loses the agents the original loses
- **Scope:** `Battle::killStrandedUnits` rewritten: lost = unconscious, in contact, seen by or in
  the line of sight of a conscious hostile unit; the exit-distance rule goes.
- **Spec file:** doc/battle-end-abort-spec.md, from battle-end-spec.md section 2
- **Test:** `checkAbort` (as above)
- **Upstream code:** same; `isAttacking`, `visibleEnemies`, `focusUnit` exist upstream.
- **Depends on:** none.
- **Status:** candidate, not opened.

### fix/battle-recover-carried-items: Battle: Recover what the other sides' units carry after a win

- **Fork commits:** 848a639b Battle: Recover what the other sides' units carry after a win
- **Scope:** `Battle::finishBattle`: on a win, the equipment of every non-player unit still on the
  map is added to the loot.
- **Spec file:** doc/battle-end-recovery-spec.md, from battle-end-spec.md section 3 (first part)
- **Test:** `checkRecovery`
- **Upstream code:** same.
- **Depends on:** none; needed by fix/downed-units-keep-items (without it, the gear that stays on
  downed enemies would be lost).
- **Status:** candidate, not opened.

### fix/alien-building-objectives: Battlescape: The battle at an alien building ends with its objective

- **Fork commits:** 520e3018 (parts: `checkMissionEnd`'s objective test, `checkIfBuildingDisabled`
  re-check, `tryDisableBuilding`, `buildingCanBeDisabled` at alien buildings only, eggs as
  objectives in `extract_agent_types.cpp`, no Spawning Chamber recovery once disabled, no aliens
  recovered after a win by the building alone)
- **Scope:** no win while the objective stands; a disabled building wins even with no agent left;
  objective units done when down; the Spawning Chamber's eggs count with the Queenspawn.
- **Spec file:** doc/battle-end-alien-building-spec.md, from battle-end-spec.md section 4
  ("Alien buildings")
- **Test:** `checkAlienBuilding`, `checkSpawningChamber`
- **Upstream code:** upstream PR #1756 (Andre Faria, "Battlescape: require objectives gone before
  mission end (#1065)", open) already blocks the win while the objective stands, re-checks the end
  when the building is disabled and counts objective units done when not conscious; it matches the
  original. If #1756 merges, cut this PR on top of it with the rest: the disabled-building win with
  nobody left, alien-owned buildings only, the eggs, the Spawning Chamber stun rule and no aliens
  recovered. If not, credit Andre Faria for the shared part.
- **Depends on:** none (or #1756, see above).
- **Status:** candidate, not opened.

### fix/extractor-alien-objectives-from-tacp: Extractor: Read the alien buildings' objectives from TACP

- **Fork commits:** 520e3018 (parts: `TACP::alien_building_objectives`, the map-parts extractor
  reading it, `missionObjectives` removed, `extract_battlescape_map.cpp` using the timer table's
  keys)
- **Scope:** the objective features come from the executable's table (`0x281FA8`), which corrects
  42megapd, 44organ, 47maint and 48gate.
- **Spec file:** the table section of doc/battle-end-alien-building-spec.md
- **Test:** `checkAlienBuilding` (the Megapod Chamber's objectives are exactly 213-216, 223-226)
- **Upstream code:** upstream PR #1781 (Jari, "Extractor: Correct the mission objectives of four
  alien buildings", open) types the same four corrected lists by hand; its lists match the
  executable. Either PR fixes the data; ours removes the typed table. If #1781 merges first, this
  becomes "replace the typed lists with the executable's table".
- **Depends on:** none.
- **Status:** candidate, not opened.

### fix/battle-end-who-fights: Battle: Eggs, chrysalises and the Corporate Boss do not hold a side in the battle

- **Fork commits:** 520e3018 (part: `keepsSideInBattle` in `checkMissionEnd`)
- **Scope:** the end check counts every conscious unit except eggs, chrysalises and the Corporate
  Boss, so the Queenspawn keeps the aliens in the battle; OpenApoc's movement test goes.
- **Spec file:** doc/battle-end-check-spec.md, from battle-end-spec.md section 4 ("Who is still
  fighting")
- **Test:** add a block: a battle with a Queenspawn and nothing else standing is not won.
- **Upstream code:** same; it rewrites the same function as fix/alien-building-objectives, so cut
  the second on top of the first.
- **Depends on:** none (conflicts textually with fix/alien-building-objectives).
- **Status:** candidate, not opened.

### fix/battle-end-messages: Battle: The end message tells what ended the battle

- **Fork commits:** 520e3018 (part: `BattleView` message choice)
- **Scope:** "fled" messages only when a unit left the map, the player's or the enemy's as it was;
  otherwise the "dead or unconscious" pair.
- **Spec file:** the message list of doc/battle-end-check-spec.md
- **Test:** none (UI); checked in play.
- **Upstream code:** same.
- **Depends on:** fix/alien-building-objectives (the disabled-building win sets `playerWon`).
- **Status:** candidate, not opened.

### fix/mind-control-ends-battle: Battle: Taking control of the last enemy ends the battle (#1736)

- **Fork commits:** 520e3018 (part: `BattleUnit::changeOwner` calls `checkMissionEnd`)
- **Scope:** one line at the end of `changeOwner`.
- **Spec file:** doc/battle-end-tracker-spec.md, from battle-end-spec.md section 7
- **Test:** `checkMindControlEnd`
- **Upstream code:** same. Closes upstream issue #1736.
- **Depends on:** none.
- **Status:** candidate, not opened.

### fix/no-stun-recovery-after-outcome: Battle: No stun recovery once the outcome is decided (#1772)

- **Fork commits:** 520e3018 (part: `BattleUnit::updateRegen`)
- **Scope:** no stun decrease and no rising while `missionEndTimer` runs.
- **Spec file:** doc/battle-end-tracker-spec.md, section 7
- **Test:** `checkNoRecoveryAfterOutcome`
- **Upstream code:** upstream PR #1773 (Nikita Makarov, "Battle: no stun recovery once the
  mission outcome is decided", open) makes the same change and matches the original; prefer it
  and do not open this one. The fork's version also keeps the Spawning Chamber's objectives down
  (part of fix/alien-building-objectives).
- **Depends on:** none.
- **Status:** candidate, not opened (covered by #1773).

### fix/downed-units-keep-items: Battle: A stunned unit keeps its gear; a dead one keeps its armour (#739)

- **Fork commits:** 520e3018 (part: `BattleUnit::dropDown`)
- **Scope:** a stunned unit drops only a primed item in a hand; a dead one drops all but armour.
- **Spec file:** doc/battle-end-tracker-spec.md, section 7
- **Test:** `checkDownedUnitsItems`
- **Upstream code:** same. Answers upstream issue #739 (its claim "only hand items drop" is close:
  the original drops only a primed one).
- **Depends on:** fix/battle-recover-carried-items.
- **Status:** candidate, not opened.

### fix/battle-rating-thresholds: Battle: Rate the battle against what was at stake

- **Fork commits:** 4d02563e Battle: Rate the battle against what was at stake
- **Scope:** `BattleScore`: the original's rating thresholds from new saved members `ratingBest`
  and `ratingWorst` (counted in `enterBattle` and `spawnReinforcements`), "Average" for "OK",
  leadership bonus never negative and without friendly fire, unconscious hostile humans counted
  on a win.
- **Spec file:** doc/battle-rating-spec.md, from battle-end-spec.md section 5
- **Test:** tests/test_og_mission_rating.cpp
- **Upstream code:** same; the serialize XML gets the two members. The reinforcement line belongs
  to fix/alien-reinforcements if that goes first.
- **Depends on:** none.
- **Status:** candidate, not opened.

### fix/armour-whole-after-battle: Battle: Worn armour is whole again after the battle (#717)

- **Fork commits:** d72eb20a Battle: Worn armour is whole again after the battle
- **Scope:** `Battle::finishBattle` gives every armour piece an agent brings home its full value.
- **Spec file:** doc/battle-end-armour-spec.md, from battle-end-spec.md section 6
- **Test:** `checkArmourRestored`
- **Upstream code:** same. Closes upstream issue #717.
- **Depends on:** none.
- **Status:** candidate, not opened.

### fix/battle-promotions: Battle: Promote agents by the original's rules

- **Fork commits:** da6fde10 Battle: Promote agents by the original's rules
- **Scope:** `Battle::pickPromotions` (static, testable): the original's ratios, minimum score 5,
  counts that rise with each promotion, cap 7, player's soldiers only, unconscious agents only
  after a win, none in a skirmish; the debriefing form gets PROMOTION_6 and PROMOTION_7.
- **Spec file:** doc/battle-promotions-spec.md, from battle-end-spec.md section 9 (flag the
  squaddie rule's precedence as a question in the PR)
- **Test:** tests/test_og_promotions.cpp
- **Upstream code:** same; upstream's loop is the one replaced.
- **Depends on:** none.
- **Status:** candidate, not opened.

### fix/alien-reinforcements: Battle: Alien dimension reinforcements come one at a time

- **Fork commits:** c870b02d Battle: Alien dimension reinforcements come one at a time; 520e3018
  (part: `TACP::alien_building_pads`, only a pad's first tile marked)
- **Scope:** one unit per interval, of a kind already in the battle (Anthropod, Skeletoid,
  Spitter, Popper), on the first pad from a random tile; a body cleared when 60 units are in;
  400 original ticks per turn-based round. The `reinforcementSpawners` table goes.
- **Spec file:** doc/alien-reinforcements-spec.md, from battle-end-spec.md section 8
- **Test:** `checkReinforcements`
- **Upstream code:** same; drop the `addRatingPotential` line unless fix/battle-rating-thresholds
  is in.
- **Depends on:** none.
- **Status:** candidate, not opened.

### fix/battle-kill-relations: Battle: Kills change relations by the victim's value

- **Fork commits:** b7363802 (part: `BattleUnit::die`)
- **Scope:** 3V / V/2 for the victim's side, -V/2 for its allies, +V/4 for its enemies, nothing
  for the civilians' own attitude, sides by current control.
- **Spec file:** doc/battle-kill-relations-spec.md, from battle-end-spec.md section 10
- **Test:** `checkKillRelations`
- **Upstream code:** differs: upstream's `adjustRelationTo` has no ripple flag and changes X-COM's
  row; call it as upstream does, and expect upstream's `x < -50` hostility band in the test.
- **Depends on:** none.
- **Status:** candidate, not opened.

### fix/loot-craft-at-building: Battle: Every craft of the player's at a building takes loot

- **Fork commits:** b7363802 (part: `Battle::getPlayerVehicles`)
- **Scope:** the craft at the building take loot without `AllowNearbyVehicleLootPickup`; the
  option keeps only the UFO-crash extra.
- **Spec file:** the "Which craft carry the loot" part of doc/battle-end-recovery-spec.md
- **Test:** `checkLootCraft`
- **Upstream code:** same.
- **Depends on:** none.
- **Status:** candidate, not opened.

### fix/shooting-xcom-hostile: Battle: Shooting X-COM makes the shooter's side an enemy

- **Fork commits:** 60a4683a Battle: Shooting X-COM makes the shooter's side an enemy
- **Scope:** `BattleUnit::handleCollision` sets X-COM's attitude to a non-hostile shooter's side
  to -50.
- **Spec file:** the "Shooting X-COM" part of doc/battle-kill-relations-spec.md
- **Test:** the last block of `checkKillRelations` (split it out)
- **Upstream code:** same.
- **Depends on:** none.
- **Status:** candidate, not opened.

## City

<!-- lane: city. Entries below this line. -->

## Bases

<!-- lane: bases. Entries below this line. -->

### fix/alien-containment-sizes: Extractor: Read alien containment sizes from the original's table

- **Fork commits:** 39d0d417 Extractor: Read alien containment sizes from the original's table
- **Scope:** Reads the 15-entry containment size table from UFO2P.EXE instead of hard-coded live/dead sizes; only a dead Multiworm takes 1.
- **Spec file:** doc/bases-spec.md section 1 ("Alien containment"), sizes table only
- **Test:** tests/test_og_containment_sizes.cpp (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (the extractor block and DataChunk code are unchanged upstream).
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/lab-workshop-cap: Bases: Cap labs and workshops at 6 small and 4 large

- **Fork commits:** 26c423c1 Bases: Cap labs and workshops at 6 small and 4 large
- **Scope:** New BuildError TooManyLabs in Base::canBuildFacility and the "Building Regulations" refusal in the base screen.
- **Spec file:** doc/bases-spec.md section 2 ("Facilities"), lab cap paragraph
- **Test:** tests/test_og_lab_cap.cpp (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** differs: upstream's base.cpp has makeCorridors/fitsInCorridors around canBuildFacility; re-apply the cap check in upstream's non-free branch.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/facility-funds-strict: Bases: A facility costs less than the balance, not as much

- **Fork commits:** b04cde26 Bases: A facility costs less than the balance, not as much
- **Scope:** Base::canBuildFacility refuses when the balance equals the cost.
- **Spec file:** doc/bases-spec.md section 2, "Funds"
- **Test:** tests/test_og_facility_funds.cpp (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** differs only in surrounding lines (makeCorridors refactor); one-line change.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/workshop-storage-halt: Workshops: Stop manufacturing when the stores are full

- **Fork commits:** 21fe13f8 Workshops: Stop manufacturing when the stores are full
- **Scope:** Lab::update halts before a unit that would not fit (ResearchTopic::fitsInStores) with the original's storage text; the order screen refuses a first unit that does not fit.
- **Spec file:** doc/bases-spec.md section 3 ("Manufacturing")
- **Test:** tests/test_og_workshop_storage.cpp (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** differs: upstream's Lab::update differs from the fork's (funds check); rewrite the hunk against upstream; GameManufactureEvent::storageFull and the cityview text switch apply as is.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/stores-in-transit: Bases: Count goods in transit against the stores

- **Fork commits:** e7d3dcac Bases: Count goods in transit against the stores
- **Scope:** Base::getCapacityUsed(Stores) adds non-bio cargo bound for the base, in buildings and in vehicles.
- **Spec file:** doc/bases-spec.md section 4 ("Stores")
- **Test:** tests/test_og_stores_in_transit.cpp (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (upstream also keeps GameState::buildings, with per-city StateRef lists).
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/part-clip-storage: Bases: A part clip takes no stores space

- **Fork commits:** 254ede5c Bases: A part clip takes no stores space
- **Scope:** Clips count store_space x (rounds / max_ammo), rounded down.
- **Spec file:** doc/bases-spec.md section 4, clips paragraph
- **Test:** tests/test_og_stores_clips.cpp (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's apart from context lines.
- **Depends on:** none
- **Status:** candidate, not opened.

### feat/containment-overflow: Bases: Ask what to do with specimens that overfill the containment

- **Fork commits:** 8f22d8ad Bases: Ask what to do with specimens that overfill the containment
- **Scope:** Base::checkAlienArrival raises a new AlienContainmentExceeded event on arrival by craft, transfer or base defence; the city view offers Destroy or the containment screen (forced).
- **Spec file:** doc/bases-spec.md section 1, "Arrival"
- **Test:** tests/test_og_containment_overflow.cpp (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** differs: touches shared lists (gameeventtypes.h enum and gamestate_serialize.xml values; append at the end upstream), vehicle.cpp getServiceDestination, building.cpp updateCargo and battle.cpp base-defence loot, all different upstream; re-apply each hook by hand.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/destroy-facility-texts: Bases: Use the original's destroy refusal and containment texts

- **Fork commits:** 3739965f Bases: Use the original's destroy refusal and containment texts
- **Scope:** Per-facility "Can't destroy" texts, and "Alien Containment is not in use at this base." whenever no specimens are held.
- **Spec file:** doc/bases-spec.md sections 1 (containment button) and 2 (destroying)
- **Test:** tests/test_og_containment_empty.cpp (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (basescreen.cpp is unchanged upstream; alienContainmentIsEmpty is a few lines in base.cpp).
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/base-purchase-price: City: Buy a base at the original's price and with its refusals

- **Fork commits:** dba0bba0 City: Buy a base at the original's price and with its refusals
- **Scope:** Base::getPurchasePrice (2000 per basement column under the 8x8 window) and Base::canPurchase (destroyed, not for sale, 16 bases, price not below balance) used by the buy-base screen.
- **Spec file:** doc/bases-spec.md section 5 ("Buying a base"); also the game-sequence-spec note on group 24
- **Test:** tests/test_og_base_purchase.cpp (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** differs: needs Building::isAtLeastTenPercentIntact and originalStructure, which upstream lacks (fork's first-infestation work); bring them or use upstream's isAlive as a stand-in. basebuyscreen.cpp is the same.
- **Depends on:** the PR that brings isAtLeastTenPercentIntact, if any; otherwise none
- **Status:** candidate, not opened.

### fix/purchase-delivery: Purchases: Deliver from the seller's nearest factory in its own Airtrans

- **Fork commits:** e43821aa Purchases: Deliver from the seller's nearest factory in its own Airtrans
- **Scope:** Organisation::getPurchaseBuilding picks the nearest factory, else the nearest building; the spawned carrier for a purchase is the seller's own; a seller with no building takes no order and the buy screen shows "Industrial Action" or "Vehicle Licensing Problem".
- **Spec file:** doc/bases-spec.md section 6, "Purchases"
- **Test:** tests/test_og_purchase_delivery.cpp (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** differs: uses Building::getOriginalCentre (fork-only; inline it), upstream's organisation.cpp and building.cpp differ around the changed blocks; transactioncontrol/buyandsellscreen/transactionscreen are the same. Only meaningful with CallExistingFerry off.
- **Depends on:** none (behaviour assumes CallExistingFerry off, the options lane's default candidate)
- **Status:** candidate, not opened.

### fix/transfer-hostile-row: Transfers: Refuse goods as the row is raised and recall transferred craft

- **Fork commits:** f32bcba8 Transfers: Refuse goods as the row is raised and recall transferred craft
- **Scope:** Transfer screen refuses goods/specimen rows while every transport company is hostile (Base::getHostileTransportCompany); people and craft are not checked; Base::transferVehicle sends a transferred craft home whatever it does. Could be split in two PRs (refusal, recall).
- **Spec file:** doc/bases-spec.md section 6, "Transfers"
- **Test:** tests/test_og_transfers.cpp (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's in transferscreen.cpp and transactioncontrol; base.cpp additions are new functions.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/vehicle-equipment-slots: Vehicle equipment: Whole engine and weapon slots, no pick-up of alien items

- **Fork commits:** 3182ce4b Vehicle equipment: Whole engine and weapon slots, no pick-up of alien items
- **Scope:** Vehicle::canAddEquipment accepts an engine/weapon no larger than its slot wherever dropped; VEquipment::equipFromBase loads without the out-of-ammo event; unresearched alien items cannot be picked up. Could be split in three PRs.
- **Spec file:** doc/bases-spec.md section 7 ("Vehicle equipment")
- **Test:** tests/test_og_vehicle_slots.cpp (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** differs: vehicle.cpp and vequipment.cpp differ upstream elsewhere; the changed functions are the same, so the hunks should apply; vequipscreen.cpp is the same.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/first-base-site: New game: Start in a site as large as the original requires

- **Fork commits:** 26d62796 New game: Start in a site as large as the original requires
- **Scope:** fillPlayerStartingProperty draws as the original (random building, walk to the next site, retry unless 4x4 and 20 layout cells); Base::canBeFirstBase.
- **Spec file:** doc/bases-spec.md section 8 ("The first base")
- **Test:** tests/test_og_first_base.cpp (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** differs: upstream's gamestate.cpp is far apart from the fork's, but fillPlayerStartingProperty's site choice is the same block; city->buildings is the same file-ordered vector.
- **Depends on:** none
- **Status:** candidate, not opened.

## Data and battle maps

<!-- lane: data and maps. Entries below this line. -->

## Ufopaedia and agent screens

<!-- lane: ufopaedia. Entries below this line. -->

### pr/og-ufopaedia-order: Ufopaedia: sections and entries in the original's order

- **Fork commits:** c632d245
- **Scope:** `UfopaediaCategory::getSectionOrder` (fixed list of the nine sections); next/previous section in `ufopaediacategoryview.cpp` use it; `data/common_patch/gamestate/ufopaedia.xml` entry lists reordered by the original's data index.
- **Spec file:** doc/ufopaedia-spec.md, sections 1-2 (from the fork's doc/ufopaedia-spec.md)
- **Test:** tests/test_og_ufopaedia.cpp, only checkSections, checkEntries (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/bio-transport-page: Ufopaedia: Bio-Transport Module page open from the start

- **Fork commits:** 6289a3a0
- **Scope:** Remove the research dependency of `PAEDIAENTRY_BIO_TRANSPORT_MODULE` in `data/common_patch/gamestate/ufopaedia_entries.xml`.
- **Spec file:** doc/ufopaedia-spec.md, section 4
- **Test:** tests/test_og_ufopaedia.cpp, only checkBioTransport (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (the fork's file differs from upstream only in an unrelated title)
- **Depends on:** none
- **Status:** candidate, not opened.

### pr/og-ufopaedia-infiltration: Ufopaedia: alien infiltration potential on building pages

- **Fork commits:** 59193bbb
- **Scope:** `UfopaediaEntry::getBuildingFunction` and `getInfiltrationPotential`; the building page shows "Alien infiltration potential: " and Very low .. Very high.
- **Spec file:** doc/ufopaedia-spec.md, section 3.5
- **Test:** tests/test_og_ufopaedia.cpp, only checkBuildings (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's
- **Depends on:** none (context conflicts only with pr/og-ufopaedia-order in ufopaedia.h/.cpp)
- **Status:** candidate, not opened.

### pr/og-ufopaedia-armour: Ufopaedia: armour pages show the set's weight and protection

- **Fork commits:** 47de4f37
- **Scope:** `UfopaediaEntry::getArmourSet`; armour pages show the set's total weight, a Protection line and each piece's armour; equipment pages drop the Storage line.
- **Spec file:** doc/ufopaedia-spec.md, section 3.3
- **Test:** tests/test_og_ufopaedia.cpp, only checkArmour (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's
- **Depends on:** none (context conflicts only with the two candidates above)
- **Status:** candidate, not opened.

### pr/og-ufopaedia-vequipment: Ufopaedia: vehicle equipment lines as in the original

- **Fork commits:** 75cf2d45
- **Scope:** Centred Cloaks Craft / Teleports / Dimension shifts lines, "Aliens Held", no Storage line; `data_id` for the Dimension Shifter entry.
- **Spec file:** doc/ufopaedia-spec.md, section 3.2
- **Test:** tests/test_og_ufopaedia.cpp, only checkVehicleEquipment (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's
- **Depends on:** none
- **Status:** candidate, not opened.

### pr/og-ufopaedia-layout: Ufopaedia: stat lines at the original's height

- **Fork commits:** e91c9ba9
- **Scope:** First stat line at y 72 (vehicles) or 80 (facilities, equipment), values ending at x 600 (`data/forms/ufopaedia.form`), text one empty line below.
- **Spec file:** doc/ufopaedia-spec.md, section 3 (table)
- **Test:** none: layout only, checked with screenshots
- **Upstream code:** same as the fork's
- **Depends on:** none
- **Status:** candidate, not opened.

### pr/og-service-improvement: Service record: Improvement percentage

- **Fork commits:** a84d07ab
- **Scope:** `Agent::getImprovement`; `AgentSheet::displayHistory` shows Days service / Missions / Kills / Improvement and centres the medals (`data/forms/sheet_agent_history.form`).
- **Spec file:** doc/agent-screens-spec.md, section 1
- **Test:** tests/test_og_ufopaedia.cpp, only checkImprovement (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (agent.h/.cpp differ from upstream elsewhere; the added function is self-contained)
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/overloaded-agents-move: Battle: overloaded agents can still move

- **Fork commits:** c2cdb83e (code and test only)
- **Scope:** Drop the `overEncumbred` check from `BattleUnit::canMove`.
- **Spec file:** doc/agent-screens-spec.md, section 2
- **Test:** tests/test_og_encumbrance.cpp (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's
- **Depends on:** none
- **Status:** candidate, not opened.

### pr/og-assign-colours: Assign screen: show selection by name colour, not boxes

- **Fork commits:** 046d3d71
- **Scope:** `AgentAssignment` draws agent and craft names in the original's selected / not
  selected colours and base and building names in its header colour (copies of the font palette),
  and no longer draws boxes; `Label::setPalette` added. Closes upstream issue #1201.
- **Spec file:** doc/agent-screens-spec.md, section 5
- **Test:** none: drawing only, checked with screenshots
- **Upstream code:** same as the fork's
- **Depends on:** none
- **Status:** candidate, not opened.

### pr/og-equipment-panel: Equipment screen: the original's item panel and armour slots

- **Fork commits:** fb1e8e68
- **Scope:** `AEquipmentSheet` shows the original's lines (no Storage, type armour, fire rate
  1000 / reload, range / 16, rounds left, clip lines, researched clips, turn rate); the FULL
  layout's armour slots take the original's rectangles. Could be split into the panel and the
  slots.
- **Spec file:** doc/agent-screens-spec.md, section 6
- **Test:** tests/test_og_agent_slots.cpp (upstream: add to TEST_LIST or a test_serialize-style
  block until ci/auto-register-tests merges); the panel is checked with screenshots
- **Upstream code:** same for the sheet; upstream's `extract_agent_types.cpp` differs elsewhere
  but has the same slot code
- **Depends on:** none
- **Status:** candidate, not opened.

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
- **Status:** candidate, not opened. Fork commit 64b80f91 adds the original's fall law and speed
  unit to it (see pr/og-falling-law below; they can go up together).

### pr/og-destroyed-items: Destroyed items go off as in the original

- **Fork commits:** 94f27074
- **Scope:** an item destroyed by a blast, fire, the entropy enzyme or a used-up shield follows the
  original's item removal: grenades and mines go off one time in three at full and one time in
  three with doubled falloff; each round of a gun or clip fires a stray shot (no firer) one time
  in nine; six items have a blast of their own, extracted from item fields +0x0F / +0x10
  (`destroyed_blast_power`, `destroyed_blast_depletion`). This is what `PayloadExplosion` turns
  on. Projectiles with no firer are made safe (`Projectile` constructor, `handleProjectileHit`,
  the interrupt chance).
- **Spec file:** `doc/destroyed-items-spec.md`, from section 5.1 and bug 7.10 of
  `doc/explosions-and-hazards-spec.md`; the PayloadExplosion entry of `doc/openapoc-extras.md`.
- **Test:** `checkDestroyedItems` in `tests/test_og_hazards.cpp`, moved to
  `test_og_destroyed_items.cpp`.
- **Upstream code:** `AEquipment::explode` and `BattleItem::applyDamage` are the same as the fork's
  before this change; the callers in `battleexplosion.cpp` and `battlehazard.cpp` only exist with
  pr/og-explosions-and-hazards (upstream: the item loops of `BattleExplosion::damage` and
  `BattleHazard::applyEffect`). The enzyme and shield hunks of `battleunit.cpp` apply by hand.
- **Depends on:** pr/og-item-fire-resist (same extractor struct); none for the rule itself.
- **Status:** candidate, not opened.

### pr/og-instant-explosion-default: InstantExplosionDamage off by default

- **Fork commits:** f0e86388
- **Scope:** the option's default goes from on to off; with the original's blast model it only
  skips the original's delay of (P / D) / 2 x 2 + 11 ticks.
- **Spec file:** none; the InstantExplosionDamage entry of `doc/openapoc-extras.md`.
- **Test:** the option line of `tests/test_og_option_defaults.cpp`.
- **Upstream code:** one line in `framework/options.cpp`. Without
  pr/og-explosions-and-hazards the option still chooses between OpenApoc's two growing blasts, so
  upstream should only take it after that candidate.
- **Depends on:** pr/og-explosions-and-hazards.
- **Status:** candidate, not opened.

### pr/og-hazard-flicker: Hazard pictures flicker in turn-based play

- **Fork commits:** e6fbd140
- **Scope:** in turn-based play a hazard frame above 0 is drawn one lower half of the time, a new
  choice per tile every 72 original ticks (display only, no save change).
- **Spec file:** section 3.7 and bug 7.11 of `doc/explosions-and-hazards-spec.md`.
- **Test:** `checkFlicker` in `tests/test_og_hazards.cpp`.
- **Upstream code:** upstream's `BattleHazard::getFrame` picks frames by lifetime; the flicker
  would go into it the same way, keyed on `Battle::mode`.
- **Depends on:** pr/og-explosions-and-hazards (the frame rule it modifies).
- **Status:** candidate, not opened.

### pr/og-popper-trail: The popper's smoke trail

- **Fork commits:** adbd2c08
- **Scope:** a popper leaves 3 x its speed (speed stat / 8 rounded, 5..14; a half walking, a
  third prone) + random(10) smoke per tile, only while the player sees it; on the tile left in
  real time and on the tile entered in turn-based play.
- **Spec file:** section 3.8 and questions 8.7 / 8.8 of `doc/explosions-and-hazards-spec.md`.
- **Test:** the trail checks at the end of `checkUnits` in `tests/test_og_hazards.cpp`.
- **Upstream code:** `BattleUnit::setPosition`'s hazard spread is the same as the fork's before;
  upstream places a `BattleHazard` with a TTL there instead of `BattleHazardMap::addSmoke`.
- **Depends on:** pr/og-explosions-and-hazards (smoke rule).
- **Status:** candidate, not opened.

### pr/og-body-part-order: Body part numbers and natural armour order

- **Fork commits:** 7404e4ea
- **Scope:** the extractor reads agent type natural armour in the original's order (legs, body,
  left arm, right arm, head, sixth), which swaps the head and legs values and the arms for aliens;
  hazards and blasts pick random parts in that numbering; debris hits the body, or the head of a
  prone unit.
- **Spec file:** section 4.4 of `doc/explosions-and-hazards-spec.md`; also answers
  `doc/damage-spec.md` question 2.
- **Test:** `checkBodyParts` in `tests/test_og_hazards.cpp`, moved to `test_og_body_parts.cpp`.
- **Upstream code:** the extractor lines are the same as the fork's before; the debris line is
  upstream's flat-50 hit on the helmet (part of pr/og-falling-debris).
- **Depends on:** none for the armour order; pr/og-falling-debris for the debris part.
- **Status:** candidate, not opened.

### pr/og-falling-law: Falling parts fall and hit as in the original

- **Fork commits:** 64b80f91
- **Scope:** falling map parts accelerate by the original's 248 / 2048 voxels per tick per tick
  (OpenApoc's fell 22% faster); the debris damage speed is round(0.242 x the ticks fallen).
- **Spec file:** section 6.3 of `doc/explosions-and-hazards-spec.md`.
- **Test:** `checkDebris` in `tests/test_og_hazards.cpp`.
- **Upstream code:** `BattleMapPart::updateFalling` is the same; the debris speed needs
  pr/og-falling-debris.
- **Depends on:** pr/og-falling-debris.
- **Status:** candidate, not opened.

### pr/og-burning-picture: The burning picture on units

- **Fork commits:** 405ccea6
- **Scope:** a burning unit shows frame 3 - burning / 25 (0..3) of the burning picture; OpenApoc
  drew 4 x burning / 256.
- **Spec file:** section 4.2 of `doc/explosions-and-hazards-spec.md`.
- **Test:** the burning frame checks in `checkUnits` of `tests/test_og_hazards.cpp`.
- **Upstream code:** `TileObjectBattleUnit::draw` is the same, but upstream draws by
  `fireDebuffTicksRemaining`, a time counter, not the original's burning value, so this needs
  pr/og-explosions-and-hazards.
- **Depends on:** pr/og-explosions-and-hazards.
- **Status:** candidate, not opened.

## Option defaults and extras

<!-- lane: options. Entries below this line. -->

### pr/og-raid-attitude: Raiding a building makes its owner hostile, as in the original

- **Fork commits:** b266b9d2 Raids drop the owner's attitude to -60, as in the original
- **Scope:** when X-COM starts a raid, the owner's attitude to X-COM drops to -60 if it was
  higher, without ripple, and X-COM's own row follows; the `RaidHostileAction` mod (-100) is
  unchanged.
- **Spec file:** doc/raid-attitude-spec.md, from organisations-spec.md section 4, paragraph "X-COM's
  raid (settled 2026-12-24)".
- **Test:** tests/test_og_raid_attitude.cpp (upstream: a test_serialize-style block until
  ci/auto-register-tests merges)
- **Upstream code:** differs: upstream has no `Organisation::mirrorPlayerRelations`; it mirrors X-COM's
  row inside `adjustRelationTo`. Write `raidedByPlayer` to set the owner's relation and copy it into
  X-COM's row directly. `buildingscreen.cpp`'s raid block is the same.
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-vanilla-defaults: Default the rule-changing options to the original's behaviour

- **Fork commits:** b0a1cd0e Options: rule-changing options default to the original
- **Scope:** `framework/options.cpp` only: 22 `OpenApoc.NewFeature` defaults from on to off
  (everything the fork changed except the fork-only `ATVUFOMission`), and the comment above them.
- **Spec file:** doc/openapoc-extras.md as is (one entry per option: what it does, what the
  original does, the question to ask); drop the city-extras section, which is fork work.
- **Test:** tests/test_og_option_defaults.cpp without the `ATVUFOMission` line and the reset part
  (upstream: add to `TEST_LIST`; it needs no game state).
- **Upstream code:** the same defaults as the fork had. Likely debated: upstream may prefer its
  own defaults. Fallback: offer the same values as a "vanilla" preset button in More Options (where
  upstream still has the "TODO: Implement vanilla mode" list), built on pr/options-reset-defaults.
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/options-reset-defaults: More Options "Reset to defaults" button

- **Fork commits:** 48d2c54a More Options: reset to defaults
- **Scope:** `ConfigFile::resetToDefault(key)`; a "Reset to defaults" button in More Options that
  resets every option on the screen except the mouse grab; removes the unused vanilla-mode list and
  the commented-out toggle in `moreoptions.form`.
- **Spec file:** none; the description explains that options shown in More Options are written to
  the settings file when it closes, so default changes never reach existing players without it.
- **Test:** the reset part of tests/test_og_option_defaults.cpp as its own test_config_reset.cpp
  (add to `TEST_LIST`).
- **Upstream code:** differs in `framework/configfile.cpp`: upstream still parses with
  boost::program_options; `resetToDefault` must read the default from the option description
  (`po::option_description::semantic()->apply_default`) or keep its own map of defaults filled in
  `addOptionTyped`. `moreoptions.cpp` and the form are the same.
- **Depends on:** none.
- **Status:** candidate, not opened.
