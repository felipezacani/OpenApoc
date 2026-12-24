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

## Explosions, fire, smoke and gas

<!-- lane: hazards. Entries below this line. -->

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
