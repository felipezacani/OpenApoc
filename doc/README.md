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

## Reverse engineering

[reverse-engineering/](reverse-engineering/README.md) explains how these specs are produced: workspace
setup from scratch, our tools, recipes that worked, pitfalls, and address maps of the city and battle
programs. Start there to continue the work.

## Known differences in OpenApoc

Found while writing the specs; not fixed yet unless noted.

### Alien infestation (see first-infestation-spec.md)

- OpenApoc seeds one random building with a brainsucker and an anthropod at new game
  (`GameState::startGame`, counts from `tools/extractors/extract_agent_types.cpp`). The original
  seeds nothing: the first aliens arrive with the first incursion, 3 infiltrating Scouts on the
  evening of day 1.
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
- Organisation takeover: OpenApoc has its own implementation (`Organisation::updateTakeOver`), not
  yet compared with the original's rule in the spec.

Open questions that still need reverse engineering are listed at the end of each spec.

### Combat experience (see combat-experience-spec.md)

- See the spec's "Comparison with OpenApoc" section (`BattleUnit::processExperience`).
