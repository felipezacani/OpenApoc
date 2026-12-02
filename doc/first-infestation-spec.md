# First infestation and alien life cycle: behaviour of the original game (CD v1.0)

Clean-room behaviour notes, written from analysis of the original executables. They contain no
original code, decompiler output or disassembly; the raw analysis artifacts stay in the private
reverse-engineering workspace and must not be copied into OpenApoc. Function and data addresses
refer to the city executable converted to ELF (code at 0x10000, data at 0xD0000), for re-checking
only.

## Source

- Build: X-COM: Apocalypse CD "XCOM APOC V1.00 25 June 1997".
  - `UFO2P.EXE` SHA-1 `6be861d611548f5a00b0b3bc49a82ed29d25fd4a`
- Analysed 2026-12-01 with Ghidra 12.0.4 headless on the `le2elf.py` conversion.
- Not checked against the patched Steam/GOG build.

## Terms

- Tick: 1/36 of a game second (the city clock counts 36 ticks per second).
- Species order used by every per-species table below: egg, brainsucker, multiworm, hyperworm,
  chrysalis, anthropod, skeletoid, spitter, popper, megaspawn, psimorph, queenspawn, overspawn,
  micronoid. This is the same order as OpenApoc's `CrewData`.
- `random(n)`: the game's RNG returns a uniformly distributed integer in `0..n` inclusive.
- A building record is 0xE2 bytes and is identical in memory and in `UFODATA/CITYMAPn.BLD`. Bytes
  0xD4..0xE1 are the building's alien counts, one unsigned byte per species, in the order above.

## 1. New game: no building starts infested

- The new-game routine (0xB94C0) loads the city map and its `.BLD` building file, initialises the
  alien side (0x6CDD0), sets the date to Tuesday 7 March 2084, week 1, 12:00:00, and runs one
  weekly UFO production step (see 2).
- No new-game step writes any building's alien counts. All five `CITYMAPn.BLD` files on the CD have
  zero aliens in every building (68, 78, 84, 96 and 109 buildings).
- The ways a building's alien counts change during the game are: a UFO
  infiltration deposit (4), hourly growth (5), hourly movement (6), and battle outcomes.
- Requirement: a new game SHALL start with no aliens in any city building. The first aliens in the
  city SHALL arrive with the first UFO incursion.

## 2. Alien UFO stock

- The alien side keeps a stock count for each of the 10 UFO types (index 0 = Probe, 1 = Scout, then
  upward; same order as the extractor's UFO crew tables). It is cleared at new game.
- Once per week (and once at new game, see 1) each type's stock grows by the production table entry
  for the current week (week index clamped to 0..15), then is capped:
  - Cap per type: 15, 15, 6, 6, 6, 6, 6, 6, 4, 2.
  - Week 1 production: 9 Probes, 9 Scouts, nothing else. Later weeks add larger types (table at
    data 0xF3980, 16 weeks x 10 types).
- So the first incursion of a new game draws on a stock of exactly 9 Probes and 9 Scouts.

## 3. Incursion timing and choice

- Timer at new game: 10 hours + `random(7200)` seconds (1,296,000 ticks + 36 x random(7200)). The
  game starts at 12:00, so the first incursion fires between 22:00 and 00:00 on day 1.
- Timer after every incursion attempt: 24 hours + `random(2820)` minutes + `random(3600)` seconds,
  i.e. 24 to about 72 hours.
- Choosing what launches:
  1. Week row = current week - 1, clamped to 0..19. Column = `random(9)`. The cell gives a
     category (table at data 0xF3AC0, 20 x 10 entries).
  2. Category selects a range of the 45-entry wave table (data 0xDC758): category 1 -> waves 20..29,
     category 2 -> waves 30..39, category 5 -> waves 40..44, anything else -> waves 0..19.
     Weeks 1-3 have only the "anything else" category (3) in every column.
  3. Each wave lists up to three UFO types, a count for each, and a mission per slot. The first wave
     in the range (lowest index) whose every required count is <= the current stock is chosen, and
     its counts are subtracted from the stock. If no wave qualifies, nothing launches.
- Mission codes in the wave table: 7 = infiltration (primary), 11 = escort; waves 20..29 use 5,
  waves 30..39 use 8, waves 40..44 use 10 (the remaining primary missions; OpenApoc's hand-written
  `ufo_incursions.xml` mirrors this table, e.g. its I19 = wave 18).
- With a week-1 stock (9 Probes, 9 Scouts) every wave 0..17 needs a larger UFO type, so the first
  incursion is always wave 18: 3 Scouts on infiltration, escorted by 2 Probes.
- Difficulty does not enter any step of this.

## 4. Infiltration deposit

- When an infiltrating UFO reaches its target building, for each species with a non-zero entry in
  the UFO type's deposit crew row, that many aliens are added to the building (each species count is
  capped at 100), and after each species is added the building's movement check (6) runs once.
- Deposit crew per UFO type (data 0xDD0EC, the extractor's `crew_ufo_deposit`), first two types:
  - Probe: 1 brainsucker, 1 anthropod, 2 spitters.
  - Scout: 3 eggs, 2 brainsuckers, 2 multiworms, 1 anthropod, 5 spitters (13 aliens).
- So the first incursion of a game puts up to three Scout loads (39 aliens, before any spreading)
  into the city on the evening of day 1. The probes escort and do not deposit in this wave.
- Mission codes reach the UFO through a per-code profile: 7 -> infiltrate (deposit), 5 -> a building
  precomputed per gate, 8 and 10 -> their own target rules (not analysed), 11 -> no mission of its own
  (escort). For UFO type 10, code 9 becomes 10 on a `random(100)` roll above 50.

### Infiltration target (0x70140)

- Chosen once, when the UFO spawns at its dimension gate, from the UFO's spawn position.
- Candidates: every city building whose centre is at distance < 61 by the metric
  `2 x max(|dx|, |dy|) + min(|dx|, |dy|)` (tiles). That reaches 30 tiles along an axis and 20 tiles
  diagonally (an octagon). The owner is not checked: any organisation, including X-COM, the
  government and alien-friendly owners.
- A candidate must be at least 10% intact: the sum of its current scenery structure over the
  building's footprint, x10, must not be below the building's original structure value.
- Each candidate gets a `random(100)` score in building order; the first candidate is taken, then
  replaced by any later one with a strictly higher score. In effect a near-uniform random pick
  (ties favour earlier buildings).
- The UFO flies to a point above the building's centre. If no candidate exists the UFO is left
  with no mission and falls back to its default flight routine (random waypoints; not analysed).
- On arrival, if the building holds an active X-COM base the UFO does not deposit: a base defence
  battle starts instead. Otherwise the deposit in this section happens.
- Consequence for the first mission: as the target can be any building near a gate, a Scout can
  pick the building holding the player's base, in which case the first mission is a base defence
  rather than a raid on an infested building.

## 5. Hourly growth (0x6F3A8)

Runs once per game hour, for every building, species by species:

- Each alien of a species "grows" if `random(100) < chance` (so 20 means 20/101). Per-species chance
  (data 0xDEEFE): egg 20, brainsucker 20, multiworm 12, hyperworm 12, chrysalis 12, anthropod 2,
  skeletoid 2, spitter 2, popper 2, megaspawn 2, psimorph 2, queenspawn 0, overspawn 0,
  micronoid 20.
- What growing aliens become (all that grew this hour, n):
  - egg -> n multiworms.
  - brainsucker -> removed; the building owner's infiltration rises by
    n x organisation infiltration speed x building-function infiltration speed, capped at 200.
  - multiworm -> 4n hyperworms.
  - hyperworm -> n chrysalises.
  - chrysalis -> one `random(100)` roll for the whole group: < 20 brainsuckers, < 60 anthropods,
    < 80 spitters, otherwise poppers (n of that species).
  - micronoid -> n brainsuckers.
  - every other species -> removed (they leave or die).
- After the species pass, each queenspawn in the building adds one egg.
- Brainsucker lifetime consequence: with a 20/101 chance per hour, a lone brainsucker survives
  h hours with probability (81/101)^h (about 41% at 4 h, 17% at 8 h).

## 6. Hourly movement (0x6F7F8)

Runs once per game hour for every building (after growth), and once after each species of a
deposit:

- One bonus roll `random(30)` is shared by all species. For each species,
  moving = count x (move percent + bonus) / 100, rounded down. Move percent per species
  (data 0xE0D0C): egg 40, brainsucker 40, multiworm 33, hyperworm 33, chrysalis 0, anthropod 33,
  skeletoid 33, spitter 33, popper 33, megaspawn 0, psimorph 0, queenspawn 0, overspawn 30,
  micronoid 30.
- If fewer than 3 aliens in total would move, nothing happens.
- Target: up to 15 other intact buildings whose centres are within 14 tiles of this building's
  centre on both x and y (a square, not a diamond), one picked at random. No candidate -> no move.
- Chance to move: `random(100) < 15 + 3 x total`, or `35 + 3 x total` when the owner of the
  building the aliens are leaving has been taken over by the aliens (see 8), or its relation towards
  the Aliens organisation is at least 75 (OpenApoc's "Allied"). Only the source building's owner
  matters; the target building's owner is not checked.
- On a move, every species' moving amount goes from this building to the target together.

## 7. Battle spawn from a building (0xAE218)

- Micronoids in the building are converted into brainsuckers before spawning.
- Aliens are spawned species by species, one at a time, while the battle has fewer than 60 units
  and fewer than 36 aliens; each spawned alien is removed from the building count.

## 8. Organisation takeover (0x6FD9C)

- Every 5 game minutes one organisation is checked, cycling an index from 2 to 61 and back to 2;
  only indices 2..26 are real organisations, so each is checked once every 5 game hours. X-COM (0)
  and the Aliens (1) are never checked.
- A not-yet-taken-over organisation is taken over if `random(100) < infiltration - 100`, where
  infiltration is the value brainsuckers raise in 5 (capped at 200). Below 101 it cannot happen; at
  200 the chance is 100/101.
- On takeover: infiltration is set to 200, the organisation is marked as taken over, its relations
  with the Aliens become +100 both ways and with X-COM -100 both ways, relations between it and every
  other taken-over organisation become +90 both ways, and the takeover screen is shown.
- New game clears every organisation's taken-over mark.

## Open questions

- How mission codes 8 and 10 pick their targets (they come from categories 2 and 5, which first
  appear in weeks 5 and 7, so they do not affect the first mission).
- What a UFO does when it has no valid target: it falls back to a random-waypoint flight routine
  (0x3B724) that was not analysed.
- How code 5's per-gate building is precomputed when a wave is chosen (0x6CFB4): it involves the
  building owner not being taken over and a relation check, but the exact rule was not worked out.
- How the original detects an infested building and tells the player (when the first mission
  becomes available). OpenApoc's `Building::detect` has no known source.
- Which aliens fight the base defence that starts when an infiltrating UFO reaches the player's base
  building (start at `0xAC08C` and its caller in `0x3A910`).
- What happens after a battle in a building: surviving or retreated aliens, the building's remaining
  counts, score.
- Whether aliens produced earlier in the hourly growth pass (e.g. a multiworm from an egg) roll again
  in the same pass (order of reads and writes in `0x6F3A8`).
- Whether hourly movement into a building holding the player's base starts a base defence.
