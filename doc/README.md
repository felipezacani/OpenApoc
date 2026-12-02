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
- **Fixed (plan step 2.6).** Hourly movement: the original needs at least 3 aliens moving, uses one
  shared bonus roll for all species, picks among the first 15 intact buildings within +/-14 tiles,
  and gives the +20 bonus when the owner of the building the aliens leave is taken over or Allied
  (relation >= 75) with the aliens. OpenApoc moved groups of 1-2, rolled per species, used a
  diamond-shaped area without the intact check, and checked the target's owner (also at Friendly).
  `Building::alienMovement` and `Building::pickAlienMovementTarget` now follow the original.
- **Fixed (plan steps 2.5, 2.7).** Micronoids: the original turns them into brainsuckers at 20%
  per hour and spawns them as brainsuckers in battle. OpenApoc never changed them.
- **Fixed (plan step 2.5).** Queenspawn: in the original each lays one egg per hour. OpenApoc did
  not model it.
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
  It never starts a base defence. **Base defence part fixed (plan step 2.6):** OpenApoc no longer
  starts a base defence (or destroys an empty base) on such a move. The "known base" flag comes
  with the attack-base mission (plan Phase 3).
- **Fixed (plan step 2.5).** Hourly order: the original grows aliens in every building, then moves
  them, and only while the human city is the one being played. OpenApoc moved first, then grew,
  building by building, in every city.
- **Fixed (plan step 2.5).** Growth within one hour: the original updates counts species by
  species as it goes, so a multiworm hatched from an egg can grow again in the same hour (down to
  chrysalis and its products). OpenApoc applied all changes at the end. Not copied: the original
  lets counts wrap past 255 here; OpenApoc's counts are ints.
- **Fixed (plan step 2.5).** Chrysalis growth roll: `random(100)` is 0..100 in the original; OpenApoc
  rolled 0..99 (popper odds 21/101 vs 20/100).
- **Fixed (plan step 2.7).** After a battle: the original never puts surviving or retreated aliens
  back anywhere, after any battle, and after a battle at a human-city building it moves every
  alien left there to one neighbouring building, whatever the result, and clears the building's
  detection state (`Building::moveAllAliensAway`). OpenApoc put survivors back into the building
  and retreated aliens into the closest building. Still open: the original also charges the
  owner 50 x D funds and a relation drop for a battle value D that is not identified yet;
  OpenApoc's post-battle relation handling was not changed.
- **Fixed (plan step 2.7).** Battle spawn from a building: the original converts micronoids,
  spawns species by species in its order while there are fewer than 60 units and 36 aliens, and
  leaves the rest in the building. OpenApoc emptied the building and spawned up to 36 in agent-type
  id order, losing the rest (`BattleMap::pickBattleAliens`). UFO crash battles still spawn their
  crew the old way.
- **Fixed (plan step 2.9).** Incursion timer after each attempt: original 24 h + `random(2820)` min
  + `random(3600)` s (24 to about 72 h); OpenApoc used 24 h + 0..72 h (24-96 h). The first timer
  already matched.
- **Fixed (plan step 2.9).** UFO data (checked with `reverse-engineering/tools/ufo_tables.py`, which
  now reports no difference). `ufo_mission_preference.xml` had no week 13 (it fell back to the
  week-20 mix) and 3 Infiltration + 3 Overspawn in week 14 where the original has 4 + 2.
  `ufo_incursions.xml` had 1 assault ship in I9 (original 2), 2 bombers in A5 (3), 3 fast attack
  escorts in A7 (2) and 2 probes in S8 (3), and tried wave 2 after waves 3 and 4; I3..I5 are now
  waves 2..4 in order. None of this affected weeks 1-3.
- **Fixed (plan step 2.8).** Organisation takeover: the original checks one organisation slot every
  5 minutes in the human city (each organisation every 5 hours) with
  `random(100) < infiltration - 100`, so nothing below 101 is taken over. OpenApoc checked every
  organisation every 125 minutes with `random(0..199) < infiltration`, taking organisations over
  well below 100 (`GameState::updateTakeOverCheck`, `Organisation::takeOver`). The effects of a
  takeover already matched (OpenApoc also sets `militarized`).
- **Fixed (plan step 2.4).** Detection of infested buildings (spec section 9). OpenApoc had its
  own rule: a per-species spotting roll (50% for a lone alien), forced detection for the first
  detection of a game and for player-owned buildings (with a base defence for a base building),
  double halving for relations, a 0..99 final roll, micronoid weight 1 and per-building timers.
  It now follows the original: `GameState::updateAlienDetection` examines the next 5 human-city
  buildings every 5 minutes and stops after a detection, `Building::getDetectionValue` and
  `Building::detect` apply the value, halving, reported-species and final-roll rules, and the
  extractor gives micronoids weight 0 (needs re-extraction). Remaining differences: the alert
  does not show the reported species (OpenApoc's alert screen has no field for it), and a
  building's `detected` flag now stays set until a battle there or until its aliens are gone,
  like the original's per-building state, instead of clearing when the 6-hour cooldown ends.

Not fixed yet (also listed in the plan's Phase 3):

- OpenApoc has no overspawn alien type, so the original's species 12 is skipped wherever species are
  iterated (`AgentType::getAlienSpeciesOrder`). No first-mission rule involves overspawns.
- The alert screen does not show the species the detection reported.
- "10% intact" counts building tiles, where the original sums structure points; building centres
  come from OpenApoc's bounds and may differ from the original's by half a tile (spec open
  question).
- Attack, subversion and overspawn UFOs still choose targets by OpenApoc's own rules, and there is
  no "known to the aliens" flag on bases (spec 10). In the original the waves OpenApoc calls
  Subversion (code 8) are attacks on an X-COM base the aliens know about, not subversion; Attack
  waves (code 5) go for a building chosen per gate (spec 3).
- UFO crash battles still spawn their crew without the species order and the 60-unit cap (the
  original uses the same rule as for buildings, spec 7), and an X-COM base attacked while empty is
  still destroyed (the original's rule is unknown).
- The battle value D (owner's funds and relation after a battle, spec 11) is not applied.
- Alien UFO stock: OpenApoc uses the UFOs physically present in the alien city, the original a
  counter; whether a returning UFO counts again in the original is not known.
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
