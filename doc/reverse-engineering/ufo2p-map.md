# UFO2P.EXE (city program) map, CD v1.0

Addresses are virtual addresses in the ELF made by `tools/le2elf.py` (code 0x10000-0xCF000, data
0xD0000-0x251E20; data past 0x13E27F is BSS, zero until code fills it). For the patched Steam/GOG
build data addresses are the same, code addresses are shifted.

Confidence: **sure** = read from code and checked against data; **likely** = consistent with every
use seen; **guess** = one use seen. Anything not marked is sure.

## Conventions

- Clock: 36 ticks per game second.
- RNG `0x5D1D8`: `random(n)` returns `0..n` inclusive, `n` passed in EAX.
- Species index order (alien counts, growth, movement, crew tables): 0 egg, 1 brainsucker,
  2 multiworm, 3 hyperworm, 4 chrysalis, 5 anthropod, 6 skeletoid, 7 spitter, 8 popper, 9 megaspawn,
  10 psimorph, 11 queenspawn, 12 overspawn, 13 micronoid.
- UFO type index: 0 Probe, 1 Scout, then upward to 9 (same order as OpenApoc's UFO crew tables).
- Organisation index: 0 X-COM, 1 Alien, 2 Government, 3 Megapol, 4 Cult of Sirius, 5 Marsec, ...
  (the order of the extractor's organisation name table).

## Records

### Building, 0xE2 bytes

Table pointer at `0x18276C`, count (uint16) at `0x183A68`. The same layout as `UFODATA/CITYMAPn.BLD`
and `ALBUILD.BLD` records (OpenApoc's `BldFileEntry`), loaded as-is.

| Offset | Size | Field |
|---|---|---|
| +0x00 | u16 | name index |
| +0x02 / +0x04 | u16 | x0 / x1 (tiles) |
| +0x06 / +0x08 | u16 | y0 / y1 (tiles) |
| +0x0C | u16 | original structure total: recomputed at new game from the map (GOG `0x14FC0`: sum of tile `value` for tile type 0 over the footprint, levels 0..9); used by the "10% intact" check (GOG `0x70B70`) and the civilian count. The .BLD value is overwritten |
| +0xAA | u16 | building function index |
| +0xBC | u16 | detection cooldown in game minutes (set to 360 on detection, counted down by `0x49B4C`) |
| +0xC8 | u8 | owner organisation index |
| +0xD4..+0xE1 | u8[14] | alien counts by species |

### Vehicle, 0x276 bytes

Table at `0x160FD8`, 80 slots. Code addresses fields both as `[reg + offset]` and as
`[reg + 0x160FD8 + offset]` (e.g. +0x15C appears as `0x161134`).

| Offset | Size | Field |
|---|---|---|
| +0x02 | u16 | -1 when the slot is free |
| +0x04 | u16 | vehicle type index (UFO type index for UFOs) |
| +0x30 / +0x32 / +0x34 | u16 | position x / y / z (tiles) |
| +0xD4 | u8 | "reached target, hovering" flag during a deposit (likely) |
| +0x15A | u16 | target building index |
| +0x15C | u16 | mission type: 0 none/escort, 1 per-gate building (code 5), 2 attack a known X-COM base (code 8), 3 infiltrate (code 7), 4 the Overspawn's building (`0x70A2C`), 5 drop the Overspawn (code 10, `0x70E6C`); see `../vehicle-ai-spec.md` section 11 |
| +0x166 | u8 | behaviour profile (table `0x12D8BE`; X-COM's attack mode 0-3, UFOs the wave code, organisation fighters 6; see `../vehicle-ai-spec.md`) |
| +0x168 | i16 | retreat threshold (health), from the profile |
| +0x16A | u8 | giving up: mission finished or retreating |
| +0x158 | i16 | current target vehicle chosen by the AI |
| +0x12C / +0x12E / +0x132 | i16 | owner organisation / health / shield capacity |
| +0x36 / +0x3A / +0x3E | i32 / i32 / i16 | sprite draw position in city screen pixels x / y, and the height subtracted from y (city-view-spec) |
| +0x46 / +0x48 | u16 | horizontal / vertical edge margin for camera mode 2 (what sets them not checked) |
| +0x4A / +0x4C | i16 | sprite width / height, used for the bracket rectangle when the frame header is not usable |
| +0xCF / +0xD0 / +0xD2 | u8 / i16 / i16 | standing order: 0 building +0xD0, 1 vehicle +0xD0 (attack or follow; gets target brackets), 2 location (+0xD0, +0xD2), 0xFF none |
| +0x10A | i16 | -1 when out in the city (likely the building it is in otherwise) |
| +0x114 / +0x116 / +0x118 | i16 | position used by the camera: screen x = a - b, screen y = (a + b) / 2 - c |

### Organisation

- Run-time records: pointer at `0x17FB4C`, stride 0x1B6. +0x11 (u8) = taken over by the aliens.
- Infiltration value: int32 at `0x13F4C8 + org x 0xE0`; the rest of each 0xE0 block is the
  infiltration history shifted once a day by `0x6FD6C` (likely).
- Relations: signed bytes at `0x16EC28 + a x 28 + b` = relation of a towards b (28 x 28).
- Relation thresholds: `0x1277E4` = -50, `0x1277E5` = 75 (`0x91DE4` tests "relation >= 75").

### Other tables of records

| Address | Stride x count | What |
|---|---|---|
| `0xD942C` | 0x2BE x 16 | X-COM bases: +0x02 building index (u16), +0x17 slot in use (u8). "Known to the aliens" flag: u16 at `0xD96EA` + base x 0x2BE (= +0x2BE, the next record's first field; record start may be off, recheck) |
| `0x144918` | 0xCE x 180 | Agents / personnel (hire pool and staff) |
| `0x170EBC` (pointer) | 10 x building count | Per-building alien status: +0 u8 state (2 = detected; cleared at city setup), +2 i32 reported species. Also read by battle start and spawn code (`0xAC08C`, `0xAE218`, `0xAE924`); other states not analysed |

## Globals

| Address | Size | Meaning |
|---|---|---|
| `0xD4D58` | i32 | ticks advanced per update (game speed); built-in 1 |
| `0xD4D60` | u16 | year (built-in 0x824 = 2084) |
| `0xD4D62` | u16 | month index (2 = March) |
| `0xD4D64` | u16 | weekday (1 = Tuesday; 0 starts a new week) |
| `0xD4D66` | u16 | day of month |
| `0xD4D68` / `0xD4D6A` / `0xD4D6C` / `0xD4D6E` | u16 | hour / minute / second / tick |
| `0xE0E7C` | u16 | week number (1 at new game) |
| `0xD5060` | u8 | current city map: 0 human city, 1 alien dimension (likely). Growth, incursions and the clock's daily work only run when 0 |
| `0xD5068` | u32 | ticks until the next incursion attempt |
| `0xD505C` | u8 | an incursion wave is launching |
| `0x183A76` / `0x183A74` | u16 | wave index being launched / slot within it |
| `0xD5072` | u16[10] | per-gate target building for mission code 5 |
| `0x143D40` | i16[10] | alien UFO stock per UFO type |
| `0xF3C78` | u32 | set to 1 by `0xB32AC` after winning an alien-dimension building mission whose building function is 7 (meaning not analysed) |
| `0x244024` | i32 | scenario type for the current battle: 1 building, 2 base defence, 3 UFO, 4 building (from kind 3) |
| `0x244044` / `0x244048` / `0x24404C` | i32 | battle building index / its function / its owner (-1 when none) |
| `0x244084` | i32 | battle result read back: 1 = player won (likely) |
| `0x24408C` | i32 | mission score read back, added to score category 0 |
| `0x244090` | i32 | value D read back; owner pays 50 x D and loses relation (likely damage or casualties) |
| `0xE0CC0` | u32 | non-zero: every active X-COM base counts as known to the aliens, and the incursion choice forces category 2. Built-in 0; reset to 0 when a UFO reaches a known base; no instruction sets it non-zero |
| `0xF3DB4` | i32 | organisation index the takeover check looks at next (2..61) |
| `0xE0C9C` | u16 | difficulty 0..4 (set by five small routines at `0x62704`..`0x62734`; picks the city map, enters detection) |
| `0xF3D74` | ptr | detection cursor: next building record to examine (0 = start of table) |
| `0xE0C5C` | i32 pairs, stride 8 | score by category (index 2 = alien incidents); `0x983DC` adds to one |
| `0xD5064` | u16 | unknown; when set, the per-minute cooldown countdown runs 5 times |
| `0xD504C` | u16 | city camera mode: 0 off, 1 centre on the selected vehicle (built-in); saved in the city save. The button toggles 0/1. Mode 2 (edge scrolling) exists in code but its only setter is in an unreachable switch of the input routine (GOG `0x4A690`, second switch selector ESI is always 0) |
| `0xD5054` | i32 | city panel tab/mode: 2 = owned vehicles, 7 = hostile vehicles (others not checked) |
| `0x182AD4` / `0x183A56` / `0x183A40` | ptr[] / u16 / u16 | selected owned vehicles (record pointers) / count / index of the primary one |
| `0x182BD8` / `0x183A60` / `0x183A4A` | ptr[] / u16 / u16 | same for selected hostile vehicles |
| `0x182CDC` / `0x182CE0` | i32 | city view scroll position in screen pixels (x / y) |
| `0xD4CD6` / `0xD4CD8` / `0xD4CDA` / `0xD4CDC` | i16 | current clip rectangle left / top / right / bottom (also the bracket rectangle) |
| `0x182DAC` / `0x182D98` | ptr | loaded `vs_icon.pck` / `.tab`; `0x182DA8` / `0x182D94` are `icon_m.pck` / `.tab` |

## Data tables

| Address | Layout | Contents |
|---|---|---|
| `0xDEEFE` | u8[14] | growth chance per species (out of 101) |
| `0xE0CD0` | i32[14] | detection weight per species |
| `0xF3CB0` | i32[49] | detection weight per building function (same values as OpenApoc's `buildingFunctionDetectionWeights`) |
| `0xE0D0C` | i32[14] | movement percent per species |
| `0xF3D78` | i32[14] | infiltration speed per species (not used by hourly growth; user not yet found) |
| `0xE0D48` | i32[49] | infiltration speed per building function |
| `0xE0E0C` | i32[28] | infiltration speed per organisation |
| `0xDCEBC` | i32[10][14] | crew of a downed UFO, per UFO type |
| `0xDD0EC` | i32[10][14] | crew a UFO deposits when infiltrating, per UFO type |
| `0x130500` | 612 bytes | crew of alien-dimension buildings (the extractor's `crew_alien_building`; its row layout was not checked here) |
| `0xF396C` | i16[10] | UFO stock cap per type |
| `0xF3980` | i16[16][10] | UFO production per week (week index clamped to 0..15) |
| `0xF3AC0` | u16[20][10] | incursion category per week and column |
| `0xDC758` | 45 x 42 bytes | incursion waves: i16 types[3] (-1 = unused), counts[3], mission codes[3], escort-of slot[3] (-1 = none), u8 flight area[3] (vehicle +0x170), u8 legs[3] (+0x171), i16 waypoint radius[3] (+0x16E), i16 retreat percent[3] (`../vehicle-ai-spec.md` section 8) |
| `0x12D8BE` | 15 x 0x94 | behaviour profiles (`../vehicle-ai-spec.md` section 1); +0x90 i16 = vehicle mission type (at `0x12D94E` for profile 0), +0x92 retreat percent; file offset `0x18EF62` in v1.0 (what the extractor reads), `0x18FD62` in GOG |
| `0x1285E8` | 34 x 0x7E | vehicle types (OpenApoc's `VehicleData`; the extractor's file offset 0x189C8C in v1.0) |
| `0x129B3C` / `0x129E90` / `0x129ED2` | 0x22 / 6 / 0x12 | vehicle weapons / engines / general equipment |
| `0xD0BC8`, `0xD0BD4` | strings | `UFODATA\%s`, `UFODATA\%s.BLD` (city map file names) |
| `0xD3180`.. | strings | `savegame/savegame.00`, `"rb"` (0xD3198), `savegame/tactgame.00`, `scenario/savegame.dat`, `"wb"` |

## Functions

| Address | What it does |
|---|---|
| `0xB94C0` | New game: city setup, date 2084-03-07 12:00, week 1, starting funds by difficulty, base stats recount, one weekly UFO production step |
| `0x14854` | City setup: load `CITYMAPn` and its `.BLD` with n = difficulty + 1, reset many tables, then alien-side setup |
| `0x15400` | New game: place the first X-COM base and its vehicles, then seed one building with brainsuckers and anthropods by difficulty (GOG `0x15620`) |
| `0x6CDD0` | Alien-side setup: clear UFO stock and wave state, first incursion timer (10 h + random(7200) s), place dimension gates |
| `0x6EAB0` | Place one dimension gate (per city) |
| `0x4AC40` | Clock tick: seconds, minutes, hours, days, weeks; calls the hourly, daily and weekly work |
| `0x4AA7C` | Every game minute; calls `0x4AB04` on minutes divisible by 5 and recounts base statistics every 30 minutes |
| `0x4AB04` | Every 5 game minutes: in the human city calls `0x5EAA0`, `0x87858`, `0x92470`, `0x78310`, `0x5F158`, takeover `0x6FD9C`, detection `0x6F964`, `0x63194`, then the incursion timer |
| `0x4ABD4` / `0x4AC24` | The hourly / weekly bundles on their own |
| `0x6D384` | Per-update incursion timer and launching of the chosen wave's UFOs one at a time |
| `0x6CFB4` | Choose an incursion wave (category roll, first wave the stock can pay for) |
| `0x6EDAC` | Weekly UFO production into the stock |
| `0x6DA88` | Spawn one UFO for the current wave slot, set its mission and target (target rule chosen by mission type at `0x6DCF0`..`0x6DD7B`) |
| `0x5DF1C` | Apply a behaviour profile to a vehicle: retreat threshold and mission type (GOG `0x5DAA0`) |
| `0x5760C` | Per-tick vehicle AI driver (GOG `0x573A0`); the rest of the vehicle AI is listed in `../vehicle-ai-spec.md` "Addresses" |
| `0x70140` | Infiltration target choice |
| `0x70A2C` / `0x702E4` / `0x70E6C` | Target rules for mission types 4 / 2 / 5: the Overspawn's building (GOG `0x70AD0`) / (not analysed) / the Overspawn UFO's landing spot (GOG `0x70F00`, same search, not instruction-identical) |
| `0x3B724` | Default flight with random waypoints (GOG `0x3BA20`, identical; `../vehicle-ai-spec.md` section 8) |
| `0x3A910` | Vehicle arrival / mission step; UFO deposit into a building |
| `0x5FDDC` | Add n aliens of one species to a building (capped at 100) |
| `0x705F8` | Find the X-COM base in a building (-1 if none) |
| `0x6F3A8` | Hourly alien growth in every building (in place, species order; jump table at `0x6F370`) |
| `0x6F7D4` -> `0x6F7F8` | Hourly alien movement, per building |
| `0x6F5E4` | Movement target choice (buildings within +/-14 tiles) |
| `0x70ACC` | Returns 1 when a building is less than 10% intact |
| `0x5D288` | Distance `2 x max(|dx|,|dy|) + min(|dx|,|dy|)` |
| `0x5D1D8` | RNG, `random(n)` = 0..n |
| `0x6FC34` | Sum over an organisation's buildings of aliens x species speed x function speed x organisation speed (used by infiltration display or update; not analysed) |
| `0x6FD6C` | Daily shift of the infiltration history |
| `0x6FD9C` | Organisation takeover check |
| `0x6F964` | Detection of infested buildings (up to 5 buildings per run) |
| `0xAC08C` | Start a battle at a building: EAX building, EDX kind (5 = attack on an X-COM base; 0-4 player missions, not analysed), EBX attacking organisation (1 = Aliens), ECX UFO type or -1 |
| `0xAC348` | Battle setup by kind; for kind 5 with attacker Aliens spawns the UFO's crew, otherwise human guards (`0xAEDB0`) |
| `0xAE218` | Spawn battle aliens: kinds 0/2/3/4 from the building's counts, kind 5 from the UFO type's deposit crew without eggs, chrysalises and queenspawn, kind 1 from the UFO type's downed crew |
| `0x705A8` | Building holds an active base known to the aliens (flag or `0xE0CC0`) |
| `0x5F15C` | Base index in a building, or -1 (used by the "known" flag writers) |
| `0x6F738` | Move all aliens of a building to a movement target (after a building battle, from `0xB32AC`) |
| `0xB32AC` | After-battle handling in the city: score, owner penalties, move leftover aliens, clear detection state |
| `0xAFF9C` | Fill the scenario globals before a battle (maps battle kind to scenario type) |
| `0x5FAF0` | Change relation of a towards b by EBX, with knock-on changes for other organisations |
| `0x92470` | Every 5 minutes; among other things queues an organisation raid on an X-COM base (`0x127798`/`0x12779C`/`0x1277A0`: pending flag, building, organisation) |
| `0x99E04` | Every game minute: starts a queued organisation raid as a base defence |
| `0x49B4C` | Count down every building's detection cooldown (called each game minute from `0x4AA7C`) |
| `0x91DB0` | Relation(a, b) <= -50 |
| `0x983DC` | Add to a score category (EAX = category, EDX = amount) |
| `0xB71B4` | Alien alert screen (modal loop; its result sets the game speed) |
| `0x91DE4` | Relation(a, b) >= 75 |
| `0xA4054` | Load a city save game (re-runs city setup, then reads the globals in a fixed order) |
| `0xA3234` | Writes `scenario/savegame.dat` with `"wb"` (likely the save) |
| `0xB1DC0` | After a battle: reload the city save, read `objectr.dat`, `unitr.dat`, `diplor.dat`, then `0xB21A8`, `0xB27B4`, `0xB32AC` |
| `0xB21A8` | Copy finished battle stats into agent records |
| `0x10380` | Hourly police replacement: Megapol relaunches destroyed police hovercars and cars (GOG `0x10390`; the organisation purchases are GOG `0x967E0`) |
| `0x7A474` | Daily agent pool changes |
| `0x6BDAC` | Recount base statistics |
| `0x14060` | Load the city UI sprite sets (`cityovr`, `icon_m`, `vs_icon`, ...) into globals (GOG `0x14210`) |
| `0x10908` | City main loop; each frame it runs the camera follow for the selected vehicle by camera mode (GOG `0x10940`) |
| `0x30C7C` | Draw the isometric city's depth-sorted object list: each vehicle's sprite, then the tiles in front of it (GOG `0x38590`), then its selection brackets, so brackets are never hidden by scenery (GOG `0x311F0`) |
| `0x32690` | Draw four selection-bracket corners around the rectangle in `0xD4CD6`..`0xD4CDC`; AL picks the colour (GOG `0x32C40`) |
| `0x46C1C` | Camera mode 1: centre the view on the selected vehicle (GOG `0x469C0`) |
| `0x4754C` | Camera mode 2: move the view when the selected vehicle nears an edge (GOG `0x47340`); unreachable in play, see `0xD504C` |

## Save file (city), first fields

From the loader's read order (recipe 5 in `README.md`):

| File offset | Size | Global |
|---|---|---|
| 0 | 81 | save name / header (address computed from the slot) |
| 81..95 | 8 x 2 | `0xD4D60`..`0xD4D6E` date and time |
| 115 | 4 | `0xD4D58` ticks per update |
| 157..161 | 3 x 2 | `0xD4E28`, `0xD4E2A`, `0xD4E2C` |
| 173 | 1 | `0xD5060` current city map |
| 174 | 2 | `0xD5064` |
| 176 | 4 | `0xD5068` incursion timer (OpenApoc's `hexa.txt`: "time before next UFO incursion") |
| 180 | 4 | `0xD506C` |

## Patched (GOG) build

`UFO2P.EXE` SHA-1 `e7488bf3de2efeaa3c1c72d3763eeeb35f727c56` (the program the GOG install runs).
Same object layout as v1.0; the data object is identical apart from pointers into the code, so
every data address above is valid for it. The code was recompiled and moved, so function addresses
differ. Matched with `tools/compare_semantics.py` (README, recipe 10):

| v1.0 | GOG |
|---|---|
| `0xB94C0` | `0xBA360` |
| `0x14854` | `0x14A30` |
| `0x15400` | `0x15620` |
| `0x6CDD0` | `0x6CDD0` |
| `0x6EAB0` | `0x6EB10` |
| `0x4AC40` | `0x4AB30` |
| `0x4AA7C` | `0x4A940` |
| `0x4AB04` | `0x4A9D0` |
| `0x6D384` | `0x6D3F0` |
| `0x6CFB4` | `0x6D000` |
| `0x6EDAC` | `0x6EDD0` |
| `0x6DA88` | `0x6DAA0` |
| `0x5DF1C` | `0x5DAA0` |
| `0x70140` | `0x701C0` |
| `0x3A910` | `0x3AC90` |
| `0x5FDDC` | `0x5FB50` |
| `0x705F8` | `0x70650` |
| `0xAC08C` | `0xACB00` |
| `0xAC348` | `0xACDC0` |
| `0xAE218` | `0xAECF0` |
| `0x6F3A8` | `0x6F3C0` |
| `0x6F7D4` | `0x6F800` |
| `0x6F7F8` | `0x6F830` |
| `0x6F5E4` | `0x6F600` |
| `0x6F738` | `0x6F750` |
| `0x70ACC` | `0x70B70` |
| `0x5D1D8` | `0x5CD00` |
| `0x6FD6C` | `0x6FDD0` |
| `0x6FD9C` | `0x6FE10` |
| `0x91DE4` | `0x922B0` |
| `0x91DB0` | `0x92270` |
| `0x6F964` | `0x6F9B0` |
| `0x49B4C` | `0x49A10` |
| `0x983DC` | `0x989C0` |
| `0xB32AC` | `0xB3FA0` |
| `0xAFF9C` | `0xB0B90` |
| `0xB1DC0` | `0xB2A90` |
| `0x705A8` | `0x70600` |
| `0x5F15C` | `0x5EDB0` |
| `0x92470` | `0x92970` |
| `0x99E04` | `0x9A420` |
| `0x5FAF0` | `0x5F830` |
| `0xA4054` | `0xA49D0` |
| `0xB71B4` | `0xB8000` |
| `0xB21A8` | `0xB2E80` |
| `0x5D288` | `0x5CDC0` |
| `0x10908` | `0x10940` |
| `0x30C7C` | `0x311F0` |
| `0x32690` | `0x32C40` |
| `0x46C1C` | `0x469C0` |
| `0x4754C` | `0x47340` |
| `0x14060` | `0x14210` |

### Found in the GOG build only (2026-12-02)

Found while listing every read of the difficulty global (first-infestation-spec.md section 12).
These are GOG addresses; the v1.0 equivalents were not looked up. Data addresses are valid for both
builds.

| Address | Meaning |
|---|---|
| `0x6FD20` | Hourly infiltration rise for every organisation (calls `0x6FC80`, the GOG copy of v1.0 `0x6FC34`) |
| `0xAE410` | Create one battle unit from an agent type into the unit list, stats scaled by difficulty |
| `0xAEAB0` / `0xAECF0` | Add the aliens of an alien-dimension building (table `0x130500`) / of any other building (v1.0 `0xAE218`) to the battle unit list |
| `0xADE30` / `0xADBF0` | Equip a battle unit with / without an inventory |
| `0x98180` | Set the equipment unlock flags from the score thresholds |
| `0xB4B20` / `0xB4B80` | Is soldier item / UFO equipment item EAX unlocked (flags 0..3 / 4..8) |
| `0xB4FA0` | At battle start: relation penalty for a building with no aliens |
| `0x92550` | Organisations' raids on each other |
| `0x97170` / `0x977F0` | Bribe request / bribe cost |
| `0xB0F70` | Write `scenario/scenario.dat` (0xD4 bytes from `0x243FEC`), `building.dat`, `losarea.dat` |
| `0xACD70` | Write `scenario/unit.dat` (the unit list) |
| `0xACDC0` | Battle set-up: add agents, aliens, guards, civilians, then write the battle files (`0xB0F70`) |
| `0xAD630` | Add one X-COM agent to the battle (at most 36) |
| `0xAF7A0` | Add a building's guards; `0xAF130` adds its civilians |
| `0xB44C0` | Pick the map size by headcount from the per-map size table |

| Data | Type | Meaning |
|---|---|---|
| `0xF3ED0` | 47 x 0x6A | Agent types (OpenApoc's `AgentTypeData`); +0x68 is the type id (21 = Corporate Boss, 1..13 = the alien species in order) |
| `0x241D98` | 60 x 0x92 | Battle unit list, written to `scenario/unit.dat`; count at `0x2440D4`, aliens counted at `0x244528` |
| `0x243FEC` | 0xD4 bytes | Scenario block written to `scenario/scenario.dat`; difficulty copied to `0x244098` |
| `0xE0AD0` | i32[9][5] | Equipment unlock score thresholds, row = flag, column = difficulty |
| `0xE0B84` | u8[9] | Equipment unlock flags |
| `0xDFFBC` | i32[4][3] per map (0x30 bytes) | Battle map sizes in chunks (x, y, z) for sizes 0..3 |
| `0x1303E0` | char*[59] | Battle map names (`01SENATE` ... `58UFO8`) |
| `0x130730` | i32[10] | Civilian percentages (0, 15, ..., 150) |
| `0x244524` / `0x244528` / `0x24452C` | i32 | Battle headcounts: non-civilians / aliens / civilians |

### Battle AI files (GOG, 2026-12-02)

| Address | Meaning |
|---|---|
| `0xA61E0` | New game (from `0xBA360`): copy `BRAIN0`, `EXPER0`, `WEAPEXP0` over `TACDATA/BRAIN.DAT`, `EXPERIEN.DAT`, `WEAPEXP.DAT` |
| `0xA5F40` | Save (from `0xA3BA0`): append the three files to the save game |
| `0xA6040` | Load (from `0xA49D0`): write the three files back from the save |

### Research (GOG, 2026-12-23)

See `../research-spec.md`. Data addresses are the same in v1.0.

| Address | Meaning |
|---|---|
| `0xDD7DC` | Research records, 99 x 28 bytes (OpenApoc's `ResearchData`; +1 item rule, +2 topic rule, +3..+5 item kinds, +6/+8/+0xA items, +0xC.. topics) |
| `0xDE2B0` | Per-topic state, 99 x 10 bytes: +0 opened by an event, +1 base, +2 lab (-1 none, 99 done), +4 man-hours done, +8 complete |
| `0xDE690` | Manufacturing records, 43 x 0x32 bytes: +0 enabled, +2 man-hours, +0xA topic rule, +0xC topics, +0x28 cost, +0x30 workshop size |
| `0xE0CA8` / `0xE0CC4` | Debug flags: every topic available / research completes at once (built in 0) |
| `0xAB240` (v1.0 `0xAA7A8`) | Is topic EAX available: item and topic rules, opened flag, overrides for topics 37, 38, 44 |
| `0xAB5F0` / `0xAB6A0` | Item slot / topic slot met (0xFF for an empty slot) |
| `0xAB090` | Can product EAX be manufactured |
| `0xAA2A0` (v1.0 `0xA97A8`) | Build a lab's topic list with statuses |
| `0xAC610` (v1.0 `0xABBBC`) | Use up the items of topics just started; turn used live aliens into corpses |
| `0xAB720` (v1.0 `0xAAC88`) | Hourly research progress and completion |
| `0xAB6D0` | Can agent work in its lab (also for workshops): at its home base, in the current city, current health +0x3C equal to maximum +0x3B |
| `0xABEC0` | Hourly manufacturing progress |
| `0xA6360` | Lab screen; calls `0xAC610` when left with OK |
| `0x4AB30` / `0x4AAB0` | Clock: hourly economy step, skipped while `0xD5060` (current city, 1 = alien dimension) is non-zero |
| `0x3AC90` | Vehicle at a dimension gate: sets vehicle +0x174 (city, 0xFF in transit) and +0x172 (destination); an X-COM vehicle bound for city 0 opens The Alien Dimension |
| `0x57A80` | Vehicle damage; a destroyed vehicle type 33 (Overspawn) opens topic 34 |
| `0x183B0A` / `0x183B3B` | Per-item "unknown" flags, vehicle / soldier equipment (set at game start by `0x14A30`); gate the item's Ufopaedia and details |
| `0xB52A0` / `0xB5320` / `0x4A1E0` | Open the topic of an alien building won / was it opened / can this alien building be raided |
| `0xB3CD0` | Does a mission need a battle (UFO types 1 and 2 do not) |


### Game sequence (GOG, 2026-12-23)

See `../game-sequence-spec.md`, whose last table lists the routines. Additions not in it:

| Address | Meaning |
|---|---|
| `0xF3794` | String group pointers, 52 groups; `0x63800(group, index)` skips `index` strings. Groups: 24 city messages, 37 dialogs and the score screen, 40 weekly funding, 41 main menu, 42 scenario generator, 44 finance, end screens, difficulty and options, 45 message toggles, 50 after-battle lines |
| `0xD4CBC` | Exit code handed to the launcher (0x33 defeat, 0x34 victory) |
| `0xD4D58` | Game speed: 0 pause, 1 slow, 2 normal, 4, 6, 600 ultra |
| `0xDFDCC` / `0xDFDD0` | New game balance 140,000 and grant 92,000 (minus 10,000 / 3,000 per difficulty) |
| `0xE0CA0` | Funding stopped for good |
| `0xE0E88` | Pause flag per message type (the message toggles) |
| `0x1716B4` | Message log, 120 lines |
| `0x13E280` | Organisation event queue, 10 x 8 bytes |
| `0x1304D8` | Score per alien building function (category 7) |
| `0x60BD0` | Defeat check: EAX 1 bad debts (balance < -5,000), 0 no active base |

The launcher `XCOMAPOC.EXE` is a 16-bit program (data segment at file offset 0x4080); the video
player `SMKP.EXE` is a DOS/4G program that `tools/le2elf.py` converts. Their exit code protocol is
in the spec, section 1.
