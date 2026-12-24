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

A unit within range must also be in the view cone (`0x63100`, not decoded; OpenApoc's own facing
test is kept). A spitter (kind 8) sees a unit closer than 33 fine units without the
line-of-sight ray; others need the ray `0x73780`.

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

Not done: the spitter's short-range sight without a ray; the eye height of 4/5 of the unit's
height (OpenApoc's own eye position is kept); the view cone `0x63100`.
