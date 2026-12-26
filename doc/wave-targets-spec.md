# UFO wave targets: behaviour of the original game

Reverse-engineered behaviour notes for how each kind of UFO in an incursion wave picks its target,
what it does on arrival and when it leaves. Written in our own words from analysis of the city
program; no original code, decompiler output or disassembly is reproduced.

## Source and conventions

- Reference build: the patched GOG `UFO2P.EXE` (SHA-1 `e7488bf3de2efeaa3c1c72d3763eeeb35f727c56`),
  converted with `le2elf.py` (`elf/UFO2P_GOG.elf`). Addresses are **GOG addresses** unless marked
  "v1.0". Data addresses are the same in both builds.
- Analysed 2026-12-25 from the full GOG disassembly. The key rules (the per-gate scoring loop, the
  single-attacker flag `0xF3C80`, the "mark base known" call on arrival) were also checked in the
  CD v1.0 build and are the same there.
- `random(n)` returns 0..n inclusive (`0x5CD00`: x mod (n + 1)).
- Distance `d(a, b)` = 2 x max(|dx|, |dy|) + min(|dx|, |dy|) in tiles (`0x5CDC0`).
- "Allied with the aliens" = the aliens' relation towards the owner is at least 75 (`0x922B0`,
  threshold byte `0x1277E5`). "Taken over" = organisation record +0x11 set (the alien takeover).
- "Destroyed" = the building test `0x70B70` (10 x the summed value of the building's general
  tiles, levels 0..9, below its original structure value). See side finding S1: this test also
  wipes the building's aliens.
- Building record: 0xE2 bytes, table pointer `0x18276C`, count `0x183A68`; +2/+4 x0/x1, +6/+8
  y0/y1, +0xC original structure value, +0xC8 owner, +0xD4..+0xE1 alien counts.
- Vehicle record: 0x276 bytes from `0x160FD8`. +0x15A target building, +0x15C vehicle mission
  type, +0x166 profile, +0x16A giving up, +0x16C escort-of, +0x171 legs, +0xD4 "first arrival
  done", +0x70 hover timer, +0x4E/+0x50/+0x52 movement goal, +0x40/+0x42/+0x44 size.

Address map (v1.0 names used in the fork's docs -> GOG):

| v1.0 | GOG | What |
|---|---|---|
| `0x6CFB4` | `0x6D000` | Choose an incursion wave; precompute the per-gate attack building |
| `0x6D384` | `0x6D3F0` | Incursion timer and launcher (one UFO at a time) |
| `0x6DA88` | `0x6DAA0` | Spawn one wave UFO: profile, mission type, target |
| `0x702E4` | `0x70350` | Target rule for mission type 2 (wave code 8) |
| `0x705A8` | `0x70600` | Building holds an active base known to the aliens |
| `0x7062C` | `0x70690` | Mark the base in a building as known (new) |
| `0x705F8` | `0x70650` | Active base in a building, or -1 |
| `0x70A2C` | `0x70AD0` | Target rule for mission type 4 (and retargeting) |
| `0x70E6C` | `0x70F00` | Landing spot for mission type 5 (Overspawn drop) |
| `0x3A910` | `0x3AC90` | Flying vehicle arrival (legs, mission types 2, 3, 5) |
| `0x59148` | `0x58EB0` | Movement goal (giving up -> nearest gate) |
| `0xAC08C` | `0xACB00` | Start a battle at a building (kind 5 = alien attack on a base) |
| `0x70ACC` | `0x70B70` | Building destroyed test |

## 1. Mission code -> mission type -> target rule

- Each wave slot has a mission code (wave table `0xDC758`, 45 records of 42 bytes). The code is
  the UFO's behaviour profile; the profile's +0x90 gives the vehicle mission type (`0x5DAA0`):
  5 -> 1, 7 -> 3, 8 -> 2, **9 -> 4**, 10 -> 5, 11 -> 0, every other code -> 0.
- Codes in the 45 waves: 7 (infiltration), 11 (escort), 5 (attack; waves 20..29 and one slot in
  some infiltration waves), 8 (waves 30..39), 10 (waves 40..44). **No wave uses code 9.** Code 9
  is used only by the all-out attack after the Control Chamber (launcher, GOG `0x6D4F9`), where a
  UFO of type index 9 has it turned into 10 when `random(100) > 50`.
- At spawn (`0x6DAA0`) the target is set by mission type, in this order: 4 -> `0x70AD0`;
  1 -> the per-gate building `0xD5072[gate]`; 3 -> infiltration target `0x701C0` (none found ->
  mission type 0); 2 -> `0x70350`; 5 -> `0x70F00`; anything else -> default flight `0x3BA20`.
  Types 4 and 1 then take their first point around the building (`0x3B670`).
- UFOs leave from gate `0xF3C84`, re-rolled as `random(2)` after each launch (so gate 0, 1 or 2),
  waiting while the gate is blocked by a vehicle (`0x6D9C0`).

Confidence: high (read directly). OpenApoc: the fork maps waves to its own `PrimaryMission`
(gamestate.cpp:1426-1453) with the same profiles; that part is right.

## 2. Mission type 2 (wave code 8, OpenApoc "Subversion"): attack a known X-COM base

### 2.1 The "known to the aliens" flag

- Base table: records of 0x2BE bytes starting at `0xD942E` (16 slots): +0 building index (u16),
  +0x15 slot active (u8), **+0x2BC known to the aliens (u16)**. This settles the open layout
  question in first-infestation-spec.md: the record starts at `0xD942E`, not `0xD942C`, and the
  flag is its last field (`0xD96EA` + base x 0x2BE is the same address).
- The flag is set to 1 in exactly four places (every write to it in the program was listed):
  1. Hourly alien movement into the base's building (GOG `0x6F95B` in `0x6F830`):
     `random(100) < 5 x total aliens moved`.
  2. After a building battle, all leftover aliens moving into the base's building (GOG `0x6F7C6`
     in `0x6F750`): per species, `random(100) < 5 x count of that species`.
  3. A UFO deposit into the base's building (GOG `0x5FB7A` in `0x5FB50`): `random(100) < 5`.
     Dead in practice: the deposit only runs when the building holds no active base (2.3 and 4).
  4. **New:** a mission-type-2 UFO arriving at a building that holds an active base not yet known
     (`0x70690`, called from the arrival at GOG `0x3B3A8`, v1.0 `0x3B089`): always.
- It is cleared only when a base slot is founded (base set-up, GOG `0x6784B`, which also marks
  the slot active) and when a base is lost (`0xB3DE0` clears the whole record). Nothing else
  writes it: not a UFO seeing a craft land or take off, not a UFO shot at near a base, not a craft
  followed home, not a base defence (won or lost).
- Readers: only `0x70350` (target choice) and `0x70600` (arrival).
- `0xE0CC0` ("every base counts as known"): read by `0x70350`, `0x70600` and the wave choice
  (forces category 2), written only with 0 (both base-defence starts in the arrival routine) or
  its own value. Never set non-zero, not saved. Dead.

Confidence: high.

### 2.2 Target choice at spawn (`0x70350`)

1. Start at base slot `random(15)` and walk the 16 slots cyclically; take the first slot that is
   active and known.
2. If one was found **and** the per-wave flag `0xF3C80` is still 0: the target is that base's
   building. The goal is above the building's centre column ((x0 + x1) / 2, (y0 + y1) / 2): from
   z = 9 down, the first non-empty tile in that column, goal z = that z + 2 + the UFO's height;
   goal x, y = the centre minus half the UFO's size. `0xF3C80` is set to 1.
3. Otherwise (no known base, or another UFO of this wave already took one): **fallback**. Every
   building whose owner is not allied with the aliens, not taken over and not destroyed gets a
   `random(100)` score in building order; strictly higher replaces (starting best 0, so a 0 never
   wins). There is no distance limit: the whole city. If none qualifies, `random(count - 1)`, any
   building. Goal: from z = 9 down to 1, the first level with any non-empty tile in the footprint
   (scanning x0..x1-1, y0..y1-1); goal at that tile, z + 3 + the UFO's height. The mission type
   stays 2.
- `0xF3C80` is reset to 0 only when a wave is chosen (GOG `0x6D1CB`). So **each wave sends at most
  one UFO at a known base**; the wave's other code-8 UFOs fly to random buildings. With several
  known bases the random start picks among them, favouring a known base that follows a run of
  empty or unknown slots.

Confidence: high. The fallback's "near-uniform random building anywhere" is exact.

### 2.3 Arrival (`0x3AC90`, mission type 2 branch)

- First arrival at the goal: a visual effect is placed at the UFO (if the building holds a known
  base: effects 13 and 14, the same as an infiltration drop, `0x633D0`; otherwise effect 11,
  `0x63440`), the UFO hovers for 36 ticks (one second).
- Second arrival (after the hover):
  - **Known base in the building** (`0x70600`): the UFO gives up (+0x16A, so it heads for the
    nearest gate), and a base defence starts: `0xACB00` with the building, kind 5, attacker the
    aliens, the UFO's type. The attackers are the UFO type's deposit crew without eggs,
    chrysalises and queenspawn (first-infestation-spec.md 4, "Base defence started by a UFO").
  - **Otherwise**: `0x70690` marks the base in that building known, if there is an active base
    there (so a code-8 UFO that happens to pick a base building finds it); then the UFO gives up.
  - In both cases nothing is deposited, no organisation is infiltrated and the building is not
    fired at (building fire is only for mission types 1 and 4).
- Base defence start (`0xACB00`, kind 5): the people test `0xB3B30` walks the 180 person
  records (`0x144918`, 0xCE bytes each) and counts a living one (+0x21 = 0) that is either
  - in a building (+0x7D = 1) whose active base is this base, whatever the person's class
    (agent, scientist, engineer), or
  - in a vehicle (+0x7D = 3) parked in this base's building (vehicle +0x10A), but only if the
    person's class (+0x23) is 0, an agent: scientists and engineers sitting in a craft do not
    count.
  The person's owner is not tested. With nobody counted the base is lost at once with a message
  (`0xB3DE0`) and there is no battle. Otherwise the battle runs (`0xACDC0`).
- The code-8 UFO never counts legs (mission type 2 is excluded), so it leaves right after the
  second arrival. Its profile (8) does not look for targets: it only fights back against its last
  attacker on the way.
- Same arrival path as infiltration? Partly: infiltration (type 3) starts a base defence at any
  active base in its target building (`0x70650`), known or not; type 2 needs a known one and
  otherwise only marks the base known. Neither path deposits at a base.

Confidence: high for the branch logic; medium that effect 11 is the "subversion" graphic and 13/14
the infiltration beam (the fork's doodad names `DOODAD_11_SUBVERSION_BIG` /
`DOODAD_14_INFILTRATION_BIG` suggest the same numbering).

### 2.4 What OpenApoc does instead

**Fixed (see the fork commits listed in 7).** Base gains a saved `knownToAliens` flag
(game/state/city/base.h:35-41) and a saved `slot`, the original's base slot: a new base takes the
lowest free slot (base.cpp:65-71); bases from older saves get the lowest free slots in the order
they were founded (`Base::slots`, base.cpp:246-276). The flag is set by hourly movement
(building.cpp:959-966) and after-battle relocation (building.cpp:907-915), and by the code-8
arrival (vehiclemission.cpp:2555-2558); a base is born unknown and the flag goes with the base.
Target choice: `VehicleMission::pickBaseAttackTarget` (vehiclemission.cpp:3143-3185), called for
every Subversion UFO (vehiclemission.cpp:3187-3195): from slot `random(15)` on, the first known
base, if the wave has not sent one yet (`GameState::alienWaveTookKnownBase`, reset at wave choice,
gamestate.cpp:1396-1397); otherwise the city-wide random fallback. Arrival: the hover is one second
with the infiltration beam (doodad 14) over a known base and doodad 11 elsewhere
(vehiclemission.cpp:2520-2531); then a base defence at a known base, otherwise the base there is
marked known (vehiclemission.cpp:2548-2559). The infiltration-to-200 roll and
`micronoidRainChance` are gone (gamestate.h, gamestate_serialize.xml and the five
data/difficulty*_patch/gamestate.xml; old saves still load, the serializer ignores the unknown
node). The empty-base rule is `Base::startDefence` / `Base::hasDefenders` (base.cpp:211-244),
used by both the code-8 and the infiltration arrival and by organisation raids: anyone in the
building counts, and an agent (the Soldier role) in a craft parked there. Test
`test_og_wave_targets`.

Remaining differences, none of them changing what is attacked:
- The goal point over the building is the fork's (the rooftop search of the infiltration
  mission), not the original's centre column / first non-empty footprint tile.
- `0xF3C80` is not saved in the original either; the fork's flag is not saved.
- After the second arrival the fork's UFO snoozes for one more second before it heads off (the
  same as its infiltrators); the original gives up at once.
- Rule 3 of 2.1 (a deposit into a base building) is not implemented: it cannot happen in the
  original, the deposit never reaches a base building.

Before:
- Target: `VehicleMission::acquireTargetBuilding` (vehiclemission.cpp:3137-3161) picks any alive
  building within Manhattan distance 30 (`TARGET_BUILDING_DISTANCE_LIMIT`, vehiclemission.h:18)
  of the UFO's position after it leaves the gate; no owner test, no known base, no single-attacker
  rule; no candidate cancels the mission.
- Arrival: always doodad 11 (vehiclemission.cpp:2521-2526), then with `micronoidRainChance`
  (10-60% by difficulty, data/difficulty*_patch/gamestate.xml) sets the owner's infiltration to
  200 (vehiclemission.cpp:2541-2547), which leads to a takeover. The original has no such effect.
- Bases have no known flag (game/state/city/base.h); alien movement into a base building
  (building.cpp:943) and after-battle relocation (building.cpp:886) set nothing.
- The empty-base rule in the fork (vehiclemission.cpp:2555, "the original's rule here is not
  known") matches the original's outcome, but the fork looks only at agents in the building, not
  at agents in vehicles parked there.

## 3. Mission type 1 (wave code 5, Attack): the per-gate building `0xD5072`

### 3.1 When and how it is computed (`0x6D000`, v1.0 `0x6CFB4`)

- Computed once per wave, inside the wave choice, after the stock is paid, only in the human city
  and only when one of the chosen wave's three slots has code 5 (so also for infiltration waves
  with an attack slot). Otherwise the array keeps its old values. It is saved with the game.
- For each gate g = 0..9 that exists (`0x143A20[g]` != -1), at the gate's (x, y)
  (`0x1439E4[g]`, `0x1439F8[g]`), every building in order whose owner is **not allied with the
  aliens** and **not taken over** gets a score:
  `200 - d(gate, (x0, y0)) - relation(aliens -> owner) + random(100)`.
  The distance is to the building's **corner** (x0, y0), not its centre. The relation is the
  signed byte at `0x16EC44 + owner` (row 1 of the relation table, -100..100).
- A score strictly above the best so far wins if the building is not destroyed (the destroyed
  test is made only for a building that would win).
- **The best score and best building are not reset between gates** (both builds: they are set to
  0 once, before the gate loop). Gate 0 gets its best building; gate g keeps the best building
  found for any earlier gate unless one scores strictly higher from gate g. In effect later gates
  often share gate 0's building, and a UFO can fly across the city to a building chosen near
  another gate. **Original bug, not copied**: the per-gate score is plainly meant to send each
  gate's UFOs at a building near that gate (the distance term means nothing otherwise), and the
  carry-over only shows when gate 0's best beats everything near the later gates. The fork scores
  each gate on its own.
- The best starts at score 0, building 0: if nothing scores above 0, the entry is building 0
  (whatever it is).
- Gate positions used are the **old** ones: right after the wave choice, the incursion step moves
  every gate (`0x70790`, up to 2 x week + 15 tiles each way, 5 tries for clear space), and the UFOs
  then come out of the moved gates.
- Who can be picked: any owner except organisations the aliens are allied with (start: the Cult
  of Sirius, 75) or have taken over; the aliens themselves are excluded (100 towards themselves).
  No building function or type test, no test for aliens inside. **X-COM's base buildings are
  eligible and favoured**: the aliens start at -100 towards X-COM (+100 to the score), -30
  towards Megapol, -20 towards the Government, 0 towards the rest. So an X-COM base near a gate is
  the likeliest attack target, and destroying its building loses the base (3.2).

Confidence: high (both builds read; the carry-over is plain in both).

### 3.2 Flight, attack and retarget

- At spawn: target = `0xD5072[gate it came out of]`, first point around it (`0x3B670`); legs from
  the slot (9-12 in waves 20..29, 5-6 for attack slots of infiltration waves).
- At each arrival: one leg down (alien, human city, not an escort, mission type not 2/3/5), then
  the next point around the target. At 0 legs: gives up and heads for the nearest gate.
- Firing (vehicle-ai-spec.md 7): with no target vehicle, or `random(100) < 50`, at the building.
- When a shot finds no solid part of the building (`0x5A5A0`, around GOG `0x5A870`):
  - destroyed: if it held an active base, the "base destroyed" message and the base is lost
    (`0xB3DE0`); then a new target from `0x70AD0` (section 4);
  - not destroyed: in 25 of 101 cases (`random(100) < 25`) a new target from `0x70AD0` (not for
    mission type 4).
  The mission type stays 1. A new target of -1 (none) makes the next arrival give up.
- No target (-1) at an arrival: gives up (`0x3B670`).

Confidence: high.

### 3.3 What OpenApoc does instead

**Fixed.** The wave choice now runs before the gates move (`GameState::invasion` calls
`chooseIncursion` and then `generatePortals`, gamestate.cpp:1309-1318). When the chosen wave is an
Attack wave or has an attack slot, a building is scored for each gate of the human city from the
gate's position (`GameState::scoreAlienAttackTarget`, gamestate.cpp:1522-1558, stored in
`alienGateTargets`, gamestate.cpp:1398-1408), each gate on its own (the carry-over bug of 3.1 is
not copied). An alien attack UFO takes the entry of the gate nearest to where it left the
dimension gate (vehiclemission.cpp:3196-3212; the fork's UFOs come out of the gate the launcher
picked, so the nearest gate is that gate). Test `test_og_wave_targets` (`checkGateTargets`).

Remaining differences:
- Fixed 2026-12-26: the per-gate array is saved, as the original saves `0xD5072`
  (`GameState::alienGateTargets`). Only a save from before then, loaded while a wave's attack
  UFOs are still in the gates, scores the building from where the gate is at that moment
  (`GameState::alienAttackTarget`). Test `test_og_wave_targets` (`checkSaveLoad`).
- If no building scores above 0 the entry is the city's first building, as in the original
  (building 0); this needs every eligible building far from every gate and liked by the aliens.
- Bombard retarget when no building qualifies: the fork's UFO gives up at once
  (vehicleai.cpp:624-645), the original at its next arrival. This needs every building in the
  city destroyed, allied with the aliens or taken over.

Before:
- Attack UFOs (gamestate.cpp:1429-1433 and the attack slots at 1484-1497) get
  `VehicleMission::attackBuilding` with no target; `acquireTargetBuilding`
  (vehiclemission.cpp:3137-3161) then picks any alive building within Manhattan 30 of the UFO's
  position at mission start, any owner, uniformly. No per-gate score, no hostility bonus, no
  allied/taken-over exclusion, no carry-over between gates, chosen from the new gate position.
- Legs, the next-point rule and retargeting are already as in the original
  (vehicleai.cpp:990-1008, vehicleai.cpp:624-645, vehiclemission.cpp:1975-2000).

## 4. Mission type 4 (`0x70AD0`): random non-allied building

- Rule: from building `random(count - 1)` on, cyclically, the first whose owner is not allied with
  the aliens, not taken over and not destroyed; none: -1. No distance limit.
- Users:
  1. The all-out attack after the Control Chamber (code 9 -> type 4) at spawn
     (organisations-spec.md 10.1). Such UFOs get 20 legs, radius 50, area 2, no escort.
  2. The Overspawn walker (vehicle type 33): at deployment and when 15 spot tries fail
     (vehicle-ai-spec.md 11).
  3. **Every alien UFO bombarding a building** (types 1 and 4): the retarget of 3.2.
- No incursion wave in the table uses type 4.
- Arrival and leaving: as type 1 (3.2), except no 25% retarget while the building stands.

Confidence: high. OpenApoc: `VehicleAI::alienTargetBuilding` (vehicleai.cpp:604-622) is the same
rule; the all-out attack uses it (gamestate.cpp:1577).

## 5. Per wave kind: on arrival, when destroyed, when leaving

| Wave kind (code -> type) | Target | On reaching the target | Target destroyed | Leaves |
|---|---|---|---|---|
| Infiltration (7 -> 3) | `0x701C0`, within d < 61 of the gate, any owner, intact | hover 1 s with effects 13/14, then: active base there -> base defence; else deposit crew species by species | not checked (target is fixed at spawn) | gives up right after the deposit or base-defence start |
| Infiltration, no target found (7 -> 0) | none | default flight with slot radius/area | - | after its legs (1-3) |
| Attack (5 -> 1) | `0xD5072[gate]` | circles the building and fires at it (always when it has no target vehicle, else half the time) | new target `0x70AD0`; also 25% when a shot finds no part left | after its legs (9-12; 5-6 as an attack slot) |
| Base attack (8 -> 2), known base and first of the wave | the known base's building | hover 1 s (effects 13/14), then base defence | n/a (no fire at buildings) | gives up at once after starting the battle |
| Base attack (8 -> 2), fallback | random non-allied, not-taken-over, intact building anywhere | hover 1 s (effect 11), then marks a base there as known, if any | n/a | gives up at once |
| Overspawn drop (10 -> 5) | free landing spot `0x70F00` | hover 1 s, then drops the Overspawn (type 33, type 4 walker) | walker retargets via `0x70AD0` | UFO gives up after the drop |
| All-out (9 -> 4) | `0x70AD0` | as Attack | new target `0x70AD0` | after 20 legs |
| Escort (11 -> 0) | none | follows the nearest vehicle of the escorted type | - | gives up when no escorted vehicle is left and no wave is launching; escorts do not count legs |

"Gives up" = +0x16A set: top speed to the nearest gate, where it leaves the city
(vehicle-ai-spec.md 8). A UFO that started a base defence has already been sent to the gate before
the battle begins, so it is still on its way out when the city resumes: the battle start
(`0xACDC0`) saves the game (`0xA3BA0`, called at GOG `0xAD1E9`) after the arrival code has already
set +0x16A, and the city reloads that save after the battle. The fork's base defence keeps the
city state and the UFO's giving-up flag, which is the same outcome.

## 6. Side findings

- **S1. The destroyed test wipes aliens.** `0x70B70` (GOG; v1.0 `0x70ACC`), when it finds a
  building destroyed, also sets all 14 alien counts of that building to 0. It is called by every
  candidate filter above (per-gate scoring, type-2 fallback, type-4 rule, infiltration target),
  by the bombardment code and by base purchase. So aliens in a destroyed building disappear the
  next time any of these checks looks at it. Callers (GOG): `0x417D5` (a structure part of a
  building collapses), `0x55EF9` (a projectile destroys a building tile, human city), `0x5A885`
  (a bombarding UFO's shot finds no part left), `0x66A87` (base purchase screen), `0x6D2F7`
  (per-gate score), `0x6F6E4` (alien movement target: every building in range is tested, also
  after 15 candidates were found), `0x70247` (infiltration target: tested only for a building
  that would win the random score), `0x704EE` (code-8 fallback), `0x70B47` (type-4 rule) and
  `0x714BD` / `0x717E8` (building screen). Confidence: high.
  **Fixed**: `Building::checkDestroyed` (building.cpp:164-172) is the original's test and clears
  the building's aliens. It is used where the city program uses it: the movement target
  (building.cpp:861-888), the infiltration target (vehiclemission.cpp:3114-3141), the code-8
  fallback, the per-gate score, the type-4 rule and the Overspawn walker (vehicleai.cpp:604-622,
  vehicleai.cpp:1828-1852), the bombardment (vehicleai.cpp:624-645) and when a building part is
  destroyed (building.cpp:1031-1037). The two screens keep the pure test
  (`isAtLeastTenPercentIntact`): a building that drops below 10% has already been through the
  part-destroyed path, which cleared its aliens. Test `test_og_wave_targets`
  (`checkDestroyedWipes`).
- **S2. Three gates.** New game (`0x6CFDC`) calls `0x6EB10(1, 0)` three times; `0x6EB10` places
  a gate in a city other than its first argument, which is the human city (city 0). So the human
  city has three gates. The launcher's gate is `random(2)`, i.e. 0, 1 or 2, re-rolled after each
  launch (GOG `0x6D574`, `0x6D694`). Confidence: high. The fork picks one of the city's three
  portals uniformly for each UFO (`Vehicle::leaveDimensionGate`, vehicle.cpp:1323), the same distribution; no code
  change. organisations-spec.md 10.1 now says three gates.

## 7. Changes in the fork

All done on branch feat/e2e-waves, test `test_og_wave_targets`:
- Base: known flag, slots, the empty-base rule with parked craft (2.1, 2.3).
- Alien movement and after-battle relocation make bases known; the destroyed test clears aliens
  (2.1, S1).
- Code-8 target and arrival, per-gate attack building, `micronoidRainChance` removed (2.2-2.4,
  3.1-3.3).
- Organisation raids on an X-COM base are queued and started by the next minute's step
  (organisations-spec.md 1.2).

The list as planned:
1. Add a saved "known to the aliens" flag to `Base`; set it by the three live rules of 2.1 (hourly
   movement 5 x moved, after-battle relocation 5 x count per species, code-8 arrival at an unknown
   base); it is born false and dies with the base.
2. Rewrite the code-8 ("Subversion") mission: target per 2.2 (one known base per wave, otherwise
   the city-wide random fallback), arrival per 2.3 (base defence at a known base, otherwise mark
   known), effect 13/14 vs 11, leave at once. Remove the infiltration-to-200 roll and
   `micronoidRainChance` from this path.
3. Compute the per-gate attack building at wave choice per 3.1, from the gate positions before
   they move, with the hostility term and the cross-gate carry-over, and give each attack UFO the
   entry of the gate it uses. Drop the 30-tile Manhattan pick for alien attack UFOs.
4. Optional, for faithfulness: S1 (clear aliens of a building found destroyed) and counting agents
   in parked vehicles for the empty-base rule.

## 8. Open questions

- Settled 2026-12-25: the UFO that started a base defence is still in the city after the battle,
  on its way to a gate (5).
- Settled 2026-12-25: the human city has three gates (S2). Gates 3..9 are never placed there by a
  new game; whether a later gate move can add one was not seen (`0x70790` only moves existing
  gates).
- When the per-gate entry is building 0 because nothing scored above 0, the UFOs attack the
  city's first building (3.1); the fork does the same. Practically unreachable.
- Whether `0xE0CC0` was meant to be set by a cheat or debug key (no writer in either build).
