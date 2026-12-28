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

## 5. Aiming at a unit and the line of fire

Upstream issues #1713 (large units hard to hit from the side), #1403 and #1448 (worms in doorways
or by walls cannot be shot), #1353 and #1705 (units on or under stairs cannot be shot).

### 5.1 The original (TACP_GOG)

- Every shot at a unit goes through one routine (`0x615A0`), from the firing step `0x60C00` (the
  ordered target, the automatic and reaction target and the focus target, real time and
  turn-based alike) and the berserk routines (`0xBDC30`, `0xBFF00`). Fire at a spot is `0x62190`.
- The aim point is the target's eye, the same point the sight ray of section 2 ends on: the
  unit's position (x, y) and its z plus 4/5 of its stance height (+0xCE).
- A unit's position is the centre of its footprint (`0x1C410`, footprint sizes from `0x4DAA0`):
  the middle of its tile for a small unit, the corner its four tiles share for a large one, the
  boundary between its two tiles for one lying down. Its z is the level plus the height of the
  tile's feature, or of its ground when there is no feature (`0x4C1D0`), so a unit on stairs
  stands at the stair's height and its eye rises with it.
- The stance height is the type's height (agent type +0x3C) standing, 18/32 of it kneeling and
  6/32 of it lying down. Only humanoids change stance; the other kinds keep their full height.
- The line of fire (`0x5B6E0`) walks from the shooter's muzzle to the aim point and tests every
  second voxel. The first thing it meets decides:
  - a unit (every unit with health except the shooter) is met when the point is within its body:
    z from its feet to its stance height, both included, and (x, y) on a set voxel of its hit
    shape (doc/extracted-data-spec.md, "Unit hit shapes");
  - a map part is met on a set voxel of its LOS voxel map, or of its LOF voxel map when the
    payload's damage type is incendiary (2) or explosive (4);
  - the line is clear when it meets the target, or a unit of the target's organisation whose box
    overlaps the target's (`0x50050`), or when it reaches the aim point without meeting
    anything;
  - it is blocked by any map part and by any other unit, friend or foe.
- So map voxels between the surface of the target's body and its eye do not matter: a target
  whose eye is inside a stair, a door frame or a wall it stands against is still clear when the
  line meets its body first.
- The routine tests the line twice before a shot, to the aim point and to the led point (real
  time); the other callers (`0x69C30`, which steps aside to get a line of fire, `0x69750`,
  `0x6A730`, `0x6AD60`, `0x6CFA0`, `0x8DDA0`, `0xBD6B0`) use the same start and end points.
- Each step of a projectile (`0x5CDD0`) tests units the same way (stance height and hit shape)
  and map parts by their LOF voxel maps.

### 5.2 Fork

- `TileObjectBattleUnit::getVoxelCentrePosition` is the eye: the footprint centre (x, y) and the
  unit's z (stairs included) plus `BattleUnit::getEyeHeight`. A multiworm or a chrysalis (kinds
  that cannot stand) uses its full height: OpenApoc's "kneeling" and "prone" are its names for
  coiled and stretched, and the original never changes their stance. OpenApoc aimed at half the
  body's height (a human 18 above its feet instead of 25, a Megaspawn 37 instead of 56). Every
  shot at a unit uses this point (`startAttacking`, `canAttackUnit`, `hasLineToUnit`,
  `updateAttacking`), as do the projectiles that track a unit. An attack ordered on a downed or
  friendly unit, which becomes an attack on its tile, now takes the tile the unit stands in.
- `BattleUnit::hasLineToUnit` and `hasLineToPosition` give the original's verdict with one
  `TileMap::findCollision` over map parts and units: the first thing met decides, by the rules
  above, with the LOS or LOF voxel maps by the payload in the right hand (else the left).
  OpenApoc had refused the line when any map voxel lay on the whole segment, used the LOF maps
  always, and let hostile units through. Hostile units in the way now block, as in the original;
  the led point (`updateFiring`) is tested with the target as the target.
- The units' bodies are the original's hit shapes and stance heights
  (doc/extracted-data-spec.md, "Unit hit shapes"), for the line of fire and for the projectiles
  alike. OpenApoc pulled the end point 0.75 tiles back for large units, which got caught in the
  ground; removed for the line of fire.
- OpenApoc's own, kept unchanged: the sight-only variant (`hasLineToUnit(unit, true)`, map parts
  by their LOS maps, units ignored, with the 0.75-tile pull-back for large units) used for
  psionics and by the AI; and the brainsucker rule (a unit met first that carries a brainsucker
  on its head does not block).
- Not changed here: the muzzle (OpenApoc's stance height above the feet, where the original adds
  a per-weapon and per-facing offset from table `0x2818BE` to the eye, `0x240C0`), the lead and
  the spread (`Battle::accuracyAlgorithmBattle`, the original's `0x64050` model). The fork tests
  every voxel of the line, the original every second.

### 5.3 Open questions

- A shot from below at a unit on stairs is blocked in the original too when the stair or the
  floor above is in the way; not checked against the maps.
- Whether the fork's z on stairs equals the original's (level plus the feature's or ground's
  height byte); #1705 (a brainsucker on stairs shown on the wrong level) could not be settled
  without the save.
- A worm lying across a doorway, behind the door jamb, still has no line of fire from straight in
  front: its eye (the boundary between its two tiles) is behind the jamb and the line meets the
  jamb first. That is the original's rule; the checker's doorway runs show 10 of 32 and 33 of 76
  cases clear, as before.

## 6. Settled 2026-12-26: eye shift, muzzle, stairs, reveal and the AI

Read in TACP_GOG. The working notes are in the RE workspace (battle-vision-leftovers-spec.md).
These rules answer the open questions of sections 4 and 5. What the fork does now is in 6.7.

### 6.1 The eye shift by the held weapon (`0x240C0`)

- The routine looks at the right hand first. If it holds a weapon (item class 1), that weapon's
  index picks the offset. Only when the right hand holds no weapon is the left hand tried.
- The hand that fires does not matter, and the offset is not mirrored for the left hand.
- The offset (x, y, z, in voxels) comes from a table of 36 weapons by 8 facings (`0x2818BE`) and
  is added to the eye. Each axis is then clamped into the map.
- Sight, the terrain pass, firing at a unit or a spot, psionics and the AI's item use all start
  from this shifted point. The target's end of a ray is never shifted.
- The table has only four kinds of row (facings north to north-west):
  - A, pistol-type: Lawpistol, Auto Cannon, Plasma Gun, MiniLauncher, Toxigun.
    (5,-9,5) (6,-9,5) (9,5,5) (6,9,5) (-5,9,5) (-9,6,5) (-9,-5,5) (-6,-9,5)
  - B, rifle-type: M4000, Laser Sniper, Heavy Launcher, Stun Grapple, Dimension Destabiliser,
    Disruptor Gun, Devastator, Power Sword, Brainsucker Launcher, Entropy Launcher, Dimension
    Missile Launcher.
    (4,-9,5) (6,-8,5) (9,4,5) (6,8,5) (-4,9,5) (-8,6,5) (-9,-4,5) (-6,-8,5)
  - C, level with the eye: Tracker Gun, ForceWeb and every alien's built-in weapon.
    (0,-9,0) (6,-6,0) (9,0,0) (6,6,0) (0,9,0) (-6,6,0) (-9,0,0) (-6,-6,0)
  - none: grenades, mines, the Boomeroid and the Popper's bomb.
- So a human holding an A or B gun fires and sees from 30 voxels up standing, 19 kneeling and
  9 prone. Without a gun the eye is at 25, 14 and 4.
- **Fork:** the muzzle is the position plus `muzzleZPosition` (32, 22, 16) with no sideways
  offset, and the eye is not shifted.

### 6.2 Height on stairs (#1705)

- A small unit's height is its level x 40 plus the height of its tile's feature, or of the
  ground when the tile has no feature (`0x4C1D0`). The value changes in a straight line over a
  step, from that tile's height to the next one's (`0x1C410`), and is worked out again every
  tick. A unit in the air is left alone.
- **Fork:** for a small unit the height on stairs is the same. The edges differ:
  - the fork takes the higher of ground and feature;
  - it reads the height as unsigned (the only 255 values are on parts nothing can stand on);
  - a large unit uses the highest of its four tiles, where the original uses its tile of lowest
    x and y.
- **Fork:** `getEyeLocation` and the target end of `calculateVisionToUnit` use the tile's centre
  and its whole level, so they drop the stair height and the progress through a step. The aim
  point does use the real height, so a unit on stairs is aimed at higher than it sees or is
  seen from. This is a likely cause of #1705.

### 6.3 Footprints of eggs and chrysalises

- The footprint routine (`0x4DAA0`) leaves them alone: the footprint comes from the unit record.
- An egg is 1 x 1 at every facing, as in the fork.
- A chrysalis is two tiles long. With an odd unit number it faces west and lies along x;
  with an even one it faces north and lies along y. Its centre is on the line between its tiles.
- **Fork:** the footprints match, but the fork faces it south, and picks the way it lies by its
  sprite, not by the unit number.

### 6.4 The turn-based clock (`0x27A0F0`)

- It only ever goes up, by the game speed value, once a frame. Both the main tick and the turn
  routine's activity loop add to it.
- Corrected in 6.6: the game speed value is 2 through the whole of a human side's turn, whether
  anything happens or not, and 2 or 4 through the computer's. So the clock, the scan level and
  the 1.5-second jobs run at the normal rate in both sides' turns. They stand still only before
  the first turn and while the battle is paused.
- **Fork:** the battle time, and so the scan level, keeps running in turn-based play while
  nothing happens, as in the original. So does the sight clock since 2026-12-26 (6.6).

### 6.5 The reveal is the player's alone; what the AI reads instead

- The original keeps revealed blocks per organisation, but only the viewing side's are ever
  written. The terrain pass returns at once for a unit of any other side (checked: `0x74050`
  compares the unit's owner with the viewing organisation first).
- The AI never reads revealed tiles. Where the fork's AI does (`battleaioriginal.cpp`), the
  original uses:
  - **A body seen** (`0x72AE0`): once a second, for every unit of every side, a body of another
    side within 1200, in the cone and in the line of sight makes that side remember the unit as
    dead.
  - **Items** (`0x74790`): once a second, for every unit of every side, an item on its tile or
    within 1200, in the cone and in the line of sight sets that side's "seen" flag on the item.
    The flag is never cleared. It decides which dropped explosives the AI will set off
    (`0x8C480`, together with the unit's own line of sight) and which items it picks up
    (`0x89230`).
- **Fork:** the reveal runs for every side, at every vision refresh. The AI's body, explosive
  and pick-up choices read those revealed tiles.

### 6.7 Fork (2026-12-26)

- **Eye and muzzle** (6.1, 6.2): `BattleUnit::getEyeLocation` is the point the unit is aimed at
  (`TileObjectBattleUnit::getVoxelCentrePosition`: its real height, on stairs and mid-step, and
  the middle of its footprint) shifted by the held weapon's offset for its facing, and kept
  inside the map. `getMuzzleLocation` is that eye, so shots leave from where the unit sees. The
  offsets come from the original's table, extracted from TACP.EXE into
  `AEquipmentType::eyeOffsets` (older saves take them from the game data on loading). The ray to
  a unit ends at its unshifted eye.
  - OpenApoc's stance muzzle heights (`muzzleZPosition`) are kept only as
    `BattleUnit::getHeadLocation`, where a brainsucker holds on and leaps to.
  - Not copied: the original's clamp of the height to levels x 24 - 1 (a bug that only shows
    above the map's top); the fork clamps to the map's height.
  - Test: `test_og_unit_eye`.
- **Reveal and the AI** (6.4, 6.5): `Battle::updateSightJobs` runs the units' sight jobs from a
  clock of their own (`Battle::sightClock`, saved). It runs on every battle tick, in turn-based
  play too (since 2026-12-26, 6.6; before, only while something was going on).
  - Each unit has its own count, from the number in its id, standing in for the original's slot.
  - Every 54 counts the unit's terrain pass runs, for the player's units only (in a hotseat
    battle every side's, since each is played by someone).
  - Every 36 counts the unit looks at the bodies of other sides, for the AI's memory
    (`BattleAIOriginal::bodySeen`), and at the items lying in sight, which keep the side's
    "seen" mark for good (`BattleItem::seenBy`, saved). Seeing a body or an item means: within
    the sight distance, in the view cone and with no map part on the way (OpenApoc's ray from
    the eye; smoke is not counted).
  - A unit's vision refresh only reveals the block it stands in, and the block of a unit it
    sees, for the player.
  - The AI's choice of an explosive to set off and of an item to pick up now reads the items'
    marks. Its knowledge of deaths comes from the bodies seen, not from the tiles revealed at
    the moment of death.
  - Test: `test_og_sight_jobs`.
- **Chrysalis** (6.3): the way it lies now comes from its unit number (the number in its id, as
  for the sight schedule): odd along x, facing west; even along y. Test: `test_og_unit_eye`.
  - Not followed: the even one faces south, not north. Its look exists for south only, and as
    its body lies behind its facing, facing north would also move it to the other neighbouring
    tile. It never moves, turns or attacks, so the facing changes nothing in play.
- **Kept on purpose** (6.2), as likely original shortcuts:
  - A large unit stands at the height of the highest of its four tiles. The original reads only
    its lowest-x, lowest-y tile, so on a step it would sink into or float above the others.
  - A tile's height is the higher of its ground and feature. The original takes the feature's
    when there is one, which would put a unit below the floor where a feature is lower.

### 6.6 The last four questions (settled 2026-12-26)

Read in TACP_GOG; the save table was checked in the CD v1.0 build too. The working notes are in
the RE workspace (battle-vision-open-questions.md).

**An item's "seen" flags after a pick-up or a drop.**

- The flags are reset whenever an item leaves a unit. A pick-up never touches them: the
  item-move routine (`0x41960`) only resets an item that was carried before the move. What the
  reset leaves set:
  - dropped by order (`0x3FB41`, `0x3FC6F`), thrown (`0x3F21F`) or let fall when the unit dies
    (`0x57C70`, from the death routine `0x60080`): the unit's own organisation, and every
    organisation that has the unit in view at that moment, meaning its "seen by" countdown is
    running (`0x75EF0`);
  - moved out of a carried slot with the inventory, to the ground or elsewhere (`0x752B0`): the
    carrier's organisation only;
  - a Brainsucker pod left by a launcher shot (`0x642E0`): the shooter's organisation only.
- At battle start every item is marked for the organisation it belongs to (`0x760A0`; `0x6EE40`
  in a multiplayer battle).
- The one clear (`0x587A3`, in the event loop `0x581C0`) is for a primed item lying on the ground
  that goes off. The viewing side's mark is cleared as it explodes, and the item is then removed.
- Any other organisation learns of an item only through the once-a-second sight pass (6.5).
- **Fork (done 2026-12-26):** `Battle::placeItem` itself still makes an item with no marks, and
  the callers mark it as the original does (`Battle::markItemLeft`; checked by
  test_og_sight_jobs):
  - dropped, thrown or let fall by a unit (the drop mission, `AEquipment::throwItem`): for the
    unit's owner and for every organisation that has the unit in its `visibleUnits`. This is the
    fork's stand-in for the countdown, a little narrower because the countdown keeps running for
    a while after sight is lost.
  - dropped from the inventory screen (`AEquipScreen::addItemToInventoryBattle`): the owner
    only.
  - a launched pod: the shooter only.
  - placed when the battle is set up (the loot in `BattleMap`): its `ownerOrganisation`.
  - Before, a side did not know about an item its own unit had just dropped until the sight pass
    found it, up to a second later and only with the item in view.

**The game speed during a player unit's own turn-based action.**

- Of the 31 writers, these run in turn-based play:
  - The turn routine sets 2 when a human side's turn begins (`0xB79FA`). Its frame loop for that
    turn calls the main tick every frame and does not change the value again.
  - The pause key (`0xBA640`) switches between 2 and 0.
  - The computer's turn runs at 4 behind the hidden-movement screen (`0xB9B92`) and at 2 while
    its activity is in view (`0xB8CE9`).
  - At the end of a turn, explosions and leftover actions in view run at 2 (`0xB9428`,
    `0xB96CE`). The padding to 400 counts runs at 1 without moving the clock (`0xB97CC`), and the
    final settle runs at 4 (`0xB97F3`).
  - Between rounds the speed is 1 (`0xB6F78`), and the clock does not move.
  - The berserk routine (`0xBFF00`) sets 2 while a berserk unit is in view, then puts the old
    value back. Other screens save the value and restore it.
  - The other writers only work in real time: the message pause panel, the briefing, the message
    history, loading a battle and the speed buttons.
- So a player unit acts at speed 2, and the speed was already 2 before it acted: it stays 2 for
  the whole of a human side's turn, whether anything happens or not. The clock `0x27A0F0`, the
  scan level and the per-unit jobs (the 1.5 s terrain pass, the 1 s item and body checks) run at
  the normal real-time rate through both sides' turns. They stop only before the first turn,
  while the battle is paused, and while a modal screen holds it. This corrects 6.4 as first
  written.
- **Fork (done 2026-12-26):** `Battle::updateSightJobs` advances `sightClock` on every battle
  tick, as the battle is only updated while it is not paused. Before, in turn-based play it ran
  only for half a second after the last action (`ticksWithoutAction < TICKS_BEGIN_INTERRUPT`), so
  a unit standing still got no terrain pass and no item or body checks until something happened.

**Whether `0x27A0F0` is saved with the battle.**

- Yes. The battle save (`0x78720`) writes every block of a fixed table (`0x27F00C`), and the load
  (`0x788F0`) reads them back in the same order. Entry 136 is `0x27A0F0`, and entry 137 is the
  counter's value at the start of the turn (`0x27EFD4`). The CD v1.0 build has the same table.
- The scan level (`0x292F24`) is not saved. It is 0 when the battle program starts afresh for a
  load, and it keeps its value when a battle is loaded from inside a battle.
- **Fork:** `Battle::sightClock` is saved, as in the original. The fork's scan level comes from
  the battle time, which is saved. The only difference is that after a load the original starts
  its scan again from level 0, which is not worth copying.

**How a destroyed part is held in the map cell.**

- A map cell holds four part numbers: ground, left wall, right wall and feature, with 0 for none.
  Destroying a part (`0x627C0`) replaces its number with the record's damaged-part number
  (+0x3C). That number is 0 when nothing is left, and there is no other mark.
- A ground on level 0 that would be left empty becomes the map's destroyed-ground part instead,
  taken from the battle's `building.dat`. This is the fork's `destroyed_ground_tile`.
- The height left behind is the new feature's when there is one, and otherwise the ground's
  (`0x4C1D0`, 6.2). A unit's z is worked out from this every tick, so a unit on a destroyed stair
  drops to the new height at once.
- When the feature's height changes, or a tile loses both its feature and its ground, every unit
  on the tile has its step cancelled and falls if nothing holds it up (`0x62F50`).
- The CD's maps have 4876 raised features that a unit can stand on:
  - 2528 leave nothing when destroyed, so the ground's height is left (3 on nearly every floor);
  - 2348 leave a damaged feature: 1860 lower (mostly 7 or 15), 404 at the same height and 84
    higher.
- **Fork:** this works the same way. A part takes its `damaged_map_part`, a level-0 ground with
  none takes `destroyed_ground_tile`, and `Tile::height` then comes from the parts still alive
  (the higher of ground and feature, 6.2). A standing unit whose resting height changes reaches
  it through the fork's own movement and fall code, not at once, and a step under way is not
  cancelled. This was not checked in a run. Nothing here needs changing for #1705.

## 7. When a unit looks at the other units

`0x64B60`, checked 2026-12-28, GOG; upstream PR #1769. Besides looking again on events, every unit
runs the check of sections 1 and 2 on its own schedule: at least once every 36 counts (a second),
and at up to four points of that second at the higher speeds. So an enemy that rises from behind
cover is seen within a second even when nobody moves.

- **Fork (done 2026-12-28):** `Battle::updateSightJobs` makes every conscious unit look at the
  others once every 36 counts of the sight clock. Before, units looked only on events, and an enemy
  that stood up in view of agents standing still, or a stale view in a save, stayed unseen. The
  extra looks at higher speeds are not copied. PR #1769 looks at once on a change of stance and on
  loading instead.

**A target exactly above or below** (PR #1754). With no horizontal difference `0x4AE20` gives
sector 12, west: a unit sees such a target only when it faces west, north-west or south-west. The
fork's cone does the same. Such a target can still be known through a squadmate, and firing at it
is not a matter of the cone: `BattleUnit::updateFiring` measures the firing arc from the unit's
position and always allows a target in its own column. (Before, it measured from the muzzle, which
the held weapon shifts forward, so the target lay "behind" and no shot was ever fired.)
