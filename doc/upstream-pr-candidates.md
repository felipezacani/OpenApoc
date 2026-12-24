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

## Option defaults and extras

<!-- lane: options. Entries below this line. -->
