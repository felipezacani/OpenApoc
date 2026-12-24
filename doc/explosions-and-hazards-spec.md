# Explosions, fire, smoke, gas and terrain damage: behaviour of the original game

Reverse-engineered behaviour notes, written from analysis of the original executable (GOG TACP).
They contain no original code, decompiler output or disassembly; addresses are given only as
evidence. Timing is in original ticks (36 a second; one original tick is 4 OpenApoc ticks).
`random(n)` means a whole number from 0 to n inclusive.

This replaces the first look in `doc/vanilla-audit/battle-effects.md` 2.17 and 2.18 and settles
`doc/vanilla-audit/second-audit.md` A1.2 and the debris part of A1.4.

## 1. Map part data used here

Every tile holds up to four map parts: ground, left wall (the wall on the tile's -x side), right
wall (the -y side) and feature. Part records (86 bytes, the extractor's `BattleMapPartEntry`) give:
constitution, explosion power / depletion / type, fire resistance, burn time, four block values
(physical, gas, fire, psionic), size (weight, +0x3A), the damaged part, `is_floor` and height.
Part number 0 means "no part"; its record in every tileset says resistance 255, block 100/100/100/0,
so code always checks for 0 before reading a part.

Which block value a blast or hazard uses (`0x293030`): smoke, anti-alien gas and stun gas use the
gas column; incendiary uses fire; high explosive and stun use physical; psionic blast uses psionic.

## 2. Explosions

### 2.1 Start and delay

An explosion is queued (`0x58BE0`) with a position, power P, depletion D, kind and attacker. The
kind is the damage type number: 0 smoke, 1 anti-alien gas, 2 incendiary, 3 stun gas, 4 high
explosive, 5 stun, 6 psionic blast. Kinds above 6 do nothing.

- High explosive and incendiary go off after (P / D) rounded down to an even number, plus 11
  ticks; the other kinds after 1 tick. The blast picture starts at once.
- When it goes off (`0x7C600`) P is capped at 255, and if D x 10 < P, D becomes P / 10 + 1 so the
  blast always fits in the grid.
- The whole effect is applied at once (there is no growing front).

OpenApoc applies the delay unless the option `OpenApoc.NewFeature.InstantExplosionDamage` is on;
it is off by default (`doc/openapoc-extras.md`).

### 2.2 The grid

The blast is worked out on a 21 x 21 x 13 grid of bytes, all 0 at the start (`0x7C690`). Grid cell
(11, 11, 7) is the centre tile, so the grid covers 11 tiles to the -x / -y side and 9 to the +x / +y
side, 7 levels down and 5 up. Cells outside the map are left out.

The centre moves up one level when the centre tile has a feature taller than 10 and the tile above
has no feature and either no ground or a ground that is not a floor (a blast on top of a tall
object such as a crate).

The grid is scanned level by level, row by row, cell by cell (z, then y, then x, all upwards). For
every cell still at 0 a ray is cast from the centre to that cell. Cells set by an earlier ray are
not targeted again, but later rays can pass through them.

### 2.3 Rays

A ray (`0x7BCA0`) is a 3-D line along the axis with the largest distance, with these details:

- Its first step is the centre itself.
- When x or y is the main axis, the other flat axis steps with it in one move; a step in z is a
  separate move made after the flat move.
- When z is the main axis, all three can change in one move. The y error is compared with the x
  distance instead of the z distance, so y steps come at a different rhythm than a plain line.
  The ray may end next to its target.
- The last step is the end point.

### 2.4 Cost of a step

Each move goes from the previous cell to the next one (`0x7C020`). With the current power p:

1. If the new cell already holds a value, p becomes that value. Otherwise p loses
   weight x D / 16, where the weight depends on the direction: 16 straight, 22 diagonal, 26 up or
   down, 30 up/down + straight, 34 up/down + diagonal, 0 for no move (`0x293178`).
2. The block B of the move is added up from the block column of the kind:
   - up: the ground of the new tile; down: the ground of the old tile;
   - straight in x: the left wall of the new tile when moving +x, of the old tile when moving -x;
     straight in y: the same with right walls;
   - diagonal: there are two side paths (through the x neighbour and through the y neighbour).
     Each path costs the larger of its two walls, the first path at most p / 2 and the second at
     most p - p / 2, and B is the sum of the two paths;
   - every kind but high explosive: plus the feature block of the new tile.
3. p loses B (not below 0). If the new tile's feature has block 255, p becomes 0.
4. The cell is set to p.
5. High explosive only: after storing, the ray goes on with p minus the feature block of the new
   tile, so the feature tile itself takes the full blast but shields what is behind it.

Because step 1 restarts from the stored value, a cell that several rays pass through loses its
blocks again on every pass, and the last ray to pass sets it. The centre cell is passed by every
ray; for kinds other than high explosive a feature on the centre tile is taken off again each time.

### 2.5 Effects

After all rays (`0x7C9C0`, by kind):

- **0 smoke, 1 anti-alien gas, 3 stun gas:** every cell above 24 becomes that hazard with strength
  min(value, 63), whatever was there before.
- **2 incendiary**, cells above 24:
  - all four parts of the tile take value / 2 as high-explosive damage (6.1);
  - if a ground or feature is left, the tile catches fire with age 1 + random(4);
  - a unit standing in the cell (one test per unit, at its own tile) gets its burning counter set
    to the value and its attacker recorded, takes one burn hit (4.2) at that value, and if still
    alive a stun hit of value / 8 (type 5).
- **4 high explosive**, every cell above 0 (no threshold):
  - the tile's four parts, the left wall of the tile at x + 1, the right wall of the tile at y + 1
    and the ground of the tile above take the value as high-explosive damage;
  - for each part destroyed this way the part's tile gets smoke (15 more than the smoke there, at
    most 63; fire or gas there is replaced);
  - each unit in the cell takes the value as type 4 damage on a random body part, and if the value
    is above 8 and the unit is still alive, a stun hit of value / 8;
  - items on the ground lose the value from their armour points and are destroyed at 0.
- **5 stun:** each unit in a cell above 0 takes a stun hit of the value.
- **6 psionic blast:** nothing.

Damage here is exact; there is no 50-150 % roll.

## 3. The hazard map

### 3.1 Format

One byte per tile (`0x1D3738`). The top two bits are the kind, the same numbers as above: 0 smoke,
1 anti-alien gas, 2 fire, 3 stun gas. The low six bits are the strength (smoke and gas, 1..63) or
the age (fire, 1..26). 0 means nothing.

Fire intensity by age (`0x293050`): 5, 10, 15, 20, 25, 30, 35, 40, 45, 50, 55, 60, 65, 70, 75, 70,
75, 70, 75, 70, 65, 55, 45, 35, 25, 15, 5, then 0.

### 3.2 Timing

Each tick (`0x7AAD0`) the map is scanned (y x z) / 72 rows of tiles (a row is all x for one y and
z), from a cursor that wraps round, so each tile is updated about every 72 ticks (2 seconds). Tiles
are updated in place, so a hazard that spreads ahead of the scan can be updated again in the same
pass. Every 36 ticks, items lying in fire are damaged (5); in real time the units also take their
tile's effect (4.1).

In turn-based play the hazard map is run for 400 ticks at the end of each full round (after the
last side's turn, `0xB6E50`), with the item damage but without the unit effects. Units take their
effects as they spend time units instead (4.3).

### 3.3 Smoke and gas

A smoke or gas tile of strength s (`0x7A140`) picks one of its six neighbours at random (+x, +y,
-x, -y, up, down). The spread happens when the neighbour is on the map, holds nothing or the same
kind, the wall between them blocks less than s (gas column) and, for up or down, the ground crossed
blocks less than s. Then both tiles get (s + t) / 2, where t is the neighbour's strength read as
smoke (so for gas t always counts as 0). Otherwise the tile keeps s. The only loss is rounding: a
tile of strength 1 vanishes when it spreads.

### 3.4 Fire

A fire tile of age a (`0x7A6B0`), intensity I = table[a]:

1. If the tile is not on the map's outer ring and not on the top level, fire tries to spread (3.5)
   with strength I.
2. The age goes up by 1.
3. The fire goes out when the new age has intensity 0, or when the tile's feature is a fire-proof
   (resistance 255) part of height 39. Otherwise, below the top level, it sends smoke of strength
   32 to a random neighbour by the rule of 3.3 (the fire tile itself stays fire).
4. Burning parts: if the tile has a feature and the old age is at least the feature's burn time,
   the feature is destroyed (6.2); else, with no feature, if the ground's burn time is at most the
   old age the ground is destroyed; with neither, the fire goes out.

### 3.5 Fire spread

With strength s (`0x7A3A0`): p = s + random(10); pick one of five neighbours (+x, +y, -x, -y, up;
fire never spreads down). Nothing happens when the neighbour is already on fire or the wall between
blocks p or more (fire column; floors do not stop it). The neighbour catches fire (age 1, replacing
smoke or gas) when p is above the lower fire resistance of its ground and feature, unless both are
255 (an empty tile has both 255).

### 3.6 Battle start

On a crashed-UFO map (`0x79E00`) each feature number 25 is removed and its tile set on fire with
age (x mod 4) + 1. Each feature in the map's rubble list sends two puffs of smoke of strength 63 to
random neighbours (3.3).

### 3.7 Drawing and sight

Smoke and gas (`0x7ABF0`) use the 8-frame pictures 18 (smoke), 19 (anti-alien gas) and 20 (stun
gas), frame 7 - strength / 8; fire uses the 12-frame picture 17, frame 11 - min(I / 8, 11). In
turn-based play, where the hazards do not change between rounds, a frame above 0 is drawn one
lower half of the time: the choice is a coin toss per tile that changes every 72 ticks (at game
speed 1; the counter goes up by the game speed every loop). The original gets its coin by
seeding the game's random numbers with 1800 x tile number + counter / 72 while drawing (7.11);
OpenApoc uses a hash of the tile and the period and leaves the game's random numbers alone.

Line of sight (`0x73578`): crossing a smoke tile costs 8 x strength of the 1200 sight budget,
anti-alien and stun gas 4 x strength, fire nothing.

### 3.8 The popper's smoke trail

The unit movement routine (`0x46300`), each time a unit finishes a step, leaves smoke by the rule
of `0x225E0`: nothing on a fire, else the smoke there plus 3 x the unit's current speed +
random(10), at most 63 (`BattleHazardMap::addSmoke`). It does so only for units whose race number
(unit +0x22, from agent type record +0x40) is 9, the popper (agent type 42), only while the
player's side sees the unit (unit +0x25E + player) and not in multiplayer games. In real time the
smoke goes on the tile left; in turn-based play the unit is first moved to the tile entered and
the smoke goes there.

The current speed (unit +0xF8) climbs towards a target speed by 1 a tick (by 1 every second tick
at game speed 1). The target is the top speed for running, half of it for walking and a third
prone (`0x4F2B1`, at least 1). The top speed is the speed stat / 8, rounded, held to 5..14 (unit
set-up `0x1FDC0`), less for a heavy load (`0x5B0E0`). A popper (speed 110) runs at 14, so it
leaves 42 + random(10) a step.

OpenApoc uses the target speed from the first step (the climb takes about one step) and no load
(poppers carry nothing). Before, OpenApoc left random(10) + 1 on every tile, seen or not.

## 4. Units

### 4.1 Once a second

For each unit with health (`0x7B090`), with burning counter B and the hazard byte of its own tile:

- If B is above 0 and the unit is not on the outer ring or the top level: fire spreads from the
  unit's tile with strength B (3.5), the unit takes a burn hit at B (4.2), and B drops by 4 (to 0,
  clearing the attacker, when 4 or less).
- Smoke of strength v: B drops by 8 (to 0 when 8 or less); a stun hit of v / 16 + 1, type 0; when
  the stun would reach 255 the unit takes half of it as type 0 health damage instead.
- Anti-alien gas: B drops by 4; type 1 health damage of v + 16 on a random body part, unless the
  stun would reach 255 (a deeply stunned unit is not hurt).
- Fire: a burn hit at the fire's intensity I; if the unit lost health, is still alive and B < I,
  B becomes I and the attacker is cleared.
- Stun gas: B drops by 4; a stun hit of v + 32, type 3, unless the stun would reach 255.

### 4.2 Burn hit

A burn hit at strength s (`0x7AFB0`) is (s + 19) / 20 points of type 2 damage on a random body
part, credited to the unit that set the burning counter.

A burning unit (B above 0) is drawn with the 4-frame burning picture (sprites 28 to 31 of
`ptang.pck`), frame 3 - B / 25 held to 0..3 (`0xAC396`, and `0xAD648` for the second view), so the
picture shrinks as the burning dies down. OpenApoc drew frame 4 x B / 256, the other way round.

### 4.3 Turn-based play

Each time a unit spends time units (`0xBADA0`) it takes its tile's effect N times, N =
(cost x 400 / its full time units) / 16; at the end of its side's turn (`0xB9560`) it takes N more
for the time units it has left. That is about 25 a turn. The loop stops when the unit dies or is
knocked out.

### 4.4 Body parts

The original numbers body parts 0 legs, 1 body, 2 left arm, 3 right arm, 4 head, and 5 a sixth
part some aliens have. The proof: worn armour sits in unit slot +0x46 + 2 x the armour type's body
part byte (`0x59DCE`, `0x52A21`), whose values 0..4 OpenApoc's extractor already reads as legs,
body, left arm, right arm and helmet; the damage routine reads the armour of part P from the same
slot (`0x5F3BE`), and units without worn armour get their natural armour in the same six slots
from agent type +0x46..+0x50 (`0x1FEF6`). It also fits the cap of the damage routine on parts 0,
2 and 3 (the limbs, doc/damage-spec.md step 5).

- Burning, gas and blasts (`0x7AFB0`, `0x7B181`, `0x7D5DE`) hit a random part: random(4) for
  units of kind 0 and 1 (agent type +0x45: humans and humanoid aliens), random(5) for kind 2 (egg,
  brainsucker, multiworm, hyperworm, chrysalis, popper, queenspawn).
- Falling debris (6.3) hits the head of a prone unit (unit +0x21C = 2) and otherwise the body.

OpenApoc has five parts. For kind 2 it picks among the five: the sixth part has the same natural
armour as the others for every kind-2 alien except the multiworm (legs 3, body and arms 8, head 7,
sixth 3), so only the multiworm is hit on armour 3 a little less often (1 in 5 instead of 2 in 6).

OpenApoc's extractor read the natural armour in the order head, body, right arm, left arm, legs;
it now reads it in the original's order, which moves values between the head and the legs and
between the arms (megaspawn: legs 28 and head 34, before the other way round).

## 5. Items in fire

Once every 36 ticks, in both modes (`0x7B4B0`, `0x7B410`), each item lying on a fire tile of
intensity I loses d - d x r / 100 armour points, where d = (I + 19) / 20 and r is the item type's
fire resistance (item field +0x0E, the extractor's `unknown01`; 87 records of 18 bytes at
`0x2B2852`). It is destroyed at 0 (5.1).

### 5.1 What a destroyed item does

The original removes an item destroyed by damage with `0x59540` and its "set off" flag. A carried
item is first dropped at its carrier's tile, so the rules are the same in hand and on the ground.
The flag is set by:

- blasts on items on the ground (2.5) and fire (5);
- the entropy enzyme eating a carried item (`0x222A0`);
- a carried shield item used up by a hit (`0x57870`, from the unit damage routine).

Blasts and fire never touch carried items. The item table gives the class (record byte 2) and,
in bytes +0x0F and +0x10, a power and falloff for a high explosive blast of the item's own:

- **Grenades and mines** (a weapon whose record has a grenade payload; OpenApoc types Grenade and
  Popper): random(2) picks nothing, the item's blast (payload power, damage type and falloff), or
  the same blast with doubled falloff.
- **Guns** (any other weapon): each loaded round goes off with a chance of 1 in 9 (random(8) is
  0), as one shot of the loaded payload in a random direction (`0x59970`); explosive shots explode
  where they land. Then the item's own blast if its power is above 0.
- **Clips** (general items with an ammunition type): with rounds left, each round goes off with a
  chance of 1 in 9 as above, and there is no blast of its own; an empty clip blows up with the
  item's own blast if it has one.
- **Anything else**: the item's own blast if it has one.

Six items have an own blast: Power Sword 90 / 20, Dimension Missile 100 / 25, Energy Pod 40 / 10,
Entropy Pod 50 / 15, Vortex Mine 50 / 15 and the popper's bomb 100 / 0. The mine and the bomb are
grenades, so theirs is never used.

The direction of a shot: a line from voxel (120, 120, 200) towards a random voxel of
(0..216, 0..216, 0..360), with 24 voxels to a tile across and 40 to a level. OpenApoc uses a
random point of the same box around its centre (7.10). Shots have no firer. The original fires a
brainsucker pod's payload too; OpenApoc has no projectile for a pod (the launcher throws it) and
fires nothing for it.

## 6. Terrain damage and collapse

### 6.1 Damage to a map part

A hit of D points of damage type T on a part (`0x62B80`):

- D is scaled by the terrain row of the damage modifier table (`DAMAGEMODIFIER_TERRAIN_1_`);
- a part of constitution 255 is never damaged;
- the part is destroyed when D is at least its constitution; it turns into its damaged part, and
  if D minus the old constitution is at least the damaged part's constitution, that one is
  destroyed as well in the same hit.

Explosions only ever damage parts as type 4 (2.5).

### 6.2 Destroying a part

Destroying a part (`0x627C0`) replaces it with its damaged part (or nothing), sets off the part's
own explosion if it has one, puts a part that is not an independent structure on the collapse work
list (`0x86B50`, `0x86CA0`, which tests support and drops unsupported parts), makes units fall when
a floor goes (`0x62F50`), runs the alien-building objective checks and clears the tile's hazard
when it loses its last ground and feature.

### 6.3 Falling debris

A falling part (`0x84400`) that lands on a part of its own kind or on a ground, or on a unit:

- hits the unit for max(1, speed) x weight (+0x3A, 1..10) x 4 x (80 + random(40)) / 100 points of
  type 17 (falling object), on one body part (4.4);
- does the same amount as type 4 damage to the ground and feature of the tile it lands in;
- if it has its own explosion it explodes; otherwise the tile gets smoke of
  5 x weight + random(10) more than it had, at most 63.

Falling parts move as the original's moving objects (`0x83630`, 30-byte records at `0x1C9810`):
the position t ticks after the start is start + v x t / 512, and z also drops by 124 x t x t / 2048
voxels (40 to a level). The tick count goes up by the game speed setting each loop (`0x80440`), so
t is in ticks of 1/36 s. A part starts falling at rest (`0x86E31` passes v = 0). The speed in the
damage is round(sqrt(vx^2 + vy^2 + (vz - 0.242 t)^2)) (`0x845FF`, constants 0.484 x 0.5 at
`0xE31BC`), so for a falling part it is round(0.242 t): about twice its true speed in voxels a
tick (0.121 t). A part that falls one level (t = 26) hits for a speed of 6, two levels (t = 36) 9.

OpenApoc's falling parts now fall by the same law (before, 22% faster); `fallingSpeed` is 4.5 x
the speed in voxels per original tick, and the damage takes t back from it.

## 7. Original bugs not copied

Each of these is fixed in OpenApoc. They are listed so the decision can be checked.

1. **Diagonal +x +y step** (2.4): the second path reads the left wall of the new tile from the right
   wall table. OpenApoc uses the left wall table.
2. **Block total overflow** (2.4): B is one byte and wraps above 255, so a very strong wall plus a
   feature can block almost nothing. OpenApoc caps B at 255.
3. **Depletion overflow** (2.4): weight x D / 16 is cut to one byte; it matters only for D above
   120. OpenApoc does not cut it.
4. **High explosive after a featureless cell** (2.4 step 5): with no feature in the new tile the
   ray loses B (the walls and floor) a second time. OpenApoc takes off only the feature block, as it
   does when a feature is there.
5. **Smoke from destroyed parts** (2.5): the original gives 15 when the smoke there is below 15 and
   63 otherwise. OpenApoc adds 15, at most 63.
6. **Burning outside the inner area** (4.1): the burn hit and the drop of B only happen away from
   the map's edge and top level, so a unit burning on the top level burns forever without damage.
   OpenApoc does the hit and the drop everywhere and keeps the edge test only for the spread.
7. **Fire resistance above 100** (5): item 50 has 200, which would heal it in fire. OpenApoc never
   adds points.
8. **Row scan on maps whose x size is not a multiple of 4** (3.2): the last tiles of each row are
   updated from the wrong place. OpenApoc updates every tile once.
9. **Small maps** (3.2): fewer than 72 rows would give 0 rows a tick and freeze all hazards.
   OpenApoc scans at least one row a tick.
10. **Stray shot directions** (5.1): the line starts at (120, 120, 200) while the random box's
    centre is (108, 108, 180), so destroyed ammunition fires more often towards -x, -y and down.
    OpenApoc centres the box.
11. **Drawing reseeds the random numbers** (3.7): in turn-based play the original seeds the game's
    random number generator from the tile and a display counter for every hazard tile it draws,
    so what is on screen changes the rolls that follow. OpenApoc's flicker does not touch them.

## 8. Kept as in the original (questions to ask)

These look odd but are kept because they shape how blasts and clouds behave in the game:

1. **Revisited cells** (2.4): a cell passed by many rays loses its blocks every time; the centre
   feature drains the blast of smoke, gas and incendiary grenades thrown at a tile with a feature.
   Behind a wall the value goes round in a cycle: with p = 90 and a wall of 30 the cell holds 60,
   then 30, then 0, and at 0 the next ray counts it as not reached and stores 60 again. What a
   tile behind a wall gets therefore depends on how many rays pass it.
2. **Asymmetric grid** (2.2): 11 tiles one way, 9 the other.
3. **z-major ray rhythm** (2.3).
4. **Gas spread reads the neighbour as smoke** (3.3): gas into gas averages with 0, so gas clouds
   lose strength much faster than smoke. This matches what players see (gas is short-lived), so it
   may be the intended rule.
5. **Anti-alien gas does not hurt a deeply stunned unit** (4.1).
6. **About 25 effects a turn in turn-based play** (4.3), against 4 a turn-length of real time.
7. **Poppers leave smoke only where the player sees them** (3.8). The smoke blocks sight and
   stuns, so an unseen popper moves differently from a seen one. This may have been meant as a
   cosmetic trail.
8. **The trail goes on the tile entered in turn-based play** and on the tile left in real time
   (3.8).

## 9. Not covered

Nothing in this spec's scope is left open. Two routines it calls belong to other specs:

- The stun routine `0x5FEA0` (shield and armour use for stun) and the damage routine `0x5F240`
  are `doc/damage-spec.md`'s; OpenApoc's own routines are used.
- The AI blast forecasts `0x7D910` / `0x7DC50` use the same grid; they belong to the battle AI.
