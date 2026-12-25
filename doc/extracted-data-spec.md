# Extracted data tables: behaviour of the original game

Reverse-engineered notes on the original's data tables and the rules that read them, where
OpenApoc's extracted data or its patches (`data/common_patch`, `data/difficultyN_patch`) had to be
corrected. Written from analysis of the original executables; no original code, decompiler output
or disassembly is copied here.

## Source

- Analysed in the patched GOG build (`UFO2P.EXE` and `TACP.EXE`, the reference build),
  2026-12-24. Addresses are GOG virtual addresses of the ELF conversions.
- Started from the audit in [vanilla-audit/data.md](vanilla-audit/data.md); every rule below was
  read again in the original.

## 1. X-COM recruits' stats (confidence: high)

- Every person (X-COM recruits and the applicant pool included) is created by one routine
  (UFO2P `0x79350`). Each stat is the agent type's base value plus `random(increment)`, which
  is 0 to increment inclusive. The type table is at `0xF3ED0`, 47 records of 106 bytes; stamina is
  at +0x0A (base) and +0x0B (increment), strength at +0x0E and +0x0F.
- X-COM recruits use type 0 (human), 14 (android) and 15 (hybrid, the Alien Grey record):

| Type | Stamina (stored) | Stamina (shown) | Strength |
|---|---|---|---|
| Human (0) | 80 + 0..40 = 80-120 | 40-60 | 40 + 0..15 = 40-55 |
| Android (14) | 120 + 0..50 = 120-170 | 60-85 | 55 + 0..30 = 55-85 |
| Hybrid (15) | 100 + 0..40 = 100-140 | 50-70 | 30 + 0..10 = 30-40 |

- The original stores stamina at twice the value its screens show: the agent screen's stat bar
  and number show the stored value halved (UFO2P around `0x7DF7C`, before the bar is drawn by
  `0x874C0`). Daily training rolls against the stored value (0-199, so up to 200 stored, 100
  shown).

**OpenApoc.** Stamina is kept as the original's stored value x 10, and every screen shows it
through `AgentStats::getDisplayStaminaValue` (stored / 20), which is the original's halving. The
three X-COM agent types in `data/common_patch/gamestate/agent_types.xml` held the shown values
(40-60, 50-70, 60-85) instead of the stored ones, so recruits had half the original's stamina,
and human strength went up to 60. Fixed in the patch: stamina 80-120, 100-140, 120-170; human
strength 40-55. The other stats of the three types already matched the table.

## 2. One projectile per vehicle weapon shot (confidence: high)

- The vehicle fire routine (UFO2P `0x59E20`) creates one projectile per shot (one call to the
  projectile routine `0x543D0`), takes one round and sets the reload to fire delay / 2 plus a
  random part. The other three callers of `0x543D0` (`0x5A5A0`, `0x5AE20`, `0x5B2C0`) also make one
  projectile each, with no loop around the call.
- The vehicle weapon record (`0x129B3C`, 34 bytes) has no burst count, and the projectile routine
  has no case for any single weapon.

**OpenApoc.** `data/common_patch/gamestate/vehicle_equipment.xml` gave the Airguard Anti-Air
Cannon `burst 2`, two projectiles per shot, doubling its damage rate. Removed: every vehicle
weapon fires one projectile per shot.

## 3. Projectile trail sprite rows (confidence: high)

- Both programs keep rows of 36 bytes that say which small sprite is drawn at each point of a
  projectile's trail (battle `0x1B29BA`, 14 rows; city `0x12A100`, 15 rows). Byte 0 of a row is
  the trail length; the sprite numbers follow from byte 1, and 255 is a gap (nothing drawn).
- Battle: a new projectile takes its trail length from byte 0 of its row (`0x5C640`). The trail
  grows by one point per step up to that length (`0x5D693`), and the point *i* from the head is
  drawn with the sprite in byte 1 + *i* (`0x5EDE0`). Sprites stored after the length are never
  drawn (row 9 has two).
- City: the trail length comes from the weapon record (+0x0A) instead, and point *i* is drawn
  with byte 1 + *i* of the row (`0x571A0`).

**OpenApoc.** Both extractors read the sprites from byte 0, so the head was drawn with the sprite
whose number is the length, every sprite moved one point back, the battle trail was made one point
too long (it ran to the last sprite in the row) and the city trail lost its last sprite. Fixed:
the row's first byte is read as the length and the sprites from byte 1. The Disruptor Multi-Bomb
fragment, which `data/common_patch/gamestate/vehicle_equipment.xml` defines by hand, still holds a
copy of the old reading (its first sprite is 35, the length of its row); it is left to the
Multi-Bomb change (vanilla-plan.md milestone 2 item 9).

## 4. Score-based equipment sets (confidence: high)

- Armed units with an inventory (aliens, and the guards of every organisation but the civilians
  and X-COM) get their loadout from two tables of 10 rows: aliens from the alien table (TACP
  `0x2B30E8`, a copy in UFO2P at `0x13A89C`; 8 tiers), the others from the human table (UFO2P
  `0x13ACFC`, a copy in TACP at `0x2B3548`; 12 tiers). Each cell of a row holds, for one tier:
  a weapon, its clip and a clip count; a grenade and a count; two equipment items.
- The battle program (`0x25370`) and the city program (`0xADE30` for aliens, `0xB5430` for
  humans) each pick a row with `random(9)` (0 to 9) **three times, independently**: once for the
  weapon, once for the grenades, once for the equipment pair. Whatever the chosen row holds for
  the tier is given: the weapon in the right hand and the clips in the backpack; the grenades;
  each equipment item that is not 0. A row that is empty for the tier gives nothing.
- So the chance of a grenade or of equipment is the number of non-empty rows out of 10. Empty
  rows: alien grenades tiers 0-3: 10, 7, 4, 2 (none above); alien equipment tiers 0-3: all 10,
  tier 4: 3 (none above); human grenades tiers 0-11: 7, 6, 5, 5, 4, 3, 3, 3, 2, 2, 1, 1; human
  equipment tiers 0-7: all 10, tiers 8-11: 8, 7, 5, 2. Every row has a weapon.
- Alien tier: the number of the seven score thresholds for the difficulty (`0x2B305C`, the same
  in both programs) at or below the tactical-missions score. Human tier: the organisation's tech
  level (record +6) + the week number - 1, plus 3 when the organisation has been taken over by
  the aliens (record +0x11, section 6), clamped to 0-11.
- The battle program creates the weapon unloaded (`0x59EA0`) and then adds the clips only while
  the count is above 0 (`0x25370`); a gun is loaded from those clips. One cell of the human table
  (row 10, tier 4) has a weapon with a clip type but a count of 0, so that guard carries an empty
  gun and no clip. OpenApoc gave at least one clip (`std::max(count, 1)` in the extractor).
  **Fixed**: the count is taken as it is, so that cell gives the gun alone, as in the original.

**OpenApoc.** The extractor (`tools/extractors/extract_agent_equipment.cpp`) stored only the
non-empty rows, and `EquipmentSet::generateEquipmentList` picked among the stored rows, so one
non-empty row was enough for every unit to get the item: alien tier 1 grenades went from 30% to
100%, alien tier 4 equipment from 70% to 100%, human tier 0 grenades from 30% to 100%. Fixed:
the extractor keeps all ten rows (an empty row is an empty entry) and the generator gives nothing
for an empty one. The sets are rules data, so saved games keep their old sets; new games get the
original's chances.

## 5. Damage modifier of X-COM androids (confidence: high)

- The agent type record holds the row of the damage modifier table at +0x58. Types 0 to 33 have
  row 0 (Human), the Corporate Boss (type 5) excepted; type 14 (Android) and type 15 (Alien Grey,
  the hybrid) have row 0 too.
- An X-COM agent reaches a battle through the unit file: the city program copies the type's
  +0x58 into the unit record (UFO2P around `0xAD8EE`), the battle program copies that into the
  battle unit (+0x2BB, TACP around `0x155B6`), and the damage routine (`0x5FEA0`) and the AI's
  damage check (around `0x49F20`) read it there. Nothing else writes the battle unit's row.
- Rows 1 (Mutant) and 2 (Android) of the table (TACP `0x2B1BB8`) are used by no agent type. Row 1
  has the same numbers as row 0; row 2 would make the unit immune to smoke, stun gas, psionic
  blast and anti-alien gas, with 20% stun damage and 60% fire damage.

**OpenApoc.** `data/common_patch/gamestate/agent_types.xml` gave the X-COM android the Android
row, so X-COM androids were immune to gas and psionic blast. Fixed: the Human row, as the
original. The hybrid keeps the Mutant row, whose numbers are the Human row's.

## 6. Equipment tier of organisations taken over (confidence: high)

- When the city program arms an organisation's people (UFO2P `0xB5430`), the tier is the
  organisation's tech level (record +6) + the week number - 1, **plus 3 when the organisation has
  been taken over by the aliens** (record +0x11, organisations-spec.md section 1), then clamped to
  0-11. The rest is section 4.

**OpenApoc.** The human tier came from `Organisation::tech_level` alone (`game/state/shared/agent.cpp`),
so a taken-over organisation's guards were armed like any other's. Fixed: three tiers higher when
`takenOver` is set. The highest set already covers every tech level above its own, so the clamp
needs no code.

## 7. Vehicle weapon ammunition capacity shown (confidence: high)

- The vehicle equipment item record (UFO2P `0x1296A4`, 24 bytes per item) has a word at +0x0A
  after the maximum ammunition (+0x06) and the ammunition type (+0x08). For the weapons that use
  ammunition it is 1, except the Rendor Plasma Gun (2) and the Plasma Multi-System (3). It also
  holds other numbers for engines and alien weapons, which no code reads as a divisor.
- The only reader is the Ufopaedia's vehicle equipment page (`0x8AF8C`): after "Ammo type", when
  the word is not 0, it shows "Ammo capacity" = maximum ammunition / the word (Rendor 140 shown as
  70, Plasma Multi-System 90 shown as 30).
- City combat does not use it: each shot takes one unit of ammunition (`0x5A378`), and reloading
  fills up to the maximum (`0x5E758`). So the field changes only what the page shows.

**OpenApoc.** The extractor did not read the word and the page showed the maximum. Fixed: it is
extracted into `VEquipmentType::ammo_capacity_divisor` and the page shows
`getShownAmmoCapacity()`; firing is unchanged.

## 8. Vehicle armour by side (confidence: medium-high)

- The vehicle type record holds six armour words, which the city program copies into each
  vehicle (vehicle +0x154 to +0x15E). On a hit, `0x57A80` takes the armour word picked by a side
  number 0..5 from `0x5BA00`.
- `0x5BA00` works from the voxel hit in the vehicle's model: the hit point's direction from the
  model's centre, in eighths clockwise from north, minus the vehicle's facing (eighths, 0 =
  north, as its sprites), halved to a quarter: the front quarter (centred on the facing) gives
  0, the rear 1, the right 2, the left 3. A hit on the model's top layer gives 4 and on its bottom
  layer 5, when the voxel one step further out (in x and y) is part of the model, that is, when
  the hit is on the face rather than at its edge.
- So the record's order is **front, rear, right, left, top, bottom**. The X-COM craft carry their
  heaviest armour at the front by this reading (Hawk Air Warrior 15 front, 5 rear, 7 on each
  side and on top, 5 below), which supports it. The facing convention is taken from the sprite
  order; it was not traced further.

**OpenApoc.** The extractor read the six words as rear, top, right, left, bottom, front, so a
hit on the front used the bottom armour, from behind the front's, from above the rear's, and from
below the top's. Fixed: the record's order above.

OpenApoc also picked the side from the projectile's direction added to the vehicle's
(`Vehicle::handleCollision`), which gave the wrong side for shots at an angle: a shot from the
north-east on the front of a craft facing north used the left armour. **Fixed**:
`Vehicle::hitSide` applies the rule above to the hit voxel of the vehicle's voxel model, with
the vehicle's facing rounded to eighths. The original's model is one footprint slice over the
model's height, so "bottom layer" and "top layer" are read in OpenApoc's models as "no voxel of
the model below" and "no voxel above"; for the extruded footprints the extractor builds these
are the same layers. Test `test_og_vehicle_hit_side`.

## 9. Doodad animations (confidence: high)

- Both programs keep a table of doodad animations, one record per doodad type (types count from
  1): a frame count and a list of frame numbers into `ptang.pck`. The city program's records hold
  up to 32 frames (66 bytes each, VA `0xD8EC4`, file offset `0x13A568` in v1.0); the battle
  program's up to 20 (42 bytes each, VA `0x1B1FD0`, file offset `0x201A74`).
- A doodad's age counts frames, not ticks: it goes up by one every 2 game ticks (at speed 1 every
  other tick, at faster speeds by half the ticks of each update), and the doodad shows the record's
  frame at its age. It ends when the age reaches the frame count; the city's smoke fume (type 12)
  starts again instead while its source is alive.
- Some records repeat or reverse frames: the city's type 4 is 26 27 28 27 26, type 5 shows
  frames 34 to 41 twice each, type 11 (subversion) plays its 12 frames close to three times
  (32 frames). The city's infiltration doodads are 126-143 (18 frames) and 144-159 (16).
- The battle program's explosion records 9 to 17 are the nine pieces of an explosion (one frame
  column each, frames 68 + piece, then 79, 88, 97, 106 + piece); record 8 is 78, 77.

**OpenApoc.** The extractor typed the frame ranges in by hand and gave each frame one tick (two
for a few). Most doodads therefore ran twice as fast as the original's, type 4 showed one frame,
the subversion doodad stopped after 6 frames, and the infiltration doodads were one frame off.
Fixed: the frames come from the two tables, each shown for 2 ticks. Doodads 16, 17 and the city's
12 are OpenApoc's own (no matching record) and keep their hand-typed frames.

## 10. The base minimap (confidence: high)

- The city program's minimap colour table (one palette index per city tile type, file offset
  `0x13D8D4`, 957 entries, one per `citymap.dat` record) is what the extractor reads. The base
  screens draw the 100 by 100 city cells from it: for each cell, the highest of the 10 layers
  whose tile has a non-zero colour gives the pixel; index 0 means no colour.
- Bases are then drawn over it: for each base's building, the cells inside the building's
  rectangle where any layer holds a tile with the basement flag (city tile record byte +0x20)
  take palette index `0xFF` (yellow). Then one building takes `0xFC` (red) on the same cells:
  the building held in `0xD4D78` when there is one (by its use, the building offered on the
  buy screen; not traced further), otherwise the current base's building.

**OpenApoc.** The colours, the layer rule and the two marker colours match. OpenApoc filled the
whole building rectangle, so buildings that do not cover their rectangle showed square blocks.
Fixed: only the cells with a basement tile are marked.

## 11. City tile and battle map part records (spot check; confidence: medium)

- City tile records (`citymap.dat`, 52 bytes): the city program's own tile editor (a debug
  screen) cycles byte +0 through 5 values (tile type), +1 through 3 (road type), the four
  connection bytes and the four level-change bytes (-1, 0, 1), +0x0E as a flag (landing pad),
  +0x0F through 3 (walk type) and +0x20 as a flag (basement). This matches the extractor's
  `citymap_tile_entry`.
- Battle map part records (86 bytes, four tables for ground, left wall, right wall and scenery):
  the battle program reads words at +2 and +4 (explosion power, depletion), bytes at +8, +9, +11,
  +0x3A (size), +0x3C (damaged part), +0x40 (animation length), +0x44, +0x45 (door), +0x47
  (floor), +0x48 (grav lift), +0x4F (movement cost, the most used), +0x51 (height) and +0x52 to
  +0x55 (support), all matching the extractor's `BattleMapPartEntry`.
- The three bytes at +0x37 to +0x39, which the extractor calls `unused01`, are read: they are a
  signed x, y, z offset added to a cell's position to make the point a unit fires at when it
  fires at a map cell rather than at a unit (the scenery part's when the cell has one, else the
  ground's). **Fixed** by the units lane (commit 722ae130): the extractor reads them into
  `BattleMapPartType::aimOffset` and `BattleUnit::getTileAimPosition` aims there
  (doc/battle-rules-spec.md section 5); it is the same field.

## 12. Unit hit shapes (confidence: high; prone facing: medium)

- The original hits units through flat shapes in `tacdata/unitloft.dat` and `.tab` (loaded at
  TACP `0x14769`..`0x14782`), not through `loftemps.dat`, the map parts' file. Same format: width,
  height, then rows of 32-bit words, top bit first; 22 entries.
- A shape is stood up over the unit's body, from its feet to its stance height (both included),
  and centred on the unit's position, the centre of its footprint (doc/battle-vision-spec.md,
  "Aiming at a unit and the line of fire").
- The shape index (unit +0x108) starts as the agent type's (+0x3E) and is set again by `0x4F470`
  at every stance change and step:

| Kind | Shape |
|---|---|
| humanoids (human 0, anthropod 6, skeletoid 7, 14 and up), not lying down | 5 |
| humanoids lying down | 11 + facing (see below) |
| multiworm egg (1), chrysalis (5) | 11 + 2 x (facing / 2) |
| brainsucker 2, hyperworm 4, spitter 8, popper 9, micronoid 13 | 3 |
| multiworm (3) coiled (1x1) | 5 |
| multiworm stretched | 11 + facing (see below) |
| megaspawn 10, psimorph 11 | 20 |
| queenspawn 12 | 21 |

- Shapes: 3 a disc 9 wide (61 voxels), 4 a disc 11 wide (97), 5 a disc 13 wide (137), 10 a disc
  23 wide (421); 11 to 18 a body lying down, about 37 long and 12 wide, in a 48x48 frame (14 and
  18 in 24x48), turning clockwise in eighths; 19 a disc 33 wide (861), 20 a solid disc 41 wide in a
  48x48 frame (1313), 21 a disc 48 wide (1871). A large unit is therefore a solid disc over its
  four tiles, the same from every side.
- Stance height: the agent type's height (+0x3C: humans 32, grey 24, egg 18, brainsucker 10,
  multiworm 16, hyperworm 10, chrysalis 20, popper 16, micronoid 8, the large units 70) standing,
  18/32 of it kneeling, 6/32 lying down.
- **Original bug, not copied (prone facing):** shape 11 + f is the body of facing f + 1: for a
  unit lying north-east (facing 1) the original takes 12, which lies east-west; for south-east
  (3) it takes 14, which lies north-south; for north-west (7) it takes 18, head north. Nothing
  in the code turns the facing, and the footprint (`0x4DAA0`, `0x1C410`) does follow the facing,
  so the original's body lies one eighth off its own footprint. The fork takes
  11 + ((f + 7) mod 8): north 18, north-east 11, east 12, south-east 13, south 14 and so on, the
  body along its footprint. The orientation was read from the bitmaps.
- The agent types' starting index (+0x3E: humans 5, egg 10, brainsucker 3, multiworm 10,
  hyperworm 4, chrysalis 10, spitter, popper and micronoid 5, megaspawn and psimorph 19,
  queenspawn 20) holds only until a unit's first stance change or step. The fork always uses the
  `0x4F470` table, the state every unit is in once it has moved.

**OpenApoc.** The extractor built the bodies from `loftemps.dat` indices: humans a 22-wide disc
(392 voxels a slice, three times the original's), small aliens the map parts' discs 3, 4 and 5,
worms, eggs and chrysalises a 5-wide log along y that never turned, and a large unit's eight cells
from logs 19, 10, 98 and 102 by facing (a Megaspawn was two thin slabs 24 apart, hit far less often
from the side than from the front, #1713). Heights were the stance height + 4, kneeling the
height - 10 + 4, prone 16 + 4. Fixed (`extractAgentBodyTypes`):

- the shapes of the table above from `unitloft.dat`, a 24x24 window for each tile of the
  footprint (`LOFTEMPS:dat:tab:index:x:y`, the window form of `Data::loadVoxelSlice`), the shape
  centred on the footprint; large units shape 20 (queenspawn 21) for every facing, cut into their
  four tiles and two levels;
- the body from the feet to the stance height, both included: humans 32 standing, 18 kneeling, 6
  lying down; kinds that cannot stand (multiworm, chrysalis) keep their full height in OpenApoc's
  "kneeling" and "prone"; downed units keep OpenApoc's 8 (16 for the large ones), the dead have no
  body;
- the egg and the chrysalis keep OpenApoc's footprints (1x1, and the chrysalis the prone one);
  where the shape is larger than the footprint, the window around the centre is used.
- Not changed: `AgentBodyType::height` (OpenApoc's heights + 4, used for the tile bounds, drawing
  and passability) and `muzzleZPosition` (the muzzle; doc/battle-vision-spec.md, "Aiming at a
  unit and the line of fire").

Open questions: the original's size of an egg and a chrysalis (`0x4DAA0` leaves them as created)
and the stance height and shape of an unconscious unit were not traced. The base turrets'
bodies (`data/common_patch`, OpenApoc's own) still use `loftemps.dat`.
