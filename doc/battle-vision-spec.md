# Battle vision range

How far a unit sees in the original battle program (TACP_GOG) and what the fork does. Addresses
are TACP_GOG. Fine units: 24 to a tile across, 40 to a level (see
[battle-rules-spec.md](battle-rules-spec.md)).

## 1. Distance

`0x1F1F0` measures a distance between two fine positions. With a and b the larger and smaller of
the x and y differences and c the z difference:

- across = 2a + b;
- up = 2c;
- distance = max(across, up) + min(across, up) / 2 (rounded down).

A tile along an axis is 48, a diagonal tile 72, a level 80. Each unit's loop (`0x72530`) only
considers units of other organisations whose distance from the eyes (z plus 4/5 of the unit's
height) is below 1200: 24 tiles along an axis, 16 diagonally, 14 levels straight up.

## 2. View cone and line of sight

A unit within range must also be in the view cone (`0x63100`). `0x4AE20` turns the horizontal
difference from the viewer to the target (fine units) into one of sixteen sectors, clockwise from
-y, with boundaries at the slopes 1:4, 2:3, 3:2 and 4:1 of each quadrant (so not exactly every
22.5 degrees). The viewer's facing (+0xEE, eighths from -y) times two may differ from the sector by
at most 3 either way: a cone of seven sectors. `0x4AFA0` gives the elevation in nine steps (4
level) and the cone allows four steps either way, so height never takes a unit out of the cone.
There is no exception for units that cannot move.

The eye is at the unit's height in its stance times 4/5 above its position: the stance height
(+0xCE) is the type's height (+0xD0, agent type +0x3C, 32 by default) standing, 18/32 of it
kneeling and 6/32 prone (`0x4D220`, `0x4D2D0`, `0x4D270`). The ray aims at the target's eye
the same way.

A spitter (kind 8) sees a unit in its cone closer than 33 fine units without the line-of-sight
ray; others need the ray `0x73780`.

The ray walks from eye to target one fine unit at a time and pays 2 a step along the main axis, 3
a step that also moves on the other horizontal axis, and 2 more for a step that changes height:
the same measure as section 1. Entering a tile with smoke adds 8 x its strength, with anti-alien
or stun gas 4 x its strength, with fire nothing (see
[explosions-and-hazards-spec.md](explosions-and-hazards-spec.md) 3.7). A solid voxel of a map
part stops it. The ray fails when the sum reaches the budget: 1200, or 1800 when the target is a
psimorph (kind 11). A target with a working cloaking field (`0x75FA0`) starts the sum at 600.

So without smoke a unit is seen to the range of section 1; a cloaked unit to half of it; a
psimorph to the same range, but through more smoke.

## 3. Fork

OpenApoc had a fixed 20 tiles as a circle on the map (z ignored) and half for cloaked targets.

- `VIEW_DISTANCE` is 25 tiles (the budget of 1200 at 48 a tile), used for the rays to map blocks
  and for the hazards' smoke cost (`BattleHazard::updateTileVisionBlock`).
- `BattleUnit::getSightDistance` is the measure of section 1 for a difference in tiles;
  `isWithinVision` requires it below 1200.
- `BattleUnit::getSightBudgetLeft` is the budget for a target (1800 for a psimorph, less 600 when
  cloaked) less the distance; `calculateVisionToUnit` refuses a target when nothing is left and
  gives the rest to OpenApoc's ray (`TileMap::findCollision`) as tiles of 48 on top of the straight
  distance, where the smoke is paid.

- `BattleUnit::getDirectionSector` and `isInViewCone` are the cone, used by `isWithinVision` for
  every unit (OpenApoc gave units that cannot move all-round sight and used a 90-degree cone
  along an axis); `getEyeHeight` gives the eye for `getEyeLocation` and the ray's end on the
  target (OpenApoc used the full height); a spitter skips the ray within 33 fine units.

## 4. Revealing the map

The map is revealed one line-of-sight block at a time: the boxes of tiles each map sector lists
(LOS records of the `.SLS` files, `BattleMapSector::LineOfSightBlock`). A tile is shown once its
block is seen.

### 4.1 When a block is revealed

- **Standing in it.** A player unit that enters a block reveals it (`0x47650`, from the step
  routine).
- **The terrain pass** (`0x74050`). Every conscious player unit runs it once every 54 counts of
  the battle clock (1.5 s), staggered by unit slot (`0x64B60`); in turn-based play the schedule
  runs on the counter `0x27A0F0`.
- **Battle start** (`0x119E0`). In a base defence every block is revealed. Otherwise every
  conscious player unit runs the terrain pass eight times, once per facing (a look all round),
  then reveals its own block.
- **Seeing a unit** (`0x727A0`). When a player unit sees a unit, the block that unit stands in is
  revealed, at every sighting.
- **Seeing a corpse** (`0x72AE0`, once a second): a dead unit of another side seen for the first
  time (within 1200, in the cone, in line of sight) reveals its block.
- **Destroying a part** (`0x648D0`). When a player unit destroys a ground, left wall or right wall
  part and the slot is then empty, the block of that tile is revealed, and the block on the other
  side of the part if different: below for a ground, x-1 for a left wall, y-1 for a right wall.

### 4.2 The terrain pass

- The eye is the unit ray's (section 2).
- Every block the side has not seen yet is tried, in block order, when its levels are near: the
  unit's level lies from one below the block's lowest level to one above its highest, or a scan
  level lies inside the block. The scan level goes up by one every time the pass runs for unit
  slot 0 (once every 1.5 s) and wraps at the map's height (`0x292F24`). There is no limit on the
  number of blocks tried.
- The ray aims at the block's target tile, a tile set in the map data (record +0xE, +0x10, +0x12):
  its middle, 15 fine units above its floor. On the CD's 478 sector files the target is always
  inside its block and on its lowest level; for 89% of the blocks it is the middle tile of that
  level (the lower one when the size is even), the rest are placed by hand.
- A block is tried only when the target is closer than 1200 (section 1) and inside the view cone
  (section 2).
- The ray (`0x75460`) walks and pays like the unit ray (section 2), budget 1200, smoke included,
  and stops at the target, at the map's edge or at the first solid voxel of a map part. Units do
  not stop it.
- Every tile the ray enters reveals its block. A ground, left wall or right wall that stops the ray
  at the point where it enters a tile hides that tile: so a wall or a closed door seen from the
  outside does not reveal the tile it belongs to. A feature that stops the ray reveals its tile.

Original bug, not copied: when a feature stops the ray in a tile it has just entered, the
original steps the tile back by one on every axis the ray moved forward on, so the feature's tile
is revealed only when the ray goes down or towards smaller x or y. The fork reveals the feature's
tile whatever the direction.

A closed door hides what is behind it unless the map's own block spans the door; then standing in
the block reveals both sides, as in the original (the Transporter, the Fast Attack Ship and one
Bomber door, #1348).

### 4.3 Fork

OpenApoc tried the first 45 unseen blocks with one ray each to a point it made up (the block's
middle at the unit's level, or a corner near the sight line), and revealed the target block when
the ray hit something inside it, so a wall of the far tile revealed that tile (#1348, #356). With
45 or more unseen blocks it cast 45 fixed rays and revealed every tile they passed, the hit tile
included.

- The extractor reads the target tile (`LineOfSightData::target_x/y/z`) into
  `LineOfSightBlock::target`; `getRevealTarget` falls back to the middle of the lowest level for
  blocks without one (OpenApoc's own maps and older saves).
- `TileMap::findCollision` sets `Collision::hitOnTileEntry` when the hit is at the first point of
  the line in its tile.
- `BattleUnit::calculateVisionToTerrain` is the pass of 4.2 (the scan level is the battle time in
  units of 1.5 s, modulo the map's height); `revealLosBlock` reveals a block.
- `calculateVisionToUnits` and the single-target refresh reveal the block of a unit seen.
- `Battle::initBattle` gives every conscious unit the look all round before its first refresh.
- Test: `tests/test_og_map_reveal.cpp` (no tile behind a closed UFO door revealed without a ray or
  a spanning block; blocks behind a soldier seen at the start).

Not changed:

- The pass runs on every vision refresh of a unit (each step, turn, stance change and nearby map
  change), not on the 1.5 s schedule, and for every side: the fork's AI reads each side's
  revealed tiles (`battleaioriginal.cpp`). Open question: whether to follow the original's
  schedule and player-only reveal.
- Corpses and destroyed parts: the fork re-runs the refresh of units near a changed tile instead
  of revealing the blocks directly.
- Where blocks overlap the fork uses the last block for a tile, the original the first.

Open questions:

- `0x240C0` shifts the eye by facing when a hand holds an item of one class, and clamps it into the
  map; it is used by the unit ray and firing too. Which items and offsets was not traced.
- How the turn-based counter `0x27A0F0` advances during each side's turn was not traced.
- The original's AI reads the block target tile too (`0x1F557`, `0x47B00`..`0x48350`, `0x69405`);
  the fork's `findLosBlockCenter` makes its own point. Not compared.
