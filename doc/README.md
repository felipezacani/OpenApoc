# Original game behaviour

Notes on how the original X-COM: Apocalypse (CD v1.0, June 1997) behaves, for making OpenApoc
match it.

These are clean-room write-ups: behaviour, rules, constants and timings described in our own words.
They contain no original code, decompiler output, disassembly or game data files, and none of that
should ever be added here. The reverse engineering behind them happens in a separate private
workspace.

## Specs

| File | Covers |
|---|---|
| [first-infestation-spec.md](first-infestation-spec.md) | How the first aliens reach the city, UFO stock and incursion choice, infiltration targets and deposits, hourly alien growth and movement, battle spawn limits, organisation takeover |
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

Found while writing the specs; not fixed yet unless marked **Fixed** (with the plan step from
[first-mission-plan.md](first-mission-plan.md)).

### Alien infestation (see first-infestation-spec.md)

- **Fixed (plan step 2.1).** OpenApoc seeded one random building with a brainsucker and an
  anthropod at new game. Like the original, it now seeds nothing: the first aliens arrive with the
  first incursion, 3 infiltrating Scouts on the evening of day 1.
- **Fixed (plan step 2.2).** Infiltration target: the original picks, at spawn, a random building
  near the UFO's gate within an octagon (30 tiles along an axis, 20 diagonally) that is at least 10%
  intact, whoever owns it. OpenApoc picked within a diamond (|dx| + |dy| <= 30) and accepted any
  building with an intact tile; it now follows the original (`VehicleMission::pickInfiltrationTarget`,
  chosen right after the UFO leaves the gate). Remaining approximation: "10% intact" counts building
  tiles (`Building::isAtLeastTenPercentIntact`), where the original sums structure points. Attack
  and subversion targets still use OpenApoc's old rule (plan Phase 3).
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
- **Fixed (plan step 2.1, code removed).** `GameState::startGame` building pick: the retry loop's
  give-up condition was inverted, so it never ended if it kept hitting hostile owners.
- **Fixed (plan step 2.3).** Infiltration deposit: the original adds the crew species by species,
  caps each count at 100 and runs movement after each species; OpenApoc added everything at once,
  uncapped, and ran movement once. On the player's base building the original deposits nothing
  and starts a base defence; OpenApoc deposited and then started the defence. Both now follow the
  original (`VehicleMission::depositAliens`). An empty base is still destroyed, as before: the
  original's rule for that case is not known.
- **Fixed (plan step 2.3).** Base defence started by a UFO: the original's attackers are the UFO
  type's deposit crew without eggs, chrysalises and queenspawn (10 aliens for a Scout), and the
  building's aliens are left alone. OpenApoc fought the building's whole alien count; it now passes
  the UFO's crew to the battle (`VehicleMission::getBaseAttackers`, `GameDefenseEvent::attackers`).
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

Open questions that still need reverse engineering are listed at the end of each spec.

### Combat experience (see combat-experience-spec.md)

- See the spec's "Comparison with OpenApoc" section (`BattleUnit::processExperience`).
