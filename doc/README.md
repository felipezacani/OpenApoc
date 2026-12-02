# Original game behaviour

Notes on how the original X-COM: Apocalypse (CD v1.0, June 1997, and the patched GOG build, which
behaves the same) behaves, for making OpenApoc match it.

These are clean-room write-ups: behaviour, rules, constants and timings described in our own words.
They contain no original code, decompiler output, disassembly or game data files, and none of that
should ever be added here. The reverse engineering behind them happens in a separate private
workspace.

## Specs

| File | Covers |
|---|---|
| [first-infestation-spec.md](first-infestation-spec.md) | The alien campaign in the city and its battles: the building seeded at new game (the first mission), UFO stock and incursions, infiltration targets and deposits, hourly growth and movement, detection, organisation takeover, battle set-up (who takes part, map size, deployment), what happens after a battle, known bases, and every use of difficulty. Starts with a one-page summary of the rules |
| [combat-experience-spec.md](combat-experience-spec.md) | How agents gain stats from combat |

## Plans

| File | Covers |
|---|---|
| [first-mission-plan.md](first-mission-plan.md) | Steps to make the first and later missions match the original: missing reverse engineering first, then city changes, then checks |

## Reverse engineering

[reverse-engineering/](reverse-engineering/README.md) explains how these specs are produced: workspace
setup from scratch, our tools, recipes that worked, pitfalls, and address maps of the city and battle
programs. Start there to continue the work.

## Known differences in OpenApoc

Found while writing the specs; not fixed yet unless noted.

### Alien infestation (see first-infestation-spec.md)

- First mission (corrected 2026-12-02): the original seeds one building, picked after the first
  base among those whose owner is not hostile to X-COM, with 1..difficulty/2+2 brainsuckers and
  1..difficulty/2+3 anthropods; its day-one detection boost gets it found within the hour.
  OpenApoc seeds the same way (`GameState::startGame`) but with too few aliens: its upper bounds
  (`tools/extractors/extract_agent_types.cpp`) are exclusive and one too low, giving 1 brainsucker
  and 1 anthropod at the two easiest levels. It also seeds before placing the base and avoids
  that building, and forces the first detection instead of the boost. (An earlier version of this
  list said the original seeds nothing; that was wrong.)
- Infiltration target: the original picks, at spawn, a random building near the UFO's gate within
  an octagon (30 tiles along an axis, 20 diagonally) that is at least 10% intact, whoever owns it.
  OpenApoc picks within a diamond (|dx| + |dy| <= 30) around the UFO's current position and accepts
  any building with an intact tile. In the original, a Scout that picks the player's base building
  starts a base defence instead of depositing, so the first mission can be a base defence; OpenApoc's
  handling of that case was not checked.
- Hourly movement: the original needs at least 3 aliens moving, uses one shared bonus roll for all
  species, picks targets in a square of +/-14 tiles, and runs the movement check after each species
  of an infiltration deposit. OpenApoc moves groups of 1-2, rolls per species, uses a diamond-shaped
  area and runs the check once per deposit.
- Movement bonus (+20): the original gives it when the owner of the building the aliens leave is
  taken over or Allied (relation >= 75) with the aliens. OpenApoc checks the owner of the building
  they move to, and also gives it at Friendly.
- Micronoids: the original turns them into brainsuckers at 20% per hour and spawns them as
  brainsuckers in battle. OpenApoc never changes them.
- Queenspawn: in the original each lays one egg per hour. OpenApoc does not model it.
- `GameState::startGame` building pick: the retry loop's give-up condition is inverted, so it never
  ends if it keeps hitting hostile owners.
- Infiltration deposit: the original adds the crew species by species, caps each count at 100 and
  runs movement after each species. OpenApoc adds everything at once, uncapped, and runs movement
  once. On the player's base building the original starts a base defence without depositing;
  OpenApoc deposits, then starts the defence (or destroys an empty base).
- Base defence started by a UFO: the original's attackers are the UFO type's deposit crew without
  eggs, chrysalises and queenspawn (10 aliens for a Scout), and the building's aliens are left
  alone. OpenApoc fights the building's whole alien count after adding the deposit, eggs included.
- Aliens moving into the player's base building: the original adds them and may mark the base as
  known to the aliens (`random(100) < 5 x moved`), which makes it a target for later attack UFOs.
  It never starts a base defence. OpenApoc starts a base defence (or destroys an empty base) on
  every such move. OpenApoc has no "known base" flag.
- Hourly order: the original grows aliens in every building, then moves them. OpenApoc moves first,
  then grows, building by building.
- Growth within one hour: the original updates counts species by species as it goes, so a
  multiworm hatched from an egg can grow again in the same hour (down to chrysalis and its
  products). OpenApoc applies all changes at the end, so nothing grows twice in one hour. The
  original also lets counts wrap past 255 here; OpenApoc's counts are ints.
- Chrysalis growth roll: `random(100)` is 0..100 in the original, 0..99 in OpenApoc (popper odds 21/101
  vs 20/100).
- After a battle at a building: the original never puts surviving aliens back, and moves every
  alien left in the building (those the spawn limits left out) to one neighbouring building,
  whatever the result. OpenApoc puts survivors back into the building (or the closest building if
  they retreated) and moves nothing. The original also charges the owner 50 x D funds and a
  relation drop for a battle value D (not identified); OpenApoc's post-battle relation handling
  was not compared.
- Battle spawn: the original converts micronoids, spawns in species order while there are fewer than
  60 units and 36 aliens, and leaves the rest in the building. OpenApoc empties the building and
  spawns up to 36, so aliens beyond 36 are lost; spawn order follows agent type ids.
- Incursion timer after each attempt: original 24 h + `random(2820)` min + `random(3600)` s (24 to
  about 72 h); OpenApoc 24 h + 0..72 h (24-96 h). The first timer matches.
- UFO data (checked with `reverse-engineering/tools/ufo_tables.py`). Production and caps match.
  In `ufo_mission_preference.xml`, week 13 has no list (it falls back to the week-20 mix) and week 14
  has 3 Infiltration + 3 Overspawn where the original has 4 + 2. In `ufo_incursions.xml`, I9 has 1
  assault ship (original 2), A5 has 2 bombers (3), A7 has 3 fast attack escorts (2), S8 has 2 probes
  (3), and I5 (= wave 2) is ordered after I3 and I4, while the original tries wave 2 before
  waves 3 and 4. None of this affects weeks 1-3.
- Organisation takeover: the original checks one organisation every 5 minutes (each one every 5 hours)
  with `random(100) < infiltration - 100`, so nothing below 101 is taken over. OpenApoc checks every
  organisation every 125 minutes with `random(0..199) < infiltration`, so it can take over well below
  100. The effects of a takeover match (OpenApoc also sets `militarized`).
- Detection of infested buildings (spec section 9, `Building::detect`). The value formula, the
  function weights, the 6-hour cooldown and the -30 score match. Differences:
  - OpenApoc only goes ahead if a per-species roll of `100 / (count + 1)` passes at least once (50%
    for a lone alien). The original just picks a species to report, which fails at most 1 time in 101.
  - OpenApoc forces detection for the first detection of a game and for any player-owned building,
    and a detection in a player base starts a base defence. The original does none of this.
  - Halving: OpenApoc halves for an owner allied with the aliens and again for one hostile to the
    player. The original halves for only one of the two, and its hostile test is relation <= -50
    (OpenApoc: < -50).
  - Final roll 0..99 in OpenApoc, 0..100 in the original. Micronoid weight 1 vs 0.
  - Timing: OpenApoc checks each building on its own timer (70-110 minutes by difficulty, rounded
    from the original's building counts). The original walks the buildings 5 at a time every 5
    minutes and stops after a detection. Its day-one boost (x100 before 16:00 on day 1) is missing
    but never matters.
- Battle set-up in a building (spec 7, "Battle set-up"), compared 2026-12-02:
  - Map size: the original picks one of three sizes from a per-map table by headcount
    (non-civilians + civilians / 2: below 15, below 30, otherwise). OpenApoc ignores headcount.
    It starts from `max_battle_size` minus one chunk on the longer side and grows the map
    (+1, then +2 chunks on a random side) only until there are 4 enemy spawn tiles per enemy.
    The comment in `BattleMap::generateMap` already notes that the original's rule was not known.
  - Units that do not fit: the original removes them after four placement passes (an alien
    removed this way is lost). OpenApoc never removes a unit; it falls back to any free tile.
  - Spawn blocks: both use the same block data, weighted by priority. The original keeps enemies
    at least 6 tiles from the player's entrance edges and away from blocks another side already
    holds. OpenApoc instead makes enemy blocks visible from player blocks low priority.
  - Civilians: the original derives the count from the hour, the building's population and
    function, and the number of other units (at most 20). OpenApoc uses 75-125% of the civilian
    organisation's average guards (at most 20).
  - Raids: the original sets the owner's relation to -60 (if higher) and brings no aliens and no
    civilians; OpenApoc adds the building's aliens and changes relations only with the
    `RaidHostileAction` option.
  - Guards: same count formula (75-125% of the owner's average, at most 20). The original adds them
    when either side's relation is <= -50; OpenApoc only checks the owner's relation to X-COM, and
    with < -50.
- Difficulty (spec 12), found 2026-12-02:
  - The original scales the stats of every battle unit it creates except the Corporate Boss
    (aliens, guards, civilians) by difficulty: up to +16% health, speed, stamina and reactions,
    16% better aim and +64% natural armour at the hardest level. OpenApoc does not scale stats
    by difficulty at all.
  - Infiltration rises each hour by S / (42 - difficulty) in the original, so harder levels mean
    faster takeovers. `Organisation::updateInfiltration` divides by 41 and then subtracts
    difficulty every hour, which is the other way round.
  - Exterminating in a building with no aliens costs -(5 + difficulty) relation with the owner
    in the original (battle kind 0). OpenApoc already does this in the building screen's
    Exterminate button (an earlier version of this list wrongly said it did not). Difference: the
    original still fights if the owner is hostile, because guards are present.
  - Score-gated equipment: the original's soldier-item flags never change what aliens carry.
    Its UFO-equipment flags match OpenApoc's per-difficulty `scoreRequirement` on the UFO shields,
    cloaking field and teleporter, which use `craftShotDownUFO`. The fifth item, the Dimension
    Shifter, has no requirement in OpenApoc, but no UFO carries one. No difference in play.

Open questions that still need reverse engineering are listed at the end of each spec.

### Combat experience (see combat-experience-spec.md)

- See the spec's "Comparison with OpenApoc" section (`BattleUnit::processExperience`).
