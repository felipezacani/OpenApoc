# Plan: make the first mission (and later ones) match the original game

An implementation plan built on [first-infestation-spec.md](first-infestation-spec.md). It says what
to change in OpenApoc, in what order, and what reverse engineering is still missing. Follow the
clean-room rules in [reverse-engineering/README.md](reverse-engineering/README.md): code is written
only from the specs in this directory.

Written 2026-12-02 against fork `master` @ b95c9005. Line numbers drift, so search for the function
names.

## What the first mission is in the original

From the spec, a new game plays out like this:

1. 12:00 day 1: no building holds aliens. The alien stock is 9 Probes and 9 Scouts.
2. Between 22:00 and 00:00 the first incursion fires. It is always the same wave: 3 Scouts
   infiltrating, escorted by 2 Probes.
3. Each Scout picks, when it spawns, a random building within 30 tiles (20 diagonally) of its gate
   that is at least 10% intact, whoever owns it.
4. On arrival a Scout puts 3 eggs, 2 brainsuckers, 2 multiworms, 1 anthropod and 5 spitters into the
   building, species by species, and runs the movement check after each species. If the building is
   the player's base, a base defence starts instead.
5. Every hour the aliens grow (eggs into multiworms, multiworms into hyperworms, brainsuckers
   infiltrate the owner and die, and so on) and may spread to buildings within 14 tiles.
6. Every few hours on average the game examines each building and may raise an alert (spec
   section 9; about 8 hours for one fresh Scout load on a medium-weight building)
   and raids it. Up to 36 aliens spawn; the rest stay in the building.

So the first mission is normally a raid on one of up to three buildings near a gate, holding a mix
of eggs, worms, spitters, an anthropod and brainsuckers. Or, rarely, a base defence. OpenApoc instead
gives a building with 1 brainsucker and 1 anthropod at game start, and the brainsucker usually dies
before the player gets there. That's the lone alien the user saw.

## Ground rules for the work

- Reverse engineering (Phase 1) is finished before any code changes (Phase 2): several steps
  depend on its answers.
- One branch for the city-side work (suggested `feat/og-alien-lifecycle`), one commit per step
  below, so each rule can be reviewed and reverted on its own.
- Replace OpenApoc's behaviour with the original's. No config toggles, unless the original has a
  bug that "vanilla" should not copy (see the combat speed bug in combat-experience-spec.md).
- New state that must survive a save (e.g. the takeover cycle index) goes into `GameState` and its
  serialisation (`game/state/gamestate_serialize.xml`). Old saves must still load: give each new
  field a sensible default.
- The original's RNG returns `0..n` inclusive. Use `randBoundsInclusive(rng, 0, n)` wherever the
  spec says `random(n)`. A `random(100) < 20` check is a 20/101 chance; keep it that way.
- Species order matters in several rules (deposit, battle spawn). OpenApoc's crew maps are keyed by
  `StateRef<AgentType>`, so they iterate by id, not by species. Add one shared list of the 14
  alien `AgentType` ids in the spec's species order and iterate over it.
- After each step, update the "Known differences" list in [README.md](README.md). Any question that
  comes up goes into the spec's "Open questions".

## Phase 1: reverse engineering the first mission still needs

Do these before any code changes, in this order. Each one ends with a spec update, not code.
Phase 2 starts when every item has an answer in the spec, or is written up there as not
found with what was tried.

- **A. Detection of infested buildings.** Done 2026-12-02: spec section 9; differences in the
  README. Notes kept for reference: this decides when the first mission becomes available.
  OpenApoc's `Building::detect` (per-difficulty attempt interval, `100 / (count + 1)` spotting
  roll, function weight minus 2 x difficulty, halved for allied/hostile/taken-over owners) has no
  cited source. Start from the "aliens detected" message string or the building table's
  `+0xD4..+0xE1` readers that are not growth, movement, deposit or battle spawn.
- **B. Base defence from an infiltrating UFO.** Done 2026-12-02: the UFO type's deposit crew
  without eggs, chrysalises and queenspawn; the building's aliens are not used (spec 4, "Base
  defence started by a UFO"). Was: which aliens attack: the deposit crew, the
  downed-UFO crew, or something else. Start at `0xAC08C` and its caller in `0x3A910`.
- **C. Battle outcome back to the city.** Done 2026-12-02: survivors vanish, leftovers move next
  door, the owner pays for D (spec 11). Was: what the original does with surviving or retreated
  aliens, with the building's remaining counts after a win or a loss, and with score. Start at
  the city's after-battle readers (`0xB1DC0`, `scenario/unitr.dat`) and look for a similar file
  carrying alien results.
- **D. Growth within one pass.** Done 2026-12-02: yes, counts change in place in species order
  (spec 5). Was: does an alien produced earlier in the hourly pass (e.g. a
  multiworm from an egg) roll again in the same hour? Read the order of reads and writes in
  `0x6F3A8`.
- **E. Movement into the player's base building.** Done 2026-12-02: no base defence; the base may
  become known to the aliens (spec 6 and 10). Was: does `0x6F7F8` start a base defence, or treat it
  like any building?
- **F. City map choice.** Done 2026-12-02: the original uses map difficulty + 1, as OpenApoc
  does (spec section 1). Was: OpenApoc ties city map N to difficulty N; a walkthrough says the
  original picks at random. Look at `0xB94C0` / `0x14854` where `UFODATA\%s.BLD` is formatted.
- **G. Data checks.** Done 2026-12-02: infiltration speeds come from the same tables; UFO data
  differences listed in the README (`tools/ufo_tables.py`). Was: dump the original tables with `readva.py` and compare them with OpenApoc's
  data, writing any difference into the README:
  - brainsucker infiltration: `0xE0D48` (building function) and `0xE0E0C` (organisation) against
    the extractor's `BuildingFunction::infiltrationSpeed` and `Organisation::infiltrationSpeed`
    (growth does not use the species table `0xF3D78`; check what does, and that OpenApoc's
    `growthInfiltration` is 1 for brainsuckers and 0 for the rest);
  - incursions: `0xF396C` caps, `0xF3980` production, `0xF3AC0` categories, `0xDC758` waves against
    `ufo_growth_lists.xml`, `ufo_mission_preference.xml` and `ufo_incursions.xml` in
    `data/common_patch/gamestate/`. Week 1 (9 Probes, 9 Scouts, caps 15/15) and the
    infiltration-only weeks already match.

## Phase 2: city changes

Starts after Phase 1. Where a step below depends on a Phase 1 item, that item's answer
decides the step. In order of impact on the first mission:

### 2.1 Stop seeding a building at new game (spec 1)

- `GameState::startGame`: delete the "Add aliens into random building" block. It also takes away the
  never-ending retry loop.
- `GameState::fillPlayerStartingProperty` skips `initialInfiltration` buildings. That becomes a no-op;
  leave the flag alone (it is serialised) unless removing it is trivial.
- `initial_aliens` (from `tools/extractors/extract_agent_types.cpp`) becomes unused. Leave the
  extractor data for now; a later cleanup can drop it.
- Check: a new game has `current_crew` empty in every building.

### 2.2 Infiltration target choice (spec 4, "Infiltration target")

- Today `VehicleMission::acquireTargetBuilding` picks any building with an intact tile within
  `|dx| + |dy| <= 30` of the UFO's current position, lazily, when the mission first updates. It is
  shared with `AttackBuilding`, which must keep its current behaviour.
- New rule for infiltration only:
  - choose when the UFO spawns at its gate, from the gate position (in `GameState::invasion`, right
    after `enterDimensionGate`, pass the building to `infiltrateOrSubvertBuilding`);
  - candidates: building centre at distance `2 * max(|dx|, |dy|) + min(|dx|, |dy|) < 61`, any owner;
  - at least 10% intact: (current intact structure) x 10 >= original structure. OpenApoc has
    `Building::countActiveTiles()`; an original-tile count (from `City::initial_tiles` within the
    bounds) gives the other side. Counting tiles rather than structure points is an approximation;
    note it in the README;
  - pick: give each candidate `random(100)` in building order, keep the first highest. That is
    cheap to copy exactly, so copy it;
  - no candidate: no mission (OpenApoc's fallback flight is fine until open question 2 is answered).
- Subversion (code 5 in the original) has its own target rule that is not specified yet (Phase 3).
  Leave it on the old code path.

### 2.3 Deposit (spec 4)

- In the `InfiltrateSubvert` mission, `missionCounter` 1, non-subvert branch:
  - add the deposit crew species by species in species order, cap each count at 100, and call
    `alienMovement` after each species (today: everything at once, no cap, one movement check);
  - if the target holds the player's base: do **not** deposit, start a base defence. Which aliens
    fight that battle is the UFO type's deposit crew minus eggs, chrysalises and queenspawn,
    spawned from the UFO's crew table, not from the building (spec 4). The building's counts do
    not change. Pass the UFO's type to `BattleMap::createBattle` instead of using `current_crew`.

### 2.4 Hourly growth (spec 5)

`Building::alienGrowth`, called hourly from `City::updateInfiltration`:

- Order: the original runs growth for every building, then movement for every building.
  OpenApoc moves first, then grows, building by building. Split it into two loops in
  `City::updateInfiltration`.
- Micronoid: growth chance 20, becomes 1 brainsucker (extractor: `UNIT_TYPE_MICRONOID` has 0 and no
  options).
- Queenspawn: after the species pass, add one egg per queenspawn.
- Chrysalis roll: `random(100)` is 0..100 in the original; OpenApoc uses `randBoundsExclusive(0,
  100)`, i.e. 0..99. Popper odds change from 20/100 to 21/101.
- Brainsucker infiltration already matches (same tables, same formula).
- Apply each species' change to `current_crew` immediately, iterating in species order, so new
  aliens roll again later in the same pass (spec 5). Don't copy the byte wrap-around: cap at 255
  or leave ints uncapped, and note it in the README.

### 2.5 Hourly movement (spec 6)

Rewrite `Building::alienMovement`:

- one `random(30)` bonus roll shared by every species; moving = count x (percent + bonus) / 100,
  floored (OpenApoc rolls per species and clamps at 100);
- nothing moves if fewer than 3 aliens in total would move (OpenApoc: fewer than 1);
- candidates: up to 15 other buildings, at least 10% intact (reuse 2.2's check), centres within 14
  tiles on both x and y (OpenApoc: diamond of 15, intact not checked);
- move chance `random(100) < 15 + 3 x total`, +20 if the **source** building's owner is taken over or
  Allied (relation >= 75) with the aliens (OpenApoc: target owner, Friendly or better);
- moving into a building with the player's base: no base defence. Add a "known to the aliens"
  flag to `Base` (saved), set with `random(100) < 5 x total moved`; also set by a deposit
  (`random(100) < 5`). The attack-base UFO mission that uses it is Phase 3.

### 2.6 Battle spawn from a building (spec 7)

`BattleMap::createBattle` (`game/state/rules/battle/battlemap.cpp`):

- today it copies the whole `current_crew`, clears the building and spawns up to 36, so anything
  beyond 36 is lost;
- new: convert micronoids to brainsuckers, spawn species by species in species order while the
  battle has fewer than 60 units and fewer than 36 aliens, and take only what was spawned out of
  the building. The rest stay.
- End of battle (`battle.cpp`, "If non-alien building - aliens get back in", and the retreat
  code that puts aliens in the closest building): drop both; surviving aliens vanish. Then move
  every alien left in the building to one movement target, all at once, with the known-base
  chance (spec 11, 10). Clear the building's detection state.
- Funds and relation change for the battle value D: compare with what OpenApoc's battle end
  already does before changing anything, once D is identified.

### 2.7 Organisation takeover (spec 8)

`GameState::updateEndOfFiveMinutes` and `Organisation::takeOver`:

- today every organisation is checked every 125 minutes with `random(0..199) < infiltration`, which
  can take over an organisation well below 100 infiltration;
- new: every 5 minutes check one organisation, cycling an index 2..61 (only 2..26 are real, so each
  is checked every 5 hours); chance `random(100) < infiltration - 100`. Keep the index in
  `GameState` and save it. Map the original's organisation indices to OpenApoc ids through the
  extractor's organisation order;
- the effects on takeover already match. `militarized = true` is OpenApoc-only; keep it.

### 2.8 Incursion timer and wave choice (spec 2, 3)

- First timer (10 h + up to 2 h) already matches.
- Timer after each attempt: OpenApoc uses 24 h + 0..72 h (24-96 h). The original uses
  24 h + `random(2820)` minutes + `random(3600)` seconds (24 to about 72 h). Fix in
  `GameState::invasion`.
- Fix the XML to match the original's tables (numbers only, which is allowed): add
  `UFO_MISSION_PREFERENCE_13`, fix week 14, the counts in I9, A5, A7 and S8, and give wave 2 the
  priority that puts it before waves 3 and 4 (renumber I3..I5). Re-run
  `doc/reverse-engineering/tools/ufo_tables.py` until every wave maps to its incursion in order.
  Code 5 = Attack, 8 = Subversion, 10 = Overspawn.
- The original picks a category from a 20-week x 10-column table, then the first affordable wave
  in that category's range. OpenApoc picks a mission type from a per-week list, then the
  lowest-priority affordable incursion of that type. These are the same if the XML mirrors the
  tables and categories map one-to-one to mission types. The mapping for codes 5, 8, 10 is Phase 3.

### 2.9 Detection (spec 9)

`Building::updateDetection` and `Building::detect`:

- drop the `100 / (count + 1)` spotting roll; pick the reported species as the spec says, and pass
  it to the alert;
- drop forced detection (`firstDetection`, player-owned buildings) and the base defence started
  from `detect`. Keep the `firstDetection` field for old saves;
- halve once for (allied with aliens) or else (relation to the player <= -50), and again if taken
  over; final roll `randBoundsInclusive(0, 100) < V - 10`;
- micronoid detection weight 0 (extractor);
- schedule: a round-robin cursor over the city's buildings, 5 per 5 minutes, stopping after a
  detection, instead of per-building timers. Keep the cursor in `GameState` and save it. Add the
  day-one x100 boost too; it costs one line;
- cooldown (6 h) and score (-30) already match.

## Phase 3: later missions

The first weeks only use infiltration (category 3). From week 5 on, other mission codes appear.

- Target rules for mission codes 5, 8 and 10 (`0x70E6C`, `0x702E4`, `0x70A2C`), the per-gate
  building for code 5 (`0x6CFB4`), and which OpenApoc `PrimaryMission` each code is
  (Subversion, Attack, Overspawn). Then wire them in `GameState::invasion`.
- What a UFO with no target does (`0x3B724`), and whether a UFO that returns to the alien dimension
  goes back into the stock. OpenApoc counts UFOs physically present in `CITYMAP_ALIEN`, so a
  returning UFO is available again; the original keeps a counter.
- Mission type 2 (attack a known X-COM base, target rule `0x702E4`): which incursion code gives it,
  and the rest of its target rule. `0xE0CC0` (all bases known, forces category 2) is never set by
  code in v1.0, so it can be ignored unless the save format restores it.
- `0xF3C78`: set after winning an alien-dimension building mission of building function 7; find what reads it.
- Raids on alien-dimension buildings: `crew_alien_building` (`0x130500`) row layout.
- Combat experience: implement the differences in combat-experience-spec.md once its open
  questions 1 and 3 are answered (accuracy XP per event; the speed bug in v1.0 vs the patched build).
- Battle AI (the lone alien walking straight at the soldiers) lives in TACP and has not been
  studied. With Phase 2 the first battle has a dozen or more aliens, which changes the feel more than
  any AI tweak. Look at the AI only after that.

## Checking the work

- **Unit tests** in `tests/` (the existing ones, e.g. `test_org_relations.cpp`, load a
  `GameState`): the target metric and the 10% check, the movement threshold and the source-owner
  bonus, the takeover chance at 100/101/200, and battle spawn leaving leftovers above 36.
- **Hand-worked examples from the spec** (recipe 7 in reverse-engineering/README.md): e.g. a Scout
  deposit into an empty building adds 13 aliens and runs movement 5 times; with 3 aliens moving and
  no bonus, the chance is 24/101.
- **Playtest checklist** for a new game, with a log line on each incursion, deposit, growth and
  movement:
  1. no infested building at 12:00 day 1;
  2. 3 Scouts and 2 Probes come out between 22:00 and 00:00;
  3. each Scout goes to a building within 30 tiles of its gate;
  4. buildings fill with eggs, worms and spitters, then spread to neighbours over the next hours;
  5. the first raid has well over two aliens, of several species, and those not spawned stay in
     the building;
  6. the next incursion comes 24-72 h later.
