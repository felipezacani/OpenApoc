# TACP.EXE (battle program) map, CD v1.0

Addresses are virtual addresses in the ELF made by `tools/le2elf.py` (code at 0x10000, data at
0xE0000). Only what the combat experience work established; see
[`../combat-experience-spec.md`](../combat-experience-spec.md).

## Records

| Address | Stride x count | What |
|---|---|---|
| `0x109ED0` | 0x49C x 60 | Battle units |

The stat field offsets inside a battle unit were used during the combat experience work but not
written down. Recover them with `RangeXrefs` over one unit record (`0x109ED0`, length `0x49C`) and the
writers in `0xB3F74`.

## Functions

| Address | What it does |
|---|---|
| `0xB3F74` | Apply combat experience to each unit's stats at mission end |
| `0x15494` | Write per-unit results to `scenario/unitr.dat` |
| `0x10A37`, `0x10A92` | Calls of the two above in the end-of-mission sequence |
| `0x8951C` | Battle end: end every psionic link (table `0x1CA968`, 0x14-byte records; kind 6 = mind control, its unit is knocked out) |
| `0x9C37C` | After a squad gives up: send it to its centre (command 0x29 via `0x9C868`, then moves) |
| `0x21008` | Takes a free entry of the command queue (`0x11F118`, 0x16 bytes x 145; +4 command, +5 unit) |
| `0x3D9E4` | Command handler: reads the queue. Commands 1, 2, 5, 9 (move, attack a unit, waypoints, ...) start the pause +0x28A when `0x6A488` is true; 0x17 teleport (`0xABC5C`); 0x1B sets individual control +0x46C; 0x1E records an order's action and experience slot; 0x29 calls `0x60720` per unit |
| `0x6A488` | Unit in contact: sees a live enemy, or has a target or threat |
| `0x655D0` | Per-tick unit update; counts +0x28A down by game speed |
| `0x667EC` | Per-unit behaviour routine; while +0x28A is non-zero (and always under individual control) skips the turning reactions `0x6EE20`, `0x6EF10` |
| `0x6EF10` | Turn towards the unit in +0x256, unless the target in +0x28E is seen |
| `0x94E38` | AI teleporter use (command 0x17); real time only; who may jump: gate `0x95284` on the squad action +0x41C |
| `0x97024` | Record an order's action (+0x41A individual, +0x41C squad) and experience slot (command 0x1E) |
| `0xABB00` | Player's teleport order: only with a full teleporter |
| `0xABC5C` | Teleport (command 0x17): sets the teleporter's charge to 0 |
| `0x90920` | Unit layer: which of the 12 unit actions a unit may take |

Globals: `0x27A805` = `DEMO` command-line switch; `0x27985C` = graded experiences were written this
battle (model rebuild gate); `0x1ED294` = `scenario.dat` (+0x38 battle kind, +0x60 building owner).
The pre-release beta's TACP has its data at 0xD0000; most of its globals are these minus 0x10104
(see `../battle-ai-beta-comparison.md`). Beta-only: `0x1E8D4` is the distance in half tiles that its
teleport rules use (`0x9007C` AI, `0xA58B0` player's order, `0xA5A20` teleport).

## Hand-over to the city program

The battle program writes `scenario/unitr.dat`; the city program reads it (UFO2P `0xB1DC0`) and
copies the finished stat values into its agent records (UFO2P `0xB21A8`). The string at TACP
`0xE0CFC` and UFO2P `0xD4170` is that file name.

## Patched (GOG) build

`TACP.EXE` SHA-1 `48ef00969d8880a0a152de1b652853fa7ac27393`. Data object at the same address
(0xE0000); code recompiled and moved. `0xB3F74` is at `0xB2510`, `0x15494` at `0x156A0`; both have
the same logic as in v1.0.

GOG addresses found on 2026-12-02 (first-infestation-spec.md section 12):

| Address | Meaning |
|---|---|
| `0x14030` | Load the scenario files; `scenario/scenario.dat` goes to `0x1ED294` |
| `0x1ED340` | Difficulty (the scenario block's +0xAC) |
| `0x1F9E0` | Create a battle unit during the battle, stats scaled by difficulty (same rule as UFO2P `0xAE410`) |
| `0x24B30` | Unit set-up; equips it through `0x250E0` (no inventory) or `0x25370` (inventory) |
| `0x250E0` | Built-in equipment: set chosen by a roll of 0..14 + difficulty |
| `0x25370` | Inventory equipment by tactical score against the difficulty's threshold row (`0x2B305C`) |
| `0x2B0054` | Agent types (same layout as UFO2P `0xF3ED0`); +0x53 the five built-in set indices |
| `0x14EA0` | Load `scenario/unit.dat` into `0x2B9310` (60 x 0x92), then `0x14F60` |
| `0x14F60` | Copy each non-empty unit.dat record into the unit array (`0x109ED0`, 60 x 0x49C) |
| `0xA43B0` | Deploy units at battle start: up to 4 passes; unplaced units are removed (type set to -1, old type kept at +2) |
| `0x24390` | Create units marked in the map itself (map codes 0xE6..0xED) |
| `0x24640` | Reinforcements on a timer (scenario block +0xB0), placed by `0x24B30` |
| `0x156A0` | Write `scenario/unitr.dat` (GOG address of v1.0 `0x15494`) |
| `0xA4BA0` / `0xA4CD0` | Total spawn weight of the blocks a unit can use / pick one weighted by priority |
| `0xA3B60` | Find a free spot for a unit in a block (25 tries) |
| `0xA51D0` | Block edge rule: player near its entrance edges, enemies away from them |
| `0x136148` | Line-of-sight blocks, 0x88 bytes each, same layout as OpenApoc's `LineOfSightData` (+0xE/+0x10/+0x12 the map reveal's target tile, see `../battle-vision-spec.md` 4; +0x84 spawn type, +0x85 priority, +0x86 large, +0x87 walkers; +0x5C neighbour count, list at +0x14) |

### Battle AI (GOG, 2026-12-02)

Full list with v1.0 twins in `../battle-ai-spec.md` ("Addresses"); unit fields in its section 12.

| Address | Meaning |
|---|---|
| `0x93C70` / `0x8E770` / `0x89230` / `0x91C90` | Squad / unit / attack / psionic layers, called from the main tick `0x116B0` |
| `0x9B140` / `0x9CAC0` / `0x9D250` | Danger map / enemy groups / danger-weighted route over line-of-sight blocks |
| `0x9F330` / `0x9FA40` | Score with a net / rebuild the model from `EXPERIEN.DAT` |
| `0x95880` | Per-hit damage tallies and `WEAPEXP` update |
| `0x21180` | Allocate a command queue entry (+4 command, +5 unit); the AI's only way to act |

| Data | Type | Meaning |
|---|---|---|
| `0x1EF054` / `0x1EF058` | i32 / 25 x 0x56DC | Net count / nets (the `BRAIN.DAT` image) |
| `0x1CAE18`, `0x1CF120` | u8[44][26][15] each | Weapon-effectiveness tables (the `WEAPEXP.DAT` image) |
| `0x276BD4` | 100 x 0x72 | Experience buffer (`EXPERIEN.DAT` records) |
| `0xEA0EC` / `0xEA1B4` | u16[100] | Damage taken / dealt per experience slot |
| `0x293AB8` | u16[side][7000] | Per-side visit counters per line-of-sight block |
| `0x30A758` / `0x30A848` | | Squad list of the current organisation / count |
| `0x1D3428` | u8[28][28] | Organisation relations used for hostility |

### Damage (GOG, 2026-12-03)

See `../damage-spec.md`.

| Address | v1.0 | Meaning |
|---|---|---|
| `0x5F130` | `0x5F72C` | A projectile hits a unit: damage roll (50..150%), then the damage routine and the AI tallies |
| `0x5F240` | `0x5F860` | Damage routine: shield, worn or natural armour (wears on every hit), caps, health |
| `0xEA2BE` + n x 0x30, +0x0E | | Item record's current armour value |
