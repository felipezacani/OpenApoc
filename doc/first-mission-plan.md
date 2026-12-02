# Plan: make the first mission (and later ones) match the original game

An implementation plan built on [first-infestation-spec.md](first-infestation-spec.md). Phase 1
(reverse engineering) is done; Phase 2 lists the OpenApoc changes in order; Phase 3 is what later
missions still need. Follow the clean-room rules in
[reverse-engineering/README.md](reverse-engineering/README.md): code is written only from the specs
in this directory.

Written 2026-12-02; revised the same day after Phase 1 finished (fork `master` @ ef5ed606, code
unchanged since b95c9005). Line numbers drift, so search for the function names.

## What the first mission is in the original

1. 12:00 day 1: no building holds aliens. The alien stock is 9 Probes and 9 Scouts (spec 1, 2).
2. Between 22:00 and 00:00 the first incursion fires. It is always the same wave: 3 Scouts
   infiltrating, escorted by 2 Probes (spec 3).
3. Each Scout picks, when it spawns, a random building within 30 tiles (20 diagonally) of its gate
   that is at least 10% intact, whoever owns it (spec 4).
4. On arrival a Scout puts 3 eggs, 2 brainsuckers, 2 multiworms, 1 anthropod and 5 spitters into the
   building, species by species, running the movement check after each species. If the building
   holds the player's base it deposits nothing and a base defence starts instead, against 2
   brainsuckers, 2 multiworms, 1 anthropod and 5 spitters (spec 4).
5. Every hour the aliens grow, in place, so a new multiworm can grow again in the same hour
   (spec 5), and then may spread to buildings within 14 tiles (spec 6).
6. Every 68-109 minutes each building is examined for detection. With three fresh Scout loads the
   first alert usually comes 1-3 hours after the drop, around midnight to 03:00 on the first night
   (spec 9; measured in headless runs, see "Checking the work").
7. The player raids. Up to 36 aliens spawn. After the battle, won or lost, survivors vanish and any
   aliens left in the building move together to one neighbouring building (spec 7, 11).

OpenApoc instead seeds a building with 1 brainsucker and 1 anthropod at game start and forces the
first detection, so the first alert comes almost at once and the brainsucker has usually died by
then. That is the lone alien the user met.

## Ground rules for the work

- One branch for the city-side work (suggested `feat/og-alien-lifecycle`), one commit per step
  below, so each rule can be reviewed and reverted on its own.
- Replace OpenApoc's behaviour with the original's. No config toggles, unless the original has a
  bug that "vanilla" should not copy (see the combat speed bug in combat-experience-spec.md).
- New state that must survive a save goes into `GameState` (or the owning object) and
  `game/state/gamestate_serialize.xml`. Old saves must still load: give each new field a default.
- The original's RNG returns `0..n` inclusive. Use `randBoundsInclusive(rng, 0, n)` wherever the
  spec says `random(n)`. A `random(100) < 20` check is a 20/101 chance; keep it that way.
- Species order matters (deposit, growth, battle spawn). OpenApoc's crew maps are keyed by
  `StateRef<AgentType>` and iterate by id. Add one shared list of the alien `AgentType` ids in the
  spec's species order and iterate over it. OpenApoc has no Overspawn agent type, so the list has 13
  entries (species 12 skipped); no first-mission rule involves overspawns.
- Changes in `tools/extractors/` only reach the game after re-extracting the data (build with
  `EXTRACT_DATA=ON`, see the build notes). Say so in the commit message.
- After each step, update the "Known differences" list in [README.md](README.md). Any question that
  comes up goes into the spec's "Open questions".

## Phase 1: reverse engineering (done 2026-12-02)

| Item | Answer | Spec |
|---|---|---|
| A. Detection of infested buildings | Round-robin, 5 buildings per 5 minutes; value from species and function weights; no forced detection | 9 |
| B. Base defence from an infiltrating UFO | Attackers are the UFO's deposit crew minus eggs, chrysalises and queenspawn; building untouched | 4 |
| C. Battle outcome back to the city | Survivors vanish; leftovers move to one neighbour; owner pays for battle value D | 11 |
| D. Growth within one pass | In place, species order: new aliens can grow again in the same hour | 5 |
| E. Movement into the player's base building | No base defence; the base may become known to the aliens | 6, 10 |
| F. City map choice | Map = difficulty + 1, as OpenApoc does | 1 |
| G. Data checks | Infiltration speeds match; UFO XML has a few errors (README) | 2, 3 |

## Phase 2: city changes (done 2026-12-02)

Implemented on branch `feat/og-alien-lifecycle`, one commit per step (2.1 39f4373e ... 2.9
a5916e5e), each with its tests in `tests/test_alien_lifecycle.cpp` and its entry marked **Fixed** in
[README.md](README.md). Data changes: the extractor (micronoid growth and detection weight) needs a
re-extraction, which the normal build does; `data/common_patch/gamestate/ufo_*.xml` changed in 2.9.

In order of impact on the first mission, respecting dependencies (7 reuses 6's target rule).

### 2.1 No aliens at game start (spec 1)

- `GameState::startGame`: delete the "Add aliens into random building" block. That also removes the
  retry loop that can run forever.
- `GameState::fillPlayerStartingProperty` skips `initialInfiltration` buildings. Nothing sets the flag
  any more; leave the field (it is serialised).
- `initial_aliens` (from `tools/extractors/extract_agent_types.cpp`) becomes unused. Leave it; a later
  cleanup can drop it.
- Check: a new game has `current_crew` empty in every building.

### 2.2 Infiltration target choice (spec 4, "Infiltration target")

- Today `VehicleMission::acquireTargetBuilding` picks any building with an intact tile within
  `|dx| + |dy| <= 30` of the UFO's current position, lazily, when the mission first updates. It is
  shared with `AttackBuilding` and subversion, which keep their current behaviour (their original
  rules, codes 5 and 8, are Phase 3).
- New rule for infiltration only:
  - choose when the UFO spawns at its gate, from the gate position (in `GameState::invasion`, right
    after `enterDimensionGate`, pass the building to `infiltrateOrSubvertBuilding`);
  - candidates: building centre at distance `2 * max(|dx|, |dy|) + min(|dx|, |dy|) < 61`, any owner;
  - at least 10% intact: (current intact structure) x 10 >= original structure. Use
    `Building::countActiveTiles()` against an original-tile count (from `City::initial_tiles` within
    the bounds). Tiles instead of structure points is an approximation; note it in the README.
    Put the check in one `Building` function; 2.6 reuses it;
  - pick: give each candidate `random(100)` in building order, keep the first highest;
  - no candidate: no mission (OpenApoc's fallback flight stays; the original's is Phase 3).

### 2.3 Deposit and base defence by a UFO (spec 4)

- In the `InfiltrateSubvert` mission, `missionCounter` 1, non-subvert branch:
  - add the deposit crew species by species in species order, cap each count at 100, and call
    `alienMovement` after each species (today: everything at once, uncapped, one movement check);
  - if the target holds the player's base: deposit nothing and start a base defence whose attackers
    are the UFO type's `crew_deposit` minus eggs, chrysalises and queenspawn. Give
    `GameDefenseEvent` / `BattleMap::createBattle` that crew instead of the building's
    `current_crew`; the building's counts do not change.
  - An empty base: today OpenApoc destroys it. The original's rule is an open question; keep
    OpenApoc's behaviour and note it.

### 2.4 Detection (spec 9)

`Building::updateDetection` and `Building::detect`:

- drop the `100 / (count + 1)` spotting roll; pick the reported species as the spec says and pass it
  to the alert;
- drop forced detection (`firstDetection`, player-owned buildings) and the base defence started from
  `detect`. Keep the `firstDetection` field for old saves;
- halve once if the owner is allied with the aliens (relation >= 75), or else if its relation to the
  player is <= -50; halve again if taken over; final roll `randBoundsInclusive(0, 100) < V - 10`;
- micronoid detection weight 0 (extractor);
- schedule: a round-robin cursor over the human city's buildings, up to 5 per 5 minutes, stopping
  after a detection and skipping buildings on cooldown, instead of per-building timers. Run it after
  the takeover check. Keep the cursor in `GameState` and save it. Add the day-one x100 boost (one
  line);
- cooldown (6 h) and score (-30) already match.

### 2.5 Hourly growth (spec 5)

`Building::alienGrowth`, called hourly from `City::updateInfiltration`:

- order: growth for every building, then movement for every building (today movement runs first,
  building by building). Split into two loops in `City::updateInfiltration`;
- apply each species' change to `current_crew` immediately, iterating in species order, so new
  aliens roll again later in the same pass. Don't copy the byte wrap-around (ints, no cap); note it
  in the README;
- micronoid: growth chance 20, becomes 1 brainsucker (extractor);
- queenspawn: after the species pass, add one egg per queenspawn;
- chrysalis roll `randBoundsInclusive(0, 100)` (today 0..99);
- brainsucker infiltration already matches.

### 2.6 Hourly movement (spec 6)

Rewrite `Building::alienMovement`:

- one `random(30)` bonus roll shared by every species; moving = count x (percent + bonus) / 100,
  floored (today: a roll per species, clamped at 100);
- nothing moves if fewer than 3 aliens in total would move (today: fewer than 1);
- target: up to 15 other buildings at least 10% intact (2.2's check) with centres within 14 tiles on
  both x and y, one at random (today: diamond of 15, intact not checked). Make this a separate
  function; 2.7 reuses it;
- move chance `random(100) < 15 + 3 x total`, +20 if the **source** building's owner is taken over or
  Allied (relation >= 75) with the aliens (today: target owner, Friendly or better);
- moving into a building with the player's base: just move (today: base defence, or an empty base is
  destroyed). The "known base" flag this can set is only used by the attack-base mission, so it
  comes with that mission in Phase 3.

### 2.7 Battle spawn and aftermath (spec 7, 11)

`BattleMap::createBattle` (`game/state/rules/battle/battlemap.cpp`) and the end of battle in
`battle.cpp`:

- spawn: convert micronoids to brainsuckers, spawn species by species in species order while the
  battle has fewer than 60 units and fewer than 36 aliens, and take out of the building only what
  was spawned (today: the building is emptied and anything beyond 36 is lost);
- end of a battle at a building in the human city, won or lost: drop the code that puts surviving
  aliens back ("If non-alien building - aliens get back in") and the code that puts retreated aliens
  into the closest building; survivors vanish. Then move every alien left in the building, all
  together, to one target from 2.6's target function (no roll, no minimum). Clear the building's
  detection state (cooldown and detected flag);
- the owner's funds and relation change for battle value D waits until D is identified (Phase 3);
  don't change OpenApoc's current handling.

### 2.8 Organisation takeover (spec 8)

`GameState::updateEndOfFiveMinutes` and `Organisation::takeOver`:

- today every organisation is checked every 125 minutes with `random(0..199) < infiltration`, so
  organisations get taken over well below 100;
- new: every 5 minutes check one organisation, cycling an index 2..61 (only 2..26 are real, so each
  is checked every 5 hours); chance `random(100) < infiltration - 100`. Keep the index in
  `GameState` and save it. Map the original's organisation indices to OpenApoc ids through the
  extractor's organisation order;
- the effects on takeover already match. `militarized = true` is OpenApoc-only; keep it.

### 2.9 Incursion timer and data (spec 2, 3)

- First timer (10 h + up to 2 h) already matches.
- Timer after each attempt: 24 h + `random(2820)` minutes + `random(3600)` seconds (today
  24 h + 0..72 h). Fix in `GameState::invasion`.
- Fix the XML to match the original's tables: add `UFO_MISSION_PREFERENCE_13`, fix week 14, the counts
  in I9, A5, A7 and S8, and the order of I3..I5 so wave 2 comes before waves 3 and 4. Re-run
  `doc/reverse-engineering/tools/ufo_tables.py` until every wave maps to its incursion in order.
  This only matters from week 4 on.
- Wave choice already works like the original once the XML matches: category 1 = Attack (code 5),
  2 = Subversion (code 8), 5 = Overspawn (code 10), else Infiltration.

## Phase 3: later missions

The first three weeks only use infiltration. From week 4 on, other missions appear.

Left over from Phase 2 (also in the README's "Not fixed yet" list):

- Playtest the branch in the real game with the checklist below; only the automated tests and the
  headless run have checked it so far.
- The alert screen does not show the reported species (it has no field for it).
- "10% intact" counts building tiles; the original sums structure points. Building centres may be
  half a tile off (spec open question on x1 / y1).
- UFO crash battles still spawn their crew without the species order and the 60-unit cap; use
  `BattleMap::pickBattleAliens` for them too (the original uses the same rule, spec 7).
- An X-COM base attacked while nobody is in it is still destroyed; the original's rule is unknown.
- OpenApoc has no overspawn alien type; add one if a later rule needs it.

- Target rules (spec 3 has the code -> mission type -> rule mapping): code 5 (OpenApoc's Attack)
  uses the per-gate building precomputed by `0x6CFB4`; code 10 (Overspawn) uses `0x70E6C`. Work them
  out, then wire them in `GameState::invasion`.
- Code 8, which OpenApoc calls Subversion, is the original's attack on a known X-COM base (vehicle
  mission type 2, `0x702E4`). Work out the rest of that rule and what happens when no base is known,
  then implement it with the "known to the aliens" flag on `Base` and all its setters (spec 10).
  This probably replaces OpenApoc's subversion for these waves.
- What a UFO with no target does (`0x3B724`); whether a UFO returning to the alien dimension goes
  back into the stock (OpenApoc counts UFOs physically present in `CITYMAP_ALIEN`, the original
  keeps a counter; spec open question); what happens to a UFO after it starts a base defence (`0x59148`), and to a base
  with nobody in it.
- Battle aftermath details: what value D is, which player actions give battle kinds 0, 2, 3 and 4,
  and the base-defence loss path (`0xB3114`).
- `0xF3C78`: set after winning an alien-dimension building mission of building function 7; find what
  reads it. Raids on alien-dimension buildings: `crew_alien_building` (`0x130500`) row layout.
- Battle set-up (spec 7, "Battle set-up"): extract the original's per-map size table and choose
  the size by headcount in `BattleMap::generateMap`; use the original's civilian count and guard
  condition; decide whether to copy the original's spawn-block rules and the removal of units that
  do not fit (removal makes the game harder, but it is what the original does).
- Difficulty (spec 12): scale battle unit stats as the original does (`Agent::createAgent` for
  battle units, and units spawned during a battle); change `Organisation::updateInfiltration` to
  S / (42 - difficulty) with no subtraction of difficulty; add the -(5 + difficulty) relation
  penalty for raiding a building with no aliens; compare the equipment unlock flags with
  OpenApoc's equipment sets. The flags' category-3 score and their after-battle use are not
  analysed yet.
- Combat experience: implement the differences in combat-experience-spec.md once its open
  questions 1 and 3 are answered.
- Battle AI lives in TACP and has not been studied. With Phase 2 the first battle has a dozen or more
  aliens, which changes the feel more than any AI tweak. Look at the AI only after that.

## Checking the work

- **Unit tests** in `tests/` (existing ones such as `test_org_relations.cpp` load a `GameState`):
  the target metric and the 10% check; the movement threshold and the source-owner bonus; the
  takeover chance at 100, 101 and 200; detection value and halving; battle spawn leaving leftovers
  above 36 and the aftermath moving them.
- **Hand-worked examples from the spec** (recipe 7 in reverse-engineering/README.md):
  - a Scout deposit into an empty building adds 13 aliens and runs movement 5 times;
  - with 3 aliens moving and no bonus, the move chance is 24/101;
  - a fresh Scout load in a function-weight-100 building at difficulty 2 has V = 27, a 17/101 chance
    per examination;
  - a Scout attacking a base brings 10 aliens.
- **Headless run**: `test_alien_lifecycle`'s "first days" test starts a new game and runs the city
  for two days without the UI (5-minute turbo steps when allowed, 1-second steps while UFOs fly),
  checking the first wave's time and make-up and that no detection comes before the aliens. To
  measure something over many games, seed `state->rng` with different values in that test (that is
  how the detection timing in spec 9 was measured: 12 seeds).
- **Playtest checklist** for a new game, with a log line on each incursion, deposit, growth,
  movement and detection:
  1. no infested building at 12:00 day 1;
  2. 3 Scouts and 2 Probes come out between 22:00 and 00:00;
  3. each Scout goes to a building within 30 tiles of its gate;
  4. buildings fill with eggs, worms and spitters, then spread to neighbours over the next hours;
  5. the first alert comes after the aliens arrive, not at once (usually 1-3 hours later);
  6. the first raid has well over two aliens of several species; afterwards the building is empty
     or its leftovers have moved next door;
  7. the next incursion comes 24-72 h later.
