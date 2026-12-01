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
| [first-infestation-spec.md](first-infestation-spec.md) | How the first aliens reach the city, UFO stock and incursion choice, infiltration deposits, hourly alien growth and movement, battle spawn limits |
| [combat-experience-spec.md](combat-experience-spec.md) | How agents gain stats from combat |

## Known differences in OpenApoc

Found while writing the specs; not fixed yet unless noted.

### Alien infestation (see first-infestation-spec.md)

- OpenApoc seeds one random building with a brainsucker and an anthropod at new game
  (`GameState::startGame`, counts from `tools/extractors/extract_agent_types.cpp`). The original
  seeds nothing: the first aliens arrive with the first incursion, 3 infiltrating Scouts on the
  evening of day 1.
- Hourly movement: the original needs at least 3 aliens moving, uses one shared bonus roll for all
  species, picks targets in a square of +/-14 tiles, and runs the movement check after each species
  of an infiltration deposit. OpenApoc moves groups of 1-2, rolls per species, uses a diamond-shaped
  area and runs the check once per deposit.
- Micronoids: the original turns them into brainsuckers at 20% per hour and spawns them as
  brainsuckers in battle. OpenApoc never changes them.
- Queenspawn: in the original each lays one egg per hour. OpenApoc does not model it.
- `GameState::startGame` building pick: the retry loop's give-up condition is inverted, so it never
  ends if it keeps hitting hostile owners.

### Combat experience (see combat-experience-spec.md)

- See the spec's "Comparison with OpenApoc" section (`BattleUnit::processExperience`).
