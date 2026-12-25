# Battle maps: behaviour of the original game

Reverse-engineered behaviour notes on how the original picks and builds a battle map, written
from analysis of the original executables. They contain no original code, decompiler output or
disassembly; the raw analysis stays in the private reverse-engineering workspace.

## Source

- Analysed in the patched GOG build (`UFO2P.EXE` and `TACP.EXE`, the reference build),
  2026-12-24. Addresses are GOG virtual addresses of the ELF conversions.
- Started from the audit in [vanilla-audit/maps-agents-ufopaedia.md](vanilla-audit/maps-agents-ufopaedia.md)
  (M1-M7); every rule below was read again in the original.

## 1. Building function to battle map (confidence: high)

- The city program keeps one 16-bit map number per building function (table `0xDF8A2`,
  indexed by the function number, 1-based map numbers). The map files are named by that number
  (`32POWER` is map 32).
- Most functions use their own map. The functions with no map of their own use another one:

| Function | Map used |
|---|---|
| 9 Sensodrome | 50 `50SENSO` |
| 13 Car Park | 12 `12SHOPS` |
| 16 Hotel | 15 `15ACPOSH` |
| 17 Atmosphere Processor | 18 `18HYDRO` |
| 24 Car Factory | 25 `25FLYER` |
| 29 Ruins | 28 `28SLUMS` |
| 31 Space Ship | 8 `08PORT` |
| 34 Outdoor Parks | 11 `11PARK` |

- Function 32, Power Station, uses its own map, `32POWER`.
- No city of the five has a building with function 13, 16, 17, 29, 31 or 34 (counted in the
  extracted buildings of all five difficulty maps), so of these only the Car Factory and the
  Sensodrome substitutions matter in play.

**OpenApoc.** The extractor (`tools/extractors/extract_buildings.cpp`) uses the function number
minus one as the index into its list of map names, with substitutions for the functions without
a map. The substitution meant for function 31 (index 30) was written for index 31, which is the
Power Station, so every Power Station was fought on the Space Port map. Fixed: the substitution is
now on index 30. The substitutions for functions 13, 17 and 29 differ from the original's
(`11PARK`, `20WATER`, `11PARK`), but no city building has those functions, so they are left as
they are.

## 2. Who defends a base (confidence: high)

When the city program sets up a base defence (UFO2P `0xAD240`, called from `0xACDC0` for battle
kind 5):

- It goes through the person records in order and takes those that exist, are not marked out of
  the game (+0x21: set for the records of dead or dismissed people and the unused ones, cleared
  on hiring) and are in the same city as the battle. A person counts when they are in the base's
  building, or when they are an agent (class 0) in a craft parked in that building. Staff in a
  craft do not count.
- People are counted by class (+0x23): 0 agents (all X-COM soldiers, androids and hybrids
  included: hiring sets the class to 0), 1-3 the three staff classes.
- Turret places (`0xB5020`): 4 for every finished base cell (its "under construction" byte +0x56
  is 0) whose sector is 23 or 24, the two turret facilities; at most 12.
- The X-COM side gets 36 minus the turret places. If more people count, **every class is cut in
  proportion**: class count x places / people, rounded down. The first ones of each class in
  record order take part.
- The turret places are added to the battle's unit count; the turrets themselves come from the
  map (section 3).

**OpenApoc.** `BattleMap::createBattle` took the agents in the parked craft, then the soldiers in
the base, then staff whose home was the base (even when out), up to 36: staff were the ones left
out, and turrets took no places. Fixed in `BattleMap::getBaseDefenders`. OpenApoc's sector numbers
for base facilities are the original's + 15 (the extractor puts the 16 corridor sectors first),
so the turret facilities are the Security Station (sector 38, the original's 23) and the Advanced
Security Station (39, the original's 24). OpenApoc keeps its agents in a map by ID, so "record
order" is the order of the agents' IDs.

## 3. Map codes 0xE6-0xED and the base turrets (confidence: high)

- After the map is built, the battle program (TACP `0x24390`) scans the scenery byte of every
  tile for the values 0xE6 to 0xED. It does so **only in a base defence** (the scenario type is
  2, called from `0x107ED`), and only when the scenario flag `0x1ED2C8` is set, as it is for the
  city program's battles.
- Each such tile becomes an X-COM unit of kind 21 (immobile, handled like eggs and chrysalises)
  standing on that tile, and the tile's scenery is cleared. Its turret kind is the value - 0xE6.
  Kind 2 gets a Megapol Plasma Gun in the right hand and two Megapol Plasma Pods in the backpack
  (the gun starts unloaded); kind 4 gets a Disruptor Gun in the right hand. Other kinds get
  nothing, but no map uses them.
- In the base map only sector 23 holds such codes (232, kind 2, four tiles) and sector 24 (234,
  kind 4, four tiles): the plasma turrets of the Security Station and the disruptor turrets of the
  Advanced Security Station.
- Kind 21 takes its stats from agent type record 5 (the record whose unit kind, +0x68, is 21):
  health 500, accuracy 40 stored (60 in OpenApoc's terms), reactions 44, stamina 80, strength 10,
  psi defence 100, armour 35 on every part, damage row 22 (gun emplacement). OpenApoc's extractor
  names that record "Corporate Boss" from the name table.
- In every other map, values 0xE6-0xED are ordinary scenery features (for example 143 tiles of
  tile 230 in the Power Station's first sector), since the scan does not run there.

**OpenApoc.** The extractor already turned these codes into turret spawn points in the base map
only, which is the original's rule. But the turrets were made up: a "laser" turret with a built-in
laser (damage 26, accuracy 95, 30 recharging shots) and a disruptor turret with the Devastator
Cannon's damage, range and accuracy at a quarter of its fire delay, both with no armour. Fixed:
the plasma turret (`AGENTTYPE_X-COM_BASE_TURRET_PLASMA`, sector 23) holds a Megapol Plasma Gun,
loaded with one Plasma Pod, and a second pod in its other hand (`BattleMap::createBattle` adds the
spare); the disruptor turret holds a Disruptor Gun; both have armour 35 on every part. The
made-up weapons are gone. The other stats in the patch already matched record 5. A destroyed
turret's items are recovered like any dead X-COM unit's; whether the original recovers them was
not traced.

## 4. Alien dimension filler sectors (confidence: high)

- The map builder (UFO2P `0xB0F70`) loads the building map's own sector list and then, for the
  alien buildings, appends the sectors of a shared filler map:
  - maps 39 Incubator, 43 Sleeping Chamber, 44 Organic Factory and 47 Maintenance Factory take
    `60ALIEN2` (15 sectors, all 1x1 except sector 03, 1x2; each 0 to 1 copies);
  - maps 40 Spawning Chamber, 41 Food Chamber, 42 Megapod Chamber, 45 Alien Farm and 46 Control
    Chamber take `59ALIEN1` (16 sectors, all 1x1, each 0 to 1 copies);
  - 48 Dimension Gate Generator takes none.
- The filler directories have no `BUILDING.DAT` and no `MAPUNITS`: their tiles are numbers into
  the building's own tile set, so the same filler room looks different in each building. The two
  groups match the two chunk sizes (24x24x7 for the 60ALIEN2 group, 28x28x5 for 59ALIEN1).
- The building's own sectors are one 2x2 and two 1x1 sectors, all mandatory, and the size table
  (`0xDFFBC`) gives 3x3x1 at every unit count; the fillers fill the other three chunks.

**OpenApoc.** The extractor never read the two filler maps, so a 3x3 map could not be completed
and the battle fell back to a 3x2 map of the building's own three sectors. Fixed: the extractor
adds the filler sectors to each of the nine maps as `SEC59_nn` / `SEC60_nn`, with tiles from the
building's tile set (sector files `<map>_59_nn` / `<map>_60_nn`), and the maps are built at 3x3.

## 5. Sector placement (confidence: high)

The map builder (UFO2P `0xB0F70`) places the sectors on a map of the size chosen from the unit
count (`0xDFFBC`; see doc/first-infestation-spec.md section 7). Each sector record has a size in
chunks and a minimum and maximum number of copies (its `.SDT` file); a sector "fits" when it is
no larger than the map on any axis.

- **Placing a sector** (`0xB1AE0`): pick a random origin, `random(map - sector)` on x, then y,
  then z; if any chunk there is taken, take the first free origin scanning x (outer loop), then
  y, then z (inner loop). If there is none, the placement fails. A placed sector takes one of
  its copies (and one of its required copies while it still needs any).
- **Mandatory phase** (`0xB1820`): among the sectors that still need copies and fit, take the
  largest by volume, at random among equally large ones, and place it. Repeat until no sector
  needs copies or a placement fails (the phase then ends; the remaining copies can still come in
  the next phase).
- **Optional phase** (`0xB1A00`): among the sectors that still have copies and fit, take one at
  random and place it; if it does not fit anywhere, it is dropped. Repeat until none is left (the
  original also stops when every chunk is taken, which gives the same map).
- Nothing forces the map to be complete: chunks no sector covers stay empty.

**Bug not copied.** Both random picks draw `random(n)` over the n candidates, which returns
0..n, and both 0 and 1 give the first candidate, so the first sector in file order is twice as
likely as each of the others. OpenApoc picks evenly.

**OpenApoc.** `BattleMap::generateMap` had its own algorithm: it insisted on a complete map,
packed sectors by moving them around, and fell back to other sizes and to a fixed big-to-small
fill when it could not complete one. Fixed: with the original's size table (every map but the
base), `BattleMap::generateOriginalMap` places the sectors by the rules above and the battle is
built on that map whatever it looks like. OpenApoc's own generator is kept only for maps without
a size table.

## 6. Entrances in the alien dimension (confidence: high)

- Whenever a sector is placed (`0xB2170`, for every placement of the map builder), if the battle
  is in the alien dimension (`0xD5060` non-zero), the building's function is not 9 (the
  Dimension Gate Generator; alien functions count from 0, Incubator) and the sector is 2x2, each
  of its chunks on a map edge clears that edge's bit in the map's entrance mask (`0x244570`):
  north (y = 0) bit 0, east (x = last) bit 1, south (y = last) bit 2, west (x = 0) bit 3.
- The player's squad then cannot enter from the side of the big room. In a 3x3 alien map the
  2x2 room always touches one north-or-south and one east-or-west edge, so two of the four
  entrances stay open. The gate map is one 2x2 sector on a 2x2 map, which would close every
  edge, hence the exception.

**OpenApoc.** The entrance mask came only from the map's `allow_entrance`. Fixed: the battle
keeps the closed edges in `Battle::closedEntrances` (saved with the battle), set when the map is
filled; they are taken out of the edges used for the squad's spawn blocks and placement.

## 7. Base defence map (confidence: high)

The base map builder (UFO2P `0xB4590`, extent in `0xB48D0`) works on the base's 8x8 grid (base
record `0xD942E` + base x 0x2BE): byte +0x16 + y x 8 + x is the cell's sector number in
`37BASE` (0 = earth; corridors and facilities otherwise), and byte +0x56 + the same index is
set while the cell's facility is being built.

- The map is the **bounding box of the cells whose sector byte is not 0**, one level high.
- While the box is more than 36 chunks, the longer side is shortened by one (the y side when
  both are equal). Only the cells of this shortened box, counted from the box's top-left corner,
  are filled; the map itself keeps the full box's size, so the cut cells on the far side stay
  empty (a 2x2 facility starting inside the shortened box is still drawn whole).
- Each filled cell gets its sector, earth cells included. A cell under construction gets a
  construction site instead: sector 34 (1x1) when the facility's size in the facility table
  (`0xDC010` + sector x 16, byte +5) is 1, else sector 35 (2x2).

**OpenApoc.** `BattleMap::generateBase` always built the whole 8x8 grid and left facilities
being built out, showing the corridor or earth under them. Fixed: it builds the original's box
and cut, with the construction sites (OpenApoc's sectors 49 and 50, its base sector numbers being
the original's + 15). The earth sectors next to a construction site are capped like those next
to a finished facility (an OpenApoc touch: it has 16 earth variants where the original has one).

## 8. Doors (confidence: high)

Read in TACP_GOG, 2026-12-25. A map cell holds four part numbers (ground, left wall, right wall,
feature) at `0xE4D60`; 0 is an empty slot. The part records are the four 86-byte tables of
[vanilla-audit/second-audit.md](vanilla-audit/second-audit.md) A1 (`0xF46D0`, `0xF9CD0`,
`0xFF2D0`, `0x1048D0`): +0x3E animation start, +0x40 animation length, +0x44 door, +0x45 closed,
+0x4C the alternative part.

- **Opening** (`0x4E1A0`, called for each closed door wall next to a unit by `0x4DD90` and
  `0x4E750`): it plays DOORWHSH, takes a free entry of the 75 door animations (`0x279860`, 0x16
  bytes each), keeps the closed part's number there (`0x279ED2`) and **at once puts the closed
  part's alternative (+0x4C) in the wall's slot**. The animation then runs over the cell, with the
  closed part's frames (+0x3E, +0x40).
- **A door whose alternative is 0** gets 0 in its slot: while open, the wall is simply not there.
  Nothing is drawn after the animation, and nothing blocks sight, fire, gas or explosions there.
- **Closing** (`0x4E940`): 60 counts after the animation ends, if the slot still holds the
  alternative (0 for such a door), and nothing stands in the way (`0x4EC30`, else it waits another
  60), the animation runs backwards and the kept closed part goes back in the slot.
- Data: in every UFO tileset the closed doors are left walls 43/44 and right walls 38/39. In
  `51UFO1` to `54UFO4`, `57UFO7` and `58UFO8` their alternative is the open part (left 45, right
  40). In `55UFO5` (the Bomber) and `56UFO6` (the Escort) it is 0, although both tilesets have an
  open part in the same place. So in the original the Bomber's and Escort's doors leave an empty
  doorway while open.

**OpenApoc** swapped a door's part for its alternative only when it had one, so the Bomber's and
Escort's doors kept their closed part while open: units walked through, but sight and fire were
blocked and a closed door was drawn (upstream issue #1351). Fixed:
`BattleMapPart::isOpenDoorWithoutPart` (an open door that has no open part) makes the part draw
nothing outside its animation (`TileObjectBattleMapPart::draw`), have no voxels
(`getVoxelMap`) and be absent for gas, fire and explosions (`BattleHazardMap::getPart`). The data
is not changed. Test: `test_og_ufo_doors`.

**Not changed:** the original swaps the part when the door starts opening and plays the animation
over the open state; OpenApoc plays the animation first and swaps at its end, so for the 6 frames
of the animation an opening door still blocks.

## 9. Moving straight up or down: lifts (confidence: high)

Read in TACP_GOG, 2026-12-25. A step between two cells (`0x4B0E0`; large units `0xB3940`, small
`0x4B140`) first checks the destination (`0xB4770`), then, for a step straight up or down,
`0x4C350`. Flags: bit 0 walks, bit 1 flies, bit 2 large.

- **Destination** (`0xB4770`): refused when its ground's movement cost is 255, or it has a feature
  whose movement cost is 255. With no feature, a floor ground is enough to stand on; a cell with
  neither stands only in a lift column (a lift in this cell and the one above or below), for a
  flyer, or above a full-height (39) passable feature. Then the head room (`0x4F970`): when the
  standing height of the cell plus the unit's height (32, large 72) is above 40, the cell above
  must have no floor ground and no feature other than a lift.
- **Lift column** (`0x4C530`): both cells of the step (same x and y) hold a lift part (ground or
  feature +0x48).
- **Straight up or down** (`0x4C350`): a walker may do it only in a lift column. A flyer may also
  do it outside one, unless the cell it rises into, or the cell it sinks out of, has a floor ground
  or any feature. **A floor or a feature in a lift tile never stops a lift step**, and there is no
  check of the cell above the start.
- Large units check only their base column for a straight step; the head room of all four.

**OpenApoc** had the lift rule only partly:

- it checked the tile above the start for a floor before going up, and refused going down out of
  a tile with a floor, also in a lift column. A lift tile that also has a plain floor (`GD_20` with
  the lift feature `FT_63` in `15ACPOSH`, `GD_35` with `FT_220` in `12SHOPS`, and one in
  `05RESCUE`) cut its column in two (upstream issue #1696);
- it let any unit go straight down from a lift tile into a tile below with no lift: the lift
  pads over plain floor in `01SENATE`, `11PARK` and `26LFLYER` (upstream issue #1558).

Fixed in `BattleUnitTileHelper::canEnterTile`: a straight step where both tiles have a lift (any
of the four for a large unit) skips the start's head check and the floor check going down; a
straight step down from a lift tile into a tile without one is refused for walkers, and for flyers
when the lift tile has a floor ground or a feature. Lift tiles shared with an impassable feature
(`06OFFICE`'s `FT_31`/`FT_32`, movement cost 255) stay impassable, as in the original. Upstream PR
#1697 cleared the solid ground of every lift tile, which would also have opened those. Test:
`test_og_lift_column`.

**Not changed:** OpenApoc's other step rules (stairs, head room, a large unit's columns) are its
own and were not compared in full.
