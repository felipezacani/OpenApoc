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
