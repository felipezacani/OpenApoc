# Vehicle AI: behaviour of the original game

Reverse-engineered behaviour notes, written from analysis of the original executables. They contain
no original code, decompiler output or disassembly; the raw analysis artifacts stay in the private
reverse-engineering workspace and must not be copied into OpenApoc.

Status: complete for the vehicle AI, 2026-12-04. The data that drives every vehicle (the
behaviour profiles), the update cycle, target choice, movement goals, speed control, keeping
distance, evasion, firing and accuracy, cloaking, stasis, retreat, the building defence response
and the Overspawn are established. The first pass's open questions are answered in "Resolved
questions"; what is left is listed under "Remaining unknowns" and does not block an
implementation.

Updated 2026-12-05: section 11 (the Overspawn) rewritten from a full reading of its routines, and
the remaining unknowns closed.

## Summary

- The city has **no separate brain per owner**. Every vehicle, X-COM's included, runs the same
  routines, steered by a **behaviour profile**: one of 15 records in a table of the city program.
  A profile says whether the vehicle looks for targets on its own, how far it detects them, which
  vehicle types it fires at, chases, keeps away from and dodges, how far it keeps from each type,
  the vehicle mission it carries out, and the health at which it gives up.
- X-COM's four **attack-mode buttons simply set the profile**: Evasive = 0, Defensive = 1,
  Standard = 2, Aggressive = 3. New X-COM and organisation vehicles start on Standard, or Evasive
  for taxis, transports, civilian cars and the Blazer bike. Organisation vehicles bought each hour
  or launched to defend a building use profile 6. UFOs get the profile their incursion wave names:
  7 infiltrate, 11 escort, 5 per-gate building attack, 8 X-COM base attack, 10 the remaining
  mission type. Profiles 4, 9, 12, 13 and 14 exist but nothing assigns them.
- **Every half second** (18 of the 36 ticks per second, spread over the vehicles) a vehicle
  re-chooses its target, sets its movement goal and sets its speed. **Every tick** each of its up
  to 3 weapons that has reloaded fires at the current target if it is in range, in the firing arc
  and has a clear line of fire. Shields recharge once a second.
- **Target choice**: vehicles whose profile looks for targets score every hostile vehicle within
  the profile's detection range (5, 8, 15 or 40 tiles for the four X-COM modes): nearer is better,
  +200 (about 6 tiles' worth) if that vehicle is targeting us, and +10 per point by which each of
  its weapons' damage exceeds our shield capacity. The best score wins. Vehicles whose profile does
  not look for targets only shoot back at the last vehicle that fired at them. A player's
  attack order overrides the choice.
- **Keeping distance**: each profile has a preferred distance per target type (Evasive 20 tiles,
  Defensive 12, Standard 8, Aggressive 4). A flying vehicle that gets within that distance plus 2
  of a threat re-plans its route to one of 8 points 4-5 tiles away that keeps its target at the
  preferred distance and the other threats as far as possible; speed is matched to the target's
  when at the preferred distance. With no target a vehicle cruises at 2/3 of top speed.
- **Evasion**: while a vehicle of a type the profile names has fired at it within the last
  35 ticks (about a second), the vehicle takes evasive routes. Aggressive never does.
- **Chasing**: only profiles with the chase flag set pursue their target: organisation fighters
  (6) and alien escorts (11). X-COM craft never chase on their own; they go where ordered.
- **Retreat**: below a profile-specific share of full health (Evasive 75%, Defensive 50%,
  Standard 25%, Aggressive 15%; 10% to 33% for the others) a vehicle gives up. X-COM craft report
  "returning to base" and fly home, UFOs head for the nearest dimension gate. A vehicle with a
  working teleporter that loses more than 15% of its health in one half-second jumps to a random
  free spot up to 25 tiles away. Organisation vehicles whose weapons are all empty go home.
- **Point defence** in the original only picks guided missiles fired by an organisation whose
  relation to the defender is at least 75 (allied), in both builds. Aliens and X-COM are fixed at
  -100 towards each other, so X-COM point defence never targets an alien missile; it would shoot
  down an allied organisation's missiles aimed at UFOs instead. A bug (section 7).
- **Accuracy** in the original: a shot scatters by the weapon's spread value, times 0.75 / 0.85 /
  1.15 for the firer's speed, times 7 against a cloaked target, times a factor from the targeting
  modules. That factor is inverted in both builds: with no module it is 0 (no scatter at all), and
  every module **adds** scatter (section 7).
- **Overspawn**: the Overspawn is vehicle type 33, dropped by the Overspawn waves' UFOs on open
  ground. It has no weapon: it walks on the ground to the foot of a random building and smashes
  its way through, one tile at a time, until the building counts as destroyed, then moves on.
  Every vehicle may fire at it whatever its profile (section 11).
- When a building is hit by a hostile, its owner **launches defenders**: up to 5 of each
  vehicle type it has parked, with profile 6.

## Source

- Analysed in the patched GOG build, which is what players run: `UFO2P.EXE` SHA-1
  `e7488bf3de2efeaa3c1c72d3763eeeb35f727c56`. Addresses below are GOG addresses unless marked
  v1.0.
- Checked against CD v1.0 (`UFO2P.EXE` SHA-1 `6be861d611548f5a00b0b3bc49a82ed29d25fd4a`) with
  `compare_semantics.py`: every first-pass routine in "Addresses" except the emergency teleport
  has a v1.0 twin with the same data references and only the usual encoding differences. Of the
  second-pass routines (rows without a v1.0 address), the accuracy code was compared by hand
  (same scatter factors and the same inverted module factor) and the point-defence test was
  re-checked; the others were read in the GOG build only. The profile table, the incursion wave
  table and the relation thresholds are byte-identical in both builds.
- The pre-release beta was not examined.
- Units: the city map is 100 x 100 x 10 tiles; positions are kept in tiles and, for drawing and
  fine distance, in 1/32 of a tile horizontally and 1/16 vertically. "Distance" in the rules
  below is one of: **tile distance** = 2 x max(|dx|, |dy|) + min(|dx|, |dy|) on tiles, so a
  straight run of n tiles is 2n (GOG `0x5CDC0`); **box distance** = max(|dx|, |dy|, |dz|)
  on tiles (GOG `0x5CE00`); **fine box distance** = the same on the fine positions. The clock runs
  at 36 ticks per second. `random(n)` returns 0..n inclusive.

## 1. Behaviour profiles

Table at `0x12D8BE`, 15 records of 0x94 bytes, indexed by the vehicle's profile code (vehicle
record +0x166). Per-type arrays have 34 entries, indexed by vehicle type (0-9 the UFOs, then
10 Police Hovercar, 11 Airtaxi, 12 Rescue Transport, 13 Construction Vehicle, 14 Airtrans,
15 Space Liner, 16 Phoenix Hovercar, 17 Hoverbike, 18 Valkyrie Interceptor, 19 Hawk Air Warrior,
20 Dimension Probe, 21 Biotrans, 22 Explorer, 23 Retaliator, 24 Annihilator, 25 Autotaxi,
26 Autotrans, 27 Police Car, 28 Civilian Car, 29 Stormdog, 30 Wolfhound APC, 31 Blazer Turbo
Bike, 32 Griffon AFV, 33 one more type the code mentions by number).

| Offset | Size | Field |
|---|---|---|
| +0x00 | u8 | Looks for targets: 1 = score every hostile in range, 0 = only the last attacker |
| +0x01 | u8 | Keeps distance (1 in every profile) |
| +0x02 | u8[34] | Preferred distance from each target type, in tiles; 0 = ignore that type when keeping distance |
| +0x24 | u8 | May fire |
| +0x25 | u8[34] | May fire at each type |
| +0x47 | u8 | Chases its target |
| +0x48 | u8[34] | May chase each type |
| +0x6A | u8 | Evades when fired at |
| +0x6B | u8[34] | Evades fire from each type |
| +0x8E | i16 | Detection range in tiles (compared with tile distance / 2) |
| +0x90 | i16 | Vehicle mission type written to vehicle +0x15C (first-infestation-spec section 4) |
| +0x92 | u8 | Retreat threshold, percent of the type's full constitution |

The 15 profiles (all "fire at type" entries are 1 unless said):

| # | Used by | Looks | Keep (tiles) | Fires | Chases | Evades | Range | Mission type | Retreat |
|---|---|---|---|---|---|---|---|---|---|
| 0 | X-COM **Evasive**; default for types 11, 14, 25, 26, 28, 31 | no | 20 all | no | no | all | 5 | 0 | 75% |
| 1 | X-COM **Defensive** | yes | 12 all | yes | no | all | 8 | 0 | 50% |
| 2 | X-COM **Standard**; default for every other type | yes | 8 all | yes | no (types all 1) | all | 15 | 0 | 25% |
| 3 | X-COM **Aggressive** | yes | 4 all | yes | no (types all 1) | none | 40 | 0 | 15% |
| 4 | unused | no | 10 all | yes | no | all | 5 | 0 | 33% |
| 5 | UFO, per-gate building attack (wave code 5) | no | 8; 10 / 12 / 14 from Explorer / Retaliator / Annihilator | yes | no | all | 8 | 1 | 30% |
| 6 | Organisation fighters (hourly purchases, building defence, alien-dimension defenders) | yes | 5 all | yes | yes, all | all | 15 | 0 | 10% |
| 7 | UFO, infiltration (wave code 7) | yes | X-COM craft only: Phoenix 4, Hoverbike 4, Valkyrie 5, Hawk 6, Dimension Probe 2, Biotrans 2, Explorer 7, Retaliator 8, Annihilator 9 | yes | no | Explorer, Retaliator, Annihilator | 7 | 3 | 30% |
| 8 | UFO, attack an X-COM base (wave code 8) | no | 5 all | yes | no | all | 7 | 2 | 20% |
| 9 | UFO, the all-out attack after the Control Chamber (organisations-spec.md 10.1) | yes | 8 all | yes | no | all | 5 | 4 | 10% |
| 10 | UFO, wave code 10 | no | 10 all | yes | no | all | 5 | 5 | 25% |
| 11 | UFO escort (wave code 11) | yes | 3 all | yes | yes, all | Explorer, Retaliator, Annihilator | 16 | 0 | 10% |
| 12-14 | unused | yes | 5 all | yes | yes, all | all | 15 | 0 | 10% |

Who sets the profile:

- X-COM's attack-mode buttons (handlers at `0x51E60`, `0x51E80`, `0x51EA0`, `0x51EC0`, through
  the pointer table at `0xE72F4`) write 0, 1, 2 or 3 into every selected owned vehicle and
  recompute its retreat threshold. They do not change the mission type.
- Vehicle creation (`0x5D210`) sets 0 for the types listed in the table above and 2 for all
  others, then the retreat threshold and mission type from it.
- The hourly organisation purchases (`0x10390`) and the building defence launch (`0x5C520`) set 6;
  so does the alien-dimension defender spawn (`0x6DE50`). The new-game setup (`0xBA360`, which also
  computes the buildings' structure values with `0x14FC0`) calls the same purchase routine, so the
  organisations' starting fleets begin with profile 6 too; X-COM's starting craft are made by
  `0x15620` through the creation routine (type default).
- A launching UFO gets its wave slot's code (`0x6DAA0`). In the 45 waves, slots use codes 7
  (28 slots), 11 (25, all of them escorts of another slot), 5 (18), 8 (17) and 10 (5).
- Set to 0 (Evasive) when an organisation vehicle runs out of ammunition in every weapon (section 7)
  or when a building-attack vehicle is sent home.

`0x5DAA0` applies a profile: retreat threshold (vehicle +0x168) = profile retreat percent x type
constitution / 100, and mission type (+0x15C) from the profile. `0x5DB20` does only the first.

## 2. Vehicle record fields used

Vehicle table at `0x160FD8`, 80 records of 0x276 bytes (see `reverse-engineering/ufo2p-map.md`).
Fields this spec relies on, in addition to those already in the map:

| Offset | Size | Field |
|---|---|---|
| +0x02 | i16 | Movement type, copied from the vehicle type: 0 road, 1 flying, 2 Overspawn; -1 = free record |
| +0x2E | i16 | Home X-COM base index |
| +0x4E / +0x50 / +0x52 | i16 | Movement goal tile x / y / z |
| +0x6E | u16 | Current speed |
| +0xCF / +0xD0 / +0xD2 | u8 / i16 / i16 | Standing order: 0 = go to building +0xD0, 1 = vehicle +0xD0 (attack or follow), 2 = location (+0xD0, +0xD2), 0xFF = none |
| +0xD5 | u8 | Patrol route mode (waypoints at +0xD6 / +0xE0, index +0xEA) |
| +0xFC / +0xFE | u16 | Acceleration / deceleration, from engine power / weight, 1..10 |
| +0x100 | u16 | Top speed, from the engine (+4 when the vehicle weighs under 350) |
| +0x102 | u16 | Wanted speed (section 5) |
| +0x107 | u8 | Holding still: set when created or parked in a building and when a location order is reached (speed set to 0); cleared on take-off, on a new target and on a new movement goal |
| +0x10A | i16 | Building the vehicle is in, -1 when out in the city |
| +0x11A | i16[3] | Equipment slot of each weapon, -1 = none (first three weapons in slot order) |
| +0x120 | i16[3] | Ticks until each weapon may fire again |
| +0x126 | i16[3] | Weapon switched on: set to 1 for every weapon at creation and never cleared by any instruction, so always on; the fire routines still test it |
| +0x12C | i16 | Owner organisation |
| +0x12E | i16 | Health (constitution) |
| +0x132 | i16 | Shield capacity: sum of the shielding value of its shield generators |
| +0x134 | i16 | Last vehicle that fired at it |
| +0x136 | u8[34] | Per firing vehicle type, ticks left of "was fired at by this type" (set to 35 on each shot) |
| +0x158 | i16 | Current target vehicle (chosen in section 4), -1 = none |
| +0x162 | i16 | Damage taken since the last half-second decision |
| +0x164 | i16 | Projectile chosen for point defence |
| +0x166 | u8 | Behaviour profile |
| +0x168 | i16 | Retreat threshold (health) |
| +0x16A | u8 | Giving up: retreating, or mission finished |
| +0x16C | i16 | Escort: vehicle type to accompany, -1 = none |
| +0x16E | i16 | Default-flight waypoint radius in tiles (wave slot; section 8) |
| +0x170 | u8 | Default-flight area: 0 map edge, 1 ring, 2 centre (wave slot; section 8) |
| +0x171 | u8 | Legs left: arrivals before giving up (UFOs: from the wave slot; organisation raids: 10; section 8) |
| +0x174 | u8 | City it is in (0 human, 1 alien dimension) |
| +0x176 | u16 | Weight (type weight plus equipment) |
| +0x17A | i16 | Current shield |
| +0x18A | i16 | Targeting factor, 100 minus the targeting modules' combined bonus (section 7) |
| +0x18D | u8[45] | Equipment item in each slot |
| +0x1BA | i16[45] | Ammunition per slot |
| +0x214 | i16[45] | Damage per slot (equipment stops working at a per-item limit) |
| +0x26E | i8 | Cloak state: 1 = cloaked; 0 = no working cloak; negative = decloaked for that many ticks after firing (section 7) |
| +0x26F | u8 | Stasis: ticks left frozen after a Stasis Bomb hit (section 7) |
| +0x271 | u8 | Wreck countdown: set to 50 + random(75) when a going-down vehicle lands, 0 while it is still going down (corrected 2026-12-26, hiring-and-ufo-recovery-spec.md) |

Equipment tables used (data addresses, both builds): items `0x1296A4` (0x18 bytes: +0 category
0 engine / 1 weapon / 2 general, +1 index into the category table); weapons `0x129B3C` (0x22
bytes, OpenApoc's `VehicleWeaponData`: +0 speed, +4 damage, +8 fire delay, +0xC guided, +0x10
range, +0x18 point defence); engines `0x129E90` (6 bytes: power, top speed); general equipment
`0x129ED2` (0x12 bytes: +0xA shielding, +0xC cloaking, +0xE teleporting).

## 3. Update cycle

`0x573A0`, every tick, for every vehicle in the current city:

1. Count down the weapon reload timers (`0x57790`): by 1 every other tick at game speed 1, by 1,
   2 or 3 per update at speeds 2, 4 and 6 (which run 2, 4 and 6 ticks an update), so one step
   every 2 ticks at every speed. OpenApoc's extractor doubles the fire delay for this.
2. Out in the city: run the fire step (section 7). The vehicle the player is steering in the
   "manual" panel mode is skipped.
3. Out in the city, or anywhere when the owner (+0x12C) is organisation 3 (Megapol): every 18
   ticks, staggered by record index, run the decision step `0x586C0`. So parked Megapol vehicles
   decide (and scramble, section 4); other organisations' parked vehicles do not:
   1. Retreat check (section 8).
   2. Target choice `0x58930` (section 4), except for the vehicle the player steers.
   3. Movement goal `0x58EB0` (section 5), except for the steered vehicle and for vehicles that
      are going down (health under the crash threshold with mission 1).
   4. When not in a building: point-defence target choice `0x59530` (section 7), the heavy-damage
      teleport (section 8), then reset the damage counter +0x162, then speed control `0x596A0`
      (section 5).
4. Every 36 ticks, staggered: shield recharge `0x5BC00` (section 9).

After all vehicles: count down the "fired at by type" memory (+0x136, one per tick) and two other
per-vehicle timers.

Movement itself (`0x39960`, from the city main loop) is tile-based. A flying vehicle steps to
one of the 26 neighbouring tiles (the 8 compass directions at the same height, one up or one
down, or straight up or down); the flying planner scores all 26 candidates by distance to the
goal and keeps the best, with a planned path of up to 7 steps. A road vehicle follows the road
graph. Both re-plan when they reach the end, when another vehicle blocks the next tile and when a
threat is near (section 6).

A vehicle under stasis (+0x26F non-zero) neither moves nor runs the fire and decision steps; the
timer counts down by the game-speed step (`0x5C440`).

## 4. Target choice (`0x58930`)

1. **Orders first.** If the standing order is "vehicle" (+0xCF = 1), the ordered vehicle exists,
   is not going down, has not dropped under its crash threshold, belongs to someone else, and
   is hostile (relation <= -50) **or** our profile is 2 or 3 (Standard or Aggressive), it becomes
   the target. So Evasive and Defensive only attack ordered targets that are hostile.
2. **Profiles that look for targets** (+0x00 = 1). Every other vehicle is a candidate when it is
   hostile (our owner's relation towards its owner <= -50), out in the city in our city, not
   going down unless hostile, not under its crash threshold, within tile distance <= 2 x the
   profile's detection range, and is not excluded by `0x5C880`: a Transtellar (organisation 9)
   vehicle that is not hostile by the second relation test and carries one of the agents in the
   agent table (agent +0x7D = 3, "in a vehicle", +0x7E = that vehicle) is never a candidate, so
   a taxi with X-COM agents aboard is spared. Score:
   - minus the fine box distance between the two (in 1/32 tiles; height uses the vehicle's
     height / 2 + z),
   - plus 200 if that vehicle's current target is us,
   - plus, for each of its weapons, 10 x (weapon damage - our shield capacity) (can be negative).
   The highest score becomes the target. Candidates also include vehicles that are going down
   when a second relation test (`0x92270` again, likely the other way round) says hostile.
   **Scramble**: an armed vehicle that is not X-COM's, is parked in a building and has a non-zero
   top speed, when it picks a target, is given that building as standing order and launched
   (`0x5FBD0`: only flying vehicles; it places the vehicle on the building's launch point, marks
   it out of the building and does not touch the order). Only parked Megapol vehicles run the
   decision step (section 3), so Megapol's police take off
   by themselves when a hostile comes within their detection range, and fly back to the same
   building when the fight is over. A vehicle holding still out in the city (+0x107) starts moving
   again when it picks a target.
3. **Profiles that do not look** (+0x00 = 0): the target is the last vehicle that fired at us
   (+0x134), if it still exists, is out in the city, is within tile distance <= 2 x the
   detection range and is not under its crash threshold; otherwise none.
4. With several X-COM vehicles selected in the "group" panel mode, every member takes the
   leader's target.

## 5. Movement goal and speed (`0x58EB0`, `0x596A0`)

Movement goal, in priority order:

1. **Alien, giving up** (+0x16A set, in the human city, not going down): go to the nearest of the
   dimension gates (`0x5CEB0`) as a location order.
2. **Alien escort** (+0x16C set): accompany the nearest vehicle of the escorted type (not of our
   own type, not going down) by making it the standing "vehicle" order. If none exists and no
   wave is launching, set giving up.
3. **Chase** when the profile chases (+0x47), the target exists, is out in the city and the
   profile may chase its type (+0x48), and (non-X-COM only) we have at least one weapon: fly to
   the target's tile (if already on it, a point `2 - random(4)` tiles away in x and y) and to
   its height (+1 when above the ground); a road vehicle routes to it. An organisation vehicle
   that has entered a building while chasing turns this into a "go to building" order.
4. **Group follow**: a selected X-COM vehicle in group mode follows the leader's position with a
   random offset of `2 - random(4)` in x and z, `2 - random(2)` in y.
5. Otherwise the **standing order**: building (route to it), vehicle (its tile; when it is
   going down, its height plus its fall), location, or the patrol route.

X-COM profiles never chase (+0x47 = 0 in profiles 0-3), so X-COM craft only move by orders,
group follow, keeping distance (section 6) and retreat.

Speed control (`0x596A0`) sets the wanted speed (+0x102) towards which acceleration works:

1. With a target the profile keeps distance from (keep distance k > 0 for its type) and box
   distance d: margin m = 2 when k > 2, else 1. If d > 1.5 k: top speed. Else if d < k - m: top
   speed. Else if d > k + m: the target's wanted speed + 1. Else: the target's wanted speed.
2. Being chased: if another vehicle out in the city (not landed) whose profile chases our type
   has us as target, our profile keeps a distance from its type, and we have no target: top
   speed (no distance limit).
3. No target and not chased and not giving up: 2/3 of top speed.
4. Giving up: top speed.
5. Clamped to 1..top speed.

## 6. Keeping distance and evasion

**Threat check** (`0x39680`, during movement for flying vehicles whose profile keeps distance):
for profiles that look for targets, any hostile vehicle out in the city, not going down, with a
non-zero keep distance k for its type within fine box distance k x 32 (k tiles) is a threat; for
the others only the current target, out in the city and not falling, within k tiles. A threat
makes the route planner re-plan.

**When the re-plan runs**: the route planners call it every time they plan, not only after the
threat check: the flying planner (`0x3C930`) at the end of its planned path (up to 7 steps), when
the next tile is blocked and when the threat check fires; the road planner (`0x3F770`) whenever
it plans. The road planner calls it for every profile that keeps distance and routes along the
roads to the point it returns. The flying planner calls it only when all of these hold
(`0x3D4F4`-`0x3D5B4`):

- the vehicle is not X-COM's with a "go to building" order, nor X-COM's with a location order on
  one of the city's dimension gates (`0x41E80`, which compares the movement goal with the 10 gate
  positions of the per-city table at `0x1439E0`, stride 0x2D4; the same table `0x5CEB0` reads);
- its health is not below its type's crash threshold;
- it is the aliens', or it has no engaged vehicle, or one of its weapons can fire at it: the
  engaged vehicle (`0x59AA0`) is the ordered vehicle of a vehicle order, else the target when the
  profile chases its type; `0x3DE60` then checks each weapon with ammunition (or an unlimited
  type) with the firing-arc test `0x5B900` (aliens always pass it). With weapons but none
  bearing, the craft skips keeping distance and keeps flying at the target, which turns it
  until a weapon bears;
- its profile keeps distance.

**Re-plan around threats** (`0x38E10`, used by the flying route planner `0x3C930`):

0. Nothing happens when the vehicle is already on its movement goal. A vehicle order first moves
   the goal to the ordered vehicle's tile (plus its fall when it is going down).
1. Threats are the hostile vehicles out in the city that carry a weapon, are not going down, have
   a keep distance for their type, and are within tile distance 2k + 4 (k + 2 tiles). A vehicle
   holding still (+0x107) only counts if one of its type fired at us in the last 35 ticks.
   Profiles that do not look for targets consider only their target, and only within tile
   distance k + 2 (note: k + 2 in tile-distance units, about k / 2 + 1 tiles, unlike the 2k + 4
   above).
2. If there is any threat: let s = the nearest threat's tile distance, clamped to 4..5. Candidate
   points are the 8 compass points s tiles away from the vehicle's x and y, at the movement
   goal's height (not the vehicle's).
3. Each candidate scores: the sum of its tile distances to all threats, but for the vehicle we
   have been ordered to attack the term is replaced by 2k + 4 when farther than that, else by
   d - 4 x (2k + 4 - d) (being too close costs four times over); minus its tile distance to our
   movement goal; minus 2 per eighth of a turn needed to head there. The best point becomes the
   next step.

The effect: a craft keeps its ordered target at its preferred distance, stays away from other
threats and stays near its course. Road vehicles use it too, through the road planner.

**Damaged aliens flee wider**: the routine sets a flag on entry when the vehicle is the aliens'
(owner 1) and the damage since the last decision (+0x162) is more than 10% of its current health
(+0x12E). With it, every hostile vehicle counts whatever its keep distance: within tile distance
31 for profiles that look (instead of 2k + 4; still armed, out in the city, not going down, and
when holding still only if its type fired at us), and the target within tile distance 15 for the
others (instead of k + 2). (Ghidra shows the flag as an uninitialised local; the disassembly
sets it at `0x38E63` and tests the same stack slot, `[esp+0x20]`, in the loops, since `0x5CE00`
pops its own arguments.)

**Evasion under fire**: when the vehicle is above its crash threshold, its profile's evade flag
(+0x6A) is set and a vehicle of a type the profile evades (+0x6B) fired at it within the last
35 ticks, the route planners (`0x3C930` flying, `0x3F770` road, and `0x33CF0`) evade:

- The wanted speed becomes 2/3 of top speed + `random(top speed / 3)`, capped at top speed, at
  every re-plan (so it varies between 2/3 and full speed).
- The next step is not the best candidate (`0x3F1B0`): the candidates are ranked by their
  distance to the goal, the best five kept, and `random(5)` (0..5) picks one: 0 or 1 the best,
  2 to 5 the second to fifth. So an evading craft jinks among nearly-as-good steps instead of
  flying the straight line, which makes leading it unreliable.

## 7. Firing (`0x59B70`)

Skipped while going down, under the crash threshold, when the profile may not fire (+0x24), and
while under stasis (+0x26F). For each of the 3 weapons:

1. It must have ammunition (or use none), be reloaded, be switched on and not be damaged beyond
   its limit.
2. **Normal weapon**:
   - On a building mission (mission type 1 or 4, target building set): if there is no target
     vehicle, or `random(100) < 50`, fire at the building (`0x5A5A0`; never with the Stasis Bomb
     Launcher, weapon index 14).
   - Otherwise, if there is a target and the profile may fire at its type (or the target is the
     Overspawn, type 33): fire at the vehicle (`0x59E20`).
3. **Point-defence weapon**: fire at the projectile chosen by `0x59530` (`0x5B2C0`).

If no weapon could be used at all and the profile chases, a vehicle of an organisation other than
X-COM and the aliens switches to profile 0.

**Fire at a vehicle** (`0x59E20`):

1. Fine box distance d to the target; it must be below the weapon's range.
2. Lead the target: t = d / projectile speed; the aim point moves t x the target's speed / 4 along
   its current heading (a road vehicle along its road segment), vertically t x vertical speed / 8.
3. Line-of-fire check (`0x538B0`); when blocked, mark the weapon "no line of fire" (+0xF8 slot
   status 3) and do not fire.
4. Firing-arc check (`0x5B900`); when outside, mark "out of arc" (status 5). Alien vehicles
   (owner 1) skip it: UFOs fire in every direction. For the others, the horizontal difference
   between the vehicle's heading and the direction to the aim point, in sixteenths of a turn
   (0..8), must not exceed the weapon's first arc value, and the pitch (in steps from level,
   0..4) must not exceed its second arc value.
5. Scatter (`0x5BDA0`, then `0x5BED0`), see "Accuracy" below, and launch the projectile
   (`0x543D0`). If the launch fails, retry next tick.
6. On a launch: the target remembers us as last attacker (+0x134) and our type for 35 ticks
   (+0x136); the weapon's reload is fire delay / 2 + `random(fire delay)` ticks; one round of
   ammunition is used. An X-COM weapon that runs dry reports it. An organisation vehicle (not
   X-COM, not aliens) with every weapon dry looks for a building of its own (`0x92460`): if found,
   it is ordered there, with profile 0; otherwise it drops its order.

**Accuracy** (`0x5BDA0`, `0x5BCB0`, `0x5BED0`; the same in v1.0):

1. Spread s = the weapon's accuracy field (the data's "accuracy", which is a spread: 8 for the
   Plasma Defense Array to 90 for an alien weapon; Bolter 45, Lancer 40, Janitor 24).
2. Firer's speed: stopped, s x 75 / 100; moving below 3/5 of top speed, s x 85 / 100; above 2/3 of
   top speed, s x 115 / 100.
3. Target cloaked (+0x26E > 0): s x 7.
4. Targeting modules (`0x5BCB0`, recomputed on every shot): each working general item with a
   non-zero accuracy field contributes p = 100 - field (Light / Medium / Heavy Weapons Control
   and Advanced Control System: 10, 20, 30, 50). Sorted from the largest, they are combined as
   b = p1 + p2 / 2 + p3 / 3 + ...; X = 100 - b, at least 0, is stored in +0x18A. If X is not 0,
   s = s x (100 - X) / 100, that is s x b / 100.
   So with no module s becomes 0 and the shot has no scatter; with one Advanced Control System
   s is halved; modules only make aim worse than no module. When b reaches 100, X = 0 and the
   factor is skipped, leaving the full spread. The equipment screen shows 100 - X = b as the
   craft's accuracy bonus, which is what the designers meant; the scatter routine applies it the
   wrong way round. v1.0 has the same scatter code but its equipment screen does not show the value.
5. Scatter (`0x5BED0`), skipped when s = 0: with d the vector from the firer to the aim point,
   two offsets perpendicular to d, each of length |d| x s / 1000, are scaled by a normally
   distributed pair (a point drawn uniformly in the unit disc, `(random(1000) - 500) x 0.002` per
   axis, mapped by the polar method). The aim point moves by the sum; its vertical part is
   divided by 3. So each axis misses by about |d| x s / 1000 (one standard deviation).

**Cloaking** (`0x5C0D0`, every tick): +0x26E is 1 while the vehicle has a working Cloaking
Field. Firing at a vehicle, a building or a location sets it to -18 (decloaked for half a second),
firing point defence to -9. It counts back up by the game-speed step and becomes 1 again on
reaching 0 if the cloak still works. A cloaked vehicle is still chosen as a target as usual; it is
only harder to hit (spread x 7) and guided missiles homing on it (`0x566B0`) turn by a random
amount instead of their turn rate: rate - random(rate x 7 / 4) at each step (`0x56723`-`0x56751`:
when the target's +0x26E is above 0), so anywhere from turning away at 3/4 of the rate to the
full rate.

**Stasis**: when a Stasis Bomb (weapon index 14, damage 0) hits a vehicle (`0x54990`), the
vehicle's stasis timer +0x26F is set to 36 (one second; a new hit resets it, it does not add) and
its speed to 0. While the timer runs, the vehicle does not move, decide or fire.

**Fire at a building** (`0x5A5A0`): the shot aims at a random solid tile of the building: a random
column inside the building's footprint is scanned upwards from height 1 for a solid part; after
two failed tries every column is scanned from the top. Then range, line of fire (status 2 when the
line stops outside the building), arc, scatter and launch as above. When the building has no solid
part left and the shooter is alien: if the building counts as destroyed (`0x70B70`: the summed
value of its intact parts is below a tenth of the building's original value) the UFO reports it
and picks a new target building (`0x70AD0`); otherwise a UFO that is not on mission type 4 picks a
new one in 25 of 101 cases (`random(100) < 25`). Other owners keep firing. If the X-COM base in
a destroyed building is lost with it (`0x70650`, then `0xB3DE0`).

**OpenApoc** (fixed 2026-12-24): `VehicleAI::noBuildingPartLeft` takes the new target with
`VehicleAI::alienTargetBuilding` (section 11's `0x70AD0`), and an alien's `AttackBuilding` no
longer ends by itself. Before, the order ended when OpenApoc judged the UFO's weapons too weak for
the building (`Vehicle::canDamageBuilding`) or the building had no tile left, and the UFO fell back
to its default flight with legs to spare. The base in a destroyed building is lost as well
(doc/city-rules-spec.md 3).

**Point-defence target** (`0x59530`): only for a vehicle with a point-defence weapon (weapon
data flag `0x129B54`). The choice is stored in +0x164 (-1 for none) and made again at each
decision. Among the 50 projectiles in flight, the nearest guided one (projectile flag `0x129B48`;
distance from `0x38A50`, an integer estimate of the straight-line distance on the fine positions)
whose firer still exists and whose firer's owner has relation >= 75 towards our owner (the test
`0x922B0` is relation[firer's owner][our owner] >= 75; the thresholds -50 and 75 are fixed data at
`0x1277E4` / `0x1277E5`, never written). Aliens and X-COM are set to -100 towards each other
(`0x5F7E0`), so X-COM point defence never selects an alien missile. Read with the hostility test
of target choice (<= -50), this is an inverted condition: point defence shoots down missiles of
allies (for example an allied organisation's missiles aimed at a UFO) and never those of enemies.
Same in v1.0 (`0x91DE4`).

**Fire at a projectile** (`0x5B2C0`): the chosen missile must be within the weapon's range; the
aim leads it by (distance / projectile speed) / 2 steps of its current motion; line of fire and
arc as above; then a coarser scatter (`0x58400`) instead of the normal one. Its spread s comes
from the accuracy steps above with no target (`0x5BDA0` with target -1: no cloak factor). On fine
units, with dx, dy, dz the absolute differences from the firer to the aim point:

1. Distance estimate: h = (dx + dy) / 2 when dx / 2 > dy, else (dx / 2 + 2dy) / 2 (asymmetric as
   written: a distance along x comes out about halved); then D = (2h + dz) / 2 when h > dz, else
   (h + 2dz) / 2.
2. r = `random(100)`; k = r + 10 - s, at least 0, when r < s; otherwise k = r + 50 - s; a k of 0
   becomes 1. E = k x D / 200, at least 1.
3. Horizontal boxes ex = ey = E, except along the larger of dx and dy (x when dx > dy, else y):
   when E / 2 >= that difference, that box becomes 2 x difference - 1, so a close shot stays on
   its side.
4. x += `random(ex)` - ex / 2, y += `random(ey)` - ey / 2; with ez = E / 2 (at least 1),
   z += `random(ez / 2)` - ez / 4.

So a low roll (r < s, about s in 101 shots) is fairly close, the rest scatter by up to half of
(50..150 - s) % of the estimated distance / 2 horizontally. Reload and ammunition as for vehicles;
cloak drops for 9 ticks.

OpenApoc (step 13): decision 2 takes hostile firers (<= -50) instead of allied ones; only
projectiles OpenApoc can hit (guided ones, which carry a voxel map) are candidates.

## 8. Retreat and emergency teleport (`0x586C0`)

- When health falls below the retreat threshold (+0x168) while still at or above the crash
  threshold, the vehicle is marked as giving up (+0x16A). The check runs at every decision, not
  once.
- An X-COM vehicle that gives up in the human city gets top speed at once; out of buildings and
  with its home base existing, it is ordered home (`0x51250`) at every decision, with the
  "returning to base" report (message 6) only when its order was not already its home building
  (`0x58731`-`0x587FA`). So while its health stays below the threshold in the human city, any
  other order the player gives is replaced within half a second.
- An alien vehicle that gives up heads for the nearest gate (section 5).
- For other organisations the flag only raises the wanted speed to top speed (section 5): they
  keep their order and fight on at full speed.
- Giving up forces top speed over every other speed rule (`0x59A46`), for as long as the flag
  stays set. The flag is written back to 0 only by vehicle creation (`0x5D84D`), by crossing into
  the other city through a gate (`0x6F137` in `0x6EEF0`, which also orders X-COM vehicles home), by
  an alien going down (`0x58EFD`) and by `0x409C0`. So an X-COM craft that gave up and was
  repaired keeps flying at top speed until it next crosses a gate.
- `0x409C0` is where a vehicle going down is sent: it searches outward from the vehicle in a
  square spiral (sides up to 200 tiles) for a column it can come down in: a General tile it
  stands in (walk type "Into") or the top of a General tile it stands on (walk type "Onto"), never
  a landing pad or a road (the earlier reading "a road tile" took the walk-type byte for the tile
  type; city-rules-spec.md 9), and takes it as a location order, clearing the flag. It is called by the damage
  routine `0x57A80` (`0x57FDF`) when a hit takes the health under the crash threshold, and by the
  movement routine (`0x3A4DE`) when such a vehicle finds its next tile blocked by a stopped vehicle
  standing on its order's location. So it is the crash-landing destination, not part of retreat;
  OpenApoc's Crash mission picks its own landing spot.
- **Legs** (+0x171, `0x3AC90`): in the human city, each time a vehicle reaches the end of a route
  it counts one leg down when it is an alien vehicle, or an organisation vehicle on mission type 1
  (a raid on a building, which starts with 10 legs), and not an escort, and not on mission type 2,
  3 or 5. At zero, an alien vehicle gives up (gate); an organisation vehicle is ordered to a
  building of its own with profile 0 (Evasive), or drops its order and mission when it owns none.
  The count is a byte: counting down from 0 wraps to 255. Only `0x3AC90`, the flying arrival,
  counts legs; road vehicles never do. After the count, a vehicle on mission type 1 or 4 takes its
  next point around its target building (`0x3B670`): up to 10 tries of r = `random(9)` per axis,
  x0 - r when r < 5 else x1 + r - 5 (so 0 to 4 tiles outside the footprint, on its edge included),
  same for y, kept when inside the map; the height stays; the wanted speed is set to
  `random(3) + 1` until the next decision. No target building or no point found: an alien gives up,
  others drop their order; the mission type becomes 0.
- **Wave slots** (`0x6DA88`, table `0xDC758`, 45 waves of 42 bytes): i16 types[3] (-1 unused),
  i16 counts[3], i16 mission codes[3], i16 escort-of slot[3] (-1 none), u8 area[3] (+0x170),
  u8 legs[3] (+0x171), i16 waypoint radius[3] (+0x16E), i16 retreat percent[3]. A launching UFO
  gets the slot's legs, and its retreat threshold becomes its health x the slot's percent / 100,
  replacing the profile's. When the UFO's mission type is 4, or once the global `0xF3C78` is set
  (after winning an alien-dimension building mission of building function 7), it instead gets 20
  legs, radius 50, area 2, no escort, and keeps the profile's threshold. Leg counts: code 7
  (infiltration) slots 1-3, code 5 (attack) 9-12 in the attack waves and 5-6 as the attack slot of
  infiltration waves, code 8 (base attack) 4, code 10 (Overspawn) 5, code 11 (escort) 5 (4 for
  the probes of the first two waves). Retreat percents run from 10 to 50.
- **Default flight** (`0x3BA20`): an alien on mission type 0 takes it at launch (escorts, and
  infiltrators that found no target) and at each arrival (`0x3AC90`) unless it is following a
  vehicle in the same city; there the flight becomes its location order. The next point is x + `random(2r)` - r, y + `random(2r)` - r for the radius r (+0x16E),
  up to 10 tries, accepted by the area (+0x170):
  - 0, edge: x and y in 0..100 and at least one of them outside 11..89. Fallback, after 10 tries:
    n = `random(20)`; n <= 10: x = `random(100)` and y = 100 - `random(10)` (n > 5) or
    `random(10)`; n > 10: x = `random(10)` (n > 15) or 100 - `random(10)`, y = `random(100)`.
  - 1, ring: x and y in 10..90 and not both in 26..74. Fallback: n = `random(20)`; n <= 10:
    x = `random(80)` + 10 and y = 90 - `random(15)` (n > 5) or `random(15)` + 10; n > 10:
    x = `random(15)` + 10 (n > 15) or 90 - `random(15)`, y = `random(80)` + 10.
  - 2, centre: x and y in 25..75. Fallback: x = `random(50)` + 25, y = `random(50)` + 25.

  The point is then clamped: below 0 to 0, above 100 to 99. In the alien city it is replaced by
  x = `random(110)` - 10, y = `random(110)` - 10 (-10..100). The point becomes the movement goal
  (the height is kept) and the route is planned. At the same point of `0x3AC90` an organisation
  vehicle on mission type 0 with no order other than "go to building" is removed from the city.
- **Heavy damage**: if the damage taken since the last decision (+0x162) is more than 15% of the
  current health (damage > health x 15 / 100, after the damage), the vehicle is above its crash
  threshold and it has a working teleporter (`0x5EA00`: the best teleporter fitted whose slot
  damage +0x214 is below the item's limit, so one not destroyed; there is no charge), it teleports
  (`0x3C620`): up to 10 tries of a spot `random(50) - 25` tiles away in x and y, at height
  `random(8) + 1`, accepted when x and y lie within -10..110 and no tile of the footprint holds
  scenery (`0x5C910`) or another vehicle (`0x5E3C0`). It then stands still on that tile with its
  facing reset and its route restarted; the order is kept. Runs only out of buildings, after the
  point-defence target choice and before the damage counter is reset.

## 9. Shields

Shield capacity (+0x132) is the sum of the shielding value of every shield generator fitted
(`0x772A0`, which also sets top speed, acceleration and the weapon slots). Every 36 ticks
(`0x5BC00`), while the shield (+0x17A) is below capacity, each working shield generator adds 1
point, never past capacity.

## 10. Building defence (`0x5C520`)

Called when a projectile hits a building (`0x54990`, `0x5619B`) and from `0x41580` (`0x41A0A`),
with the building, its owner and the attacker's organisation, and only together with the "Building
under attack" message (`0x56002`-`0x5619B`): a deliberate hit, an attacker hostile to the owner,
the building's timer (+0xCE) at 0 and the human city shown. The message sets the timer to 1080,
and it counts down one a game tick (`0x2AE18`, in the per-tick step `0x2AD90`), so 30 game
seconds; OpenApoc `Building::underAttack`, `TICKS_ATTACK_EVENT_TIMEOUT`. Nothing happens when the owner is
X-COM (organisation 0) or the hostility test `0x92270` fails. Organisations keep their parked
vehicles as a stock count per type (`0x170EC0`, 0x44 bytes per organisation), not as vehicles in
buildings. For each of the 34 types with stock, it launches (stock + number of the owner's
buildings - 1) / number of buildings vehicles, at most 5. Before each launch `0x5C6A0` checks the
80 vehicle records: at least 20 minus X-COM's vehicle count must be free, and the owner may have at
most 10 vehicles (Megapol 20); when it fails, the type is skipped. Each launch creates the vehicle
at the attacked building (`0x5D1B0` -> `0x5D210`) and takes one from the stock. A flyer gets
profile 6 (`0x5DAA0`), the attacked building as its target building (+0x15A), mission type 0, a
building order and a first point 0-4 tiles outside the building's footprint (`0x3B930`, the same
draw as `0x3B670`), then its route (`0x4DEF0`). A road vehicle is removed again at once
(`0x58040`). Every hit that raises the message runs this again. Profile 6 then hunts every hostile within 15 tiles and
chases it; with nothing to hunt the vehicle returns into the building.

**Organisation vehicle raid** (raid kind 6 of `0x92550`, `0x92EF5`-`0x93067`): two passes; each
takes the first of the 34 types that flies (type +0x02 = 1), has a non-zero aggressiveness (type
+0x42) and of which the raiding organisation has more than one in stock, creates it at a random
building of the organisation (`0x92460`, `0x5D1B0`), with mission type 1, 10 legs, the raid's
target as target building, no escort and its first point around the target (`0x3B670`; none ->
removed). The profile is the stock's (6). Raid kinds 1, 2 and 3 are OpenApoc's Attack, Raid and
Storm (relation -5, -15 and -25 towards the raider); kind 6 is what OpenApoc calls
UnauthorizedVehicle; kinds 8 and 9 were not traced here.

## 11. Overspawn (vehicle type 33)

Corrected 2026-12-05 (GOG build): the first pass had the Overspawn walking on roofs and firing.
It walks on the ground, through buildings, and destroys them by walking into them; it has no
weapon.

**The type.** Type 33 has no name in the name table but is the Overspawn (the FAQ's figures
match). Its record (OpenApoc's `VehicleData` layout): manufacturer 1 (the aliens), movement
type 2 (a walker: neither road nor flying), size 1 x 1 x 3, image positions 88 / 104 / 168 / 144,
acceleration 1, top speed 4, voxel model 44 high of template 120, constitution 1800, crash
constitution 0, weight 24000, armour 17 on every side, aggressiveness 800, score 400, equipment
layout 0 and no equipment. With no weapon it still counts as having one wherever the program
counts a vehicle's weapons (`0x602A0`).

**Graphics** (`0x41110` loads, `0x411D0` draws). Not the vehicle sprite files: three image packs,
`UFODATA/OVER-S` (shadow, 80 images), `OVER-A` (136) and `OVER-B` (48), and an animation set in
the battle units' format, `UFODATA/OVER-.AD` / `.UA` / `.UF` (OpenApoc's `AnimationDataAD`,
`AnimationDataUA`, `AnimationDataUF`). The animation for facing d (0 = north, clockwise, as for
the battle units) and state s is UA entry `AD[s x 8 + d]`; its frame f is UF entry
`UA.offset + min(f, UA.frame_count - 1)`. A UF frame is drawn at the vehicle's screen position:
part 0 first, from `OVER-S` as a shadow, then the parts named by draw-order entries 1 to 6 in
that order (part 1 from `OVER-A`, part 2 from `OVER-B`; entries 0 and 6 and a part with image -1
are skipped; the program has no packs for parts 3 to 5). In the data every frame of states 0, 3, 4
and 5 draws shadow, B, A, the frames of states 1 and 2 two images, and every part offset is 0.
States:

| State | Use | Facings with frames | Frames |
|---|---|---|---|
| 0 | Standing | all 8 | 8 (only frame 0 is shown: the frame counter is 0 while standing) |
| 3 | Walking | N, E, S, W | 10 |
| 5 | Smashing scenery in its way | N, E, S, W | 6 |
| 1, 2, 4 | No writer found | N, E, S, W | 8, 1, 6 |

The draw routine shows state 3 for a standing record that has speed, and state 0 on any diagonal
facing (the diagonals have only standing frames); when walking south its frame 0 is shown as 1.
While walking the frame is the progress through the current tile (0..383) / 39, so 10 frames per
tile (`0x30D60`). While smashing the frame counts up by 1 per tick (the update step is scaled to
ticks as for speed changes); past 5 the smash lands (`0x41580`, below).

**Where it may stand** (`0x41DC0`, also the route planner's test for movement type 2): at tile
(x, y, z) of the map (outside the 100 x 100 x 10 map only at z = 1) when

- the tile is empty, z > 0, and the tile below is walkable onto (walk type 2, "onto"), or
- the tile is walkable into (walk type 1), or
- the tile is solid (walk type 0, or a non-zero value) and the tile below is walkable onto with
  value 0.

The last case is a building's lowest part standing on the ground, so the Overspawn's ground
includes the ground floors of buildings.

**Movement.** It moves as road vehicles do, in tile steps planned by the road planner
(`0x3F770`), which for movement type 2 accepts every one of the 26 neighbouring tiles where it may
stand, roads or not. Its height follows the ground: the height field (+0xA) of the tile it is in
and of the tile it came from, interpolated by the progress through the tile (`0x41CE0`). Its
facing (+0x68) is separate from its step direction (+0x6A): while they differ it turns one eighth
per tick towards the step direction by the shorter way and does not move (`0x41C00`).

**Smashing** (`0x41580`, run on entering each tile and when a smash animation ends): if any tile
of the box between its previous and its new position, its 1 x 1 x 3 size included, holds solid
scenery (walk type 0):

- If it is already smashing (state 5), the first such tile (lowest z, then y, then x) is
  destroyed as a hit destroys scenery (`0x7F8D0`: replaced by its damaged tile, and again while
  the damaged tile's strength is below the mass of the tiles above it). The building whose
  footprint holds that column then counts as attacked by the aliens: when it is now destroyed
  (`0x70B70`) the destruction is reported; when the aliens are hostile to its owner and the
  building's 1080-tick timer (+0xCE) is 0 in the human city, the "under attack" message is shown,
  the timer set and its owner's defence launched (`0x5C520`, section 10); the aliens' relation
  with the owner is updated as for a hit (`0x5F830`). An explosion effect is placed at the tile.
  Then the box is checked again.
- If solid scenery is still in the box: state 5 from frame 0, the step direction is kept, the step
  is cancelled (+0x66 = 8) and it holds still for 12 ticks (+0x70).
- Otherwise it is in state 0 (and so shown walking while it moves).

So it chews through a building one tile per smash, about every 6 ticks at normal speed after the
first 12.

**Arrival of the wave's UFO** (`0x6DAA0`, `0x70F00`). UFOs of the Overspawn waves (wave code 10,
profile 10, mission type 5) have no target building. At launch the UFO's goal is a free spot: from
a random point (`random(99)`, `random(99)`) a square spiral outwards (sides up to 200); in each
column z is tried from 9 downwards, and the first z where it may land (`0x711A0`, below) wins,
unless a non-empty tile is met first (the column is covered). The goal is that column at z + 3 +
the UFO's height. When the UFO arrives (`0x3AC90`) it holds still there for 36 ticks; at the next
arrival it deploys the Overspawn, then gives up (+0x16A, section 8) and leaves.

**Deployment** (`0x70D50`). From z = the UFO's height - 3 - its size downwards to 1, the first z
where `0x711A0` accepts (x, y, z) under the UFO: an empty tile above a tile walkable onto with
value 0 and of the general kind, or a general tile walkable into with value 0 and no level change
(outside the map: only z = 1). In the first free vehicle record (80) a type-33 vehicle is created
there for the aliens, in the current city, holding a location order at that tile, with no
step under way. Its profile is the creation default (Standard, 2: retreat at 25%, 450).
It gets mission type 4 and a target building (`0x70AD0`), then its first spot (`0x3B7C0`). No
target building: it is removed at once (`0x58040`). No spot or no record: nothing is created.

**Target building** (`0x70AD0`). From a random building (`random(count - 1)`) on, cyclically, the
first building such that the aliens' attitude to its owner is below 75 (not allied), its owner
has not been taken over by the aliens (organisation flag +0x11, set by the takeover,
[first-infestation-spec.md](first-infestation-spec.md) section 8), and it is not destroyed
(`0x70B70`: 10 x the summed value of its general tiles over the footprint, levels 0 to 9, is below
its original value, which OpenApoc has as `Building::isAtLeastTenPercentIntact`). None: -1.

**Spots** (`0x3B7C0`, at deployment and at each arrival, since mission type 4 is handled with
mission type 1 in `0x3AC90`). Up to 15 tries: a random column of the target building's footprint
(x0 + `random(x1 - x0)`, y0 + `random(y1 - y0)`); the lowest z (from 0) where it may stand; the
try succeeds when some tile above that z (up to 9) has a non-zero value, so the column still
holds part of the building. The movement goal and the location order become that column at that
z. After 15 failed tries the building is given up for a new one (`0x70AD0`); none left: the
Overspawn is removed. An Overspawn with no target building picks one at its next arrival.

So the Overspawn walks to the foot of a building, smashes its way into the ground floor, and,
since each spot must have building left above it, keeps walking into the building's remaining
columns, bringing them down, until the building counts as destroyed or no spot is found in 15
tries; then it moves on to the next building.

**Other rules.** Arrivals count its legs as for any alien (section 8); it starts with none, so the
byte wraps to 255 at the first arrival. It runs the half-second decisions like any vehicle; with
no weapon it never fires, and every vehicle may fire at it whatever its profile's per-type flags
(section 7). Giving up has no exception for movement type 2: below 450 health its goal becomes
the nearest gate (section 8), which a walker cannot reach; what the planner then does was not
traced. When it is destroyed (`0x57A80`) a flag at `0xDE404` is set that nothing in the city
program reads.

OpenApoc before [vehicle-ai-plan.md](vehicle-ai-plan.md) step 16 did not extract type 33 and
treated Overspawn incursions as plain attacks; steps 16-18 implement this section.

## 12. End of an attack order

Full notes: [vehicle-order-end-spec.md](vehicle-order-end-spec.md). When the ordered vehicle drops
under its crash threshold, is destroyed, crash-lands or leaves through a gate (`0x582C0`,
`0x581D0`), every vehicle that had it as current target drops it, and every vehicle ordered at it
gets a location order on its own movement goal, the tile where the target was. An X-COM craft in
the human city is then ordered home when no alien vehicle in the human city is at or above its
crash threshold (`0x58390`). No message tells the player. A craft holding at a location does not
move, turn, keep distance or evade, so it does not turn towards a UFO outside its firing arc.

## Comparison with OpenApoc (2026-12-04, fork master 676bb6a1)

The OpenApoc column is OpenApoc before [vehicle-ai-plan.md](vehicle-ai-plan.md); its Phase 2
(steps 1-14, done) replaces it with the original column, except the deliberate differences
(decision 2) and the approximations its Progress lists.

| Topic | Original | OpenApoc |
|---|---|---|
| Behaviour data | 15 profiles; every vehicle has one; UFOs by wave code, organisations 6, X-COM by button | One attack mode per vehicle (Aggressive / Standard / Defensive / Evasive), default Standard for every vehicle including UFOs and civilians |
| Detection range | 5 / 8 / 15 / 40 tiles by X-COM mode, 5-16 for others | None: idle vehicles fire at the closest hostile in their firing arc and weapon range; patrols attack the closest within weapon range |
| Target choice | Scored: distance, +200 if it targets us, +10 x (its weapon damage - our shield) | Closest hostile |
| Shoot back only | Profiles 0, 4, 5, 8, 10 only answer their last attacker | Every armed vehicle shoots at the closest hostile |
| Preferred distance | Per profile and target type: 20 / 12 / 8 / 4 tiles for the X-COM modes | Weapon range / 4, / 3, / 2, / 1.5 for Aggressive / Standard / Defensive / Evasive, only on an attack order |
| Manoeuvring | Re-plan to one of 8 points 4-5 tiles away, scored against all threats (flyers) | Random sidestep within 1 tile, 33% chance to turn to face the target |
| Evasion | Evasive routing while fired at in the last 35 ticks by a listed type; never for Aggressive | 10% / 50% / 80% / 100% chance (Aggressive -> Evasive) to sidestep each incoming projectile |
| Chasing | Only organisation fighters (6) and alien escorts (11) | Attack orders follow the target; patrols attack what they meet |
| Speed | Match the target's speed at the preferred distance, 2/3 cruise without a target | Always top speed |
| Evasive fires? | No (profile may not fire) | No |
| Ordered attack on a non-hostile | Only Standard and Aggressive | Allowed |
| Retreat | At 75 / 50 / 25 / 15% health by mode; X-COM returns to base, UFOs to a gate | None |
| Emergency teleport | Teleporter-fitted vehicles jump when losing > 15% health in half a second | None |
| Out of ammunition | Organisation vehicles go home, Evasive | Not handled |
| Reload | Fire delay / 2 + random(fire delay) ticks | Fixed fire delay |
| Building mission fire | 50/101 chance to fire at the building when it also has a vehicle target | Fires at the building when ordered |
| Point defence | Only allied missiles (a bug) | Hostile missiles |
| Building defence | Up to 5 vehicles per type, profile 6 (hunt and chase within 15 tiles) | Every vehicle that can defend, patrol around home 5 times |
| Scramble | Armed parked Megapol vehicles take off when a hostile enters their detection range | Only when their building is attacked |
| Movement | Tile steps to the 26 neighbouring tiles, re-planned every half second | Continuous movement and paths |
| Evasive routing | Jink: random choice among the 5 best next steps, speed 2/3 to full | Sidestep chance per projectile |
| Accuracy | Spread x speed factor (0.75 / 0.85 / 1.15), x 7 vs cloaked, x module factor (inverted: 0 with no module) | Spread = weapon value minus the module bonus (modules combined /1, /2, /4), no speed factor, cloak adds a distance-based term |
| Cloak after firing | Decloaked for 18 ticks (0.5 s), 9 after point defence | Decloaked for 1.5 s |
| Stasis | 36 ticks (1 s), reset by a new hit, speed to 0 | 2 s per hit, hits add up |
| Firing arc | UFOs fire in every direction | Every vehicle checks its weapons' arcs |
| Organisation legs | Raiders go home (Evasive) after 10 arrivals | Raids end by OpenApoc's own rules |
| Transtellar taxis | Never targeted while carrying agents, unless Transtellar is hostile | No exception |
| Overspawn | Vehicle type 33, walks through buildings and destroys them, everyone fires at it | Not present |

## Resolved questions

The first pass (2026-12-04) left eight open questions. All are answered above:

1. Point defence: the relation test is fixed data and aliens are always -100 to X-COM, so the
   original's point defence never fires at alien missiles. No playtest is needed to settle the
   code; whether OpenApoc copies the bug is a design decision (section 7).
2. Evasive routing: random choice among the five best steps and a randomised speed (section 6).
3. Accuracy, building fire and point-defence fire: section 7.
4. Retreating organisation vehicles keep fighting at full speed; raiders go home by leg count
   (section 8).
5. `0x5C880` is the Transtellar taxi exception (section 4); type 33 is the Overspawn
   (section 11).
6. +0x107, +0x26E, +0x26F named from their readers too (section 2). +0x26C has no reader or
   writer as a byte field; it is dropped.
7. Profiles 4, 9, 12, 13 and 14: the profile byte is written only with the constants 0, 2 and 6,
   the attack-mode buttons' 0-3 and the wave slot's code (5, 7, 8, 10, 11); they are dead data.
   Profile 0 is also set when a vehicle on a building or location attack runs dry.
8. Scramble: `0x5FBD0` only launches; target choice sets the order to the vehicle's own building
   first (section 4).

## Remaining unknowns

The two left by the second pass were closed on 2026-12-05: the +0x11 flag `0x70AD0` tests is the
owner organisation's "taken over" mark, not a building function's, and `0x70B70` / `0x711A0` are
read in full (section 11); the emergency teleport's v1.0 twin is `0x3C374`, called at the same
point of the decision step, after the teleporter lookup, with the same fields and constants.

What is still not known does not change any rule above:

- What the route planner does for an Overspawn that gives up and is sent to a gate (section 11).
- Animation states 1, 2 and 4 of the Overspawn have frames but no writer was found.

## Addresses

| GOG | v1.0 | What |
|---|---|---|
| `0x573A0` | `0x5760C` | Per-tick vehicle AI driver |
| `0x586C0` | `0x588F8` | Half-second decision step: retreat, target, goal, point defence, teleport, speed |
| `0x58930` | `0x58B88` | Target choice |
| `0x58EB0` | `0x59148` | Movement goal |
| `0x596A0` | `0x59980` | Speed control |
| `0x59530` | `0x597F8` | Point-defence target choice |
| `0x59B70` | `0x59E60` | Fire step |
| `0x59E20` | `0x5A120` | Fire at a vehicle |
| `0x5A5A0` | `0x5A918` | Fire at a building |
| `0x5B2C0` | `0x5B728` | Fire at a projectile |
| `0x39680` | `0x392EC` | Threat check during movement |
| `0x38E10` | `0x38A44` | Re-plan around threats |
| `0x39960` | `0x395E4` | Vehicle movement (tile steps) |
| `0x3C930` | `0x3C694` | Flying route planner |
| `0x3F770` | `0x3F704` | Road route planner |
| `0x5DAA0` | `0x5DF1C` | Apply profile (retreat threshold, mission type) |
| `0x5DB20` | `0x5DF98` | Retreat threshold only |
| `0x5D210` | `0x5D6E4` | Create a vehicle (default profile) |
| `0x772A0` | `0x77160` | Recompute vehicle stats (speed, acceleration, weapons, shield) |
| `0x5BC00` | `0x5C100` | Shield recharge |
| `0x5C520` | `0x5CA04` | Building defence launch |
| `0x5C6A0` | | Vehicle record limit for an organisation launch |
| `0x92EF5` | | Organisation vehicle raid (raid kind 6) |
| `0x5EA00` | `0x5EDDC` | Best working teleporter |
| `0x5E970` | `0x5ED5C` | Best working cloak (same form as `0x5EA00`, general +0xC) |
| `0x3C620` | `0x3C374` | Emergency teleport |
| `0x5BDA0` | `0x5C284` | Spread for a shot (speed, cloak, module factor) |
| `0x5BCB0` | `0x5C1B0` | Combine targeting modules into +0x18A |
| `0x5BED0` | | Gaussian scatter of the aim point |
| `0x58400` | | Point-defence scatter |
| `0x5B900` | | Firing-arc check (aliens exempt) |
| `0x538B0` | | Line-of-fire trace |
| `0x543D0` | | Launch a projectile |
| `0x566B0` | | Guided missile homing (random turns against a cloaked target) |
| `0x5C0D0` | | Cloak timer |
| `0x5C440` | | Stasis timer |
| `0x5C880` | | Transtellar taxi exception |
| `0x3F1B0` | | Evasive step choice (random among the 5 best) |
| `0x3AC90` | | Flying vehicle arrival: legs, mission types 2, 3, 5, Overspawn deployment |
| `0x34350` | | Road vehicle arrival |
| `0x3B670` / `0x3B7C0` | | Next spot around a target building / Overspawn spot at a building's foot |
| `0x70D50` / `0x70AD0` | | Create the Overspawn / choose its building |
| `0x70B70` | `0x70ACC` | Building destroyed: 10 x intact value below the original value |
| `0x70F00` / `0x711A0` | | Overspawn wave UFO's landing spot / free spot for the Overspawn |
| `0x41DC0` | | Where a walker (movement type 2) may stand |
| `0x41580` | | Overspawn step: smash scenery in its way |
| `0x41C00` / `0x41CE0` | | Overspawn turn / ground height |
| `0x41110` / `0x411D0` | | Overspawn graphics: load / draw |
| `0x30D60` | | Screen position; Overspawn walk frame |
| `0x7F8D0` | | Destroy one scenery tile (damaged tile, collapse under mass) |
| `0x602A0` | | Weapon count (the Overspawn counts as 1) |
| `0x5FBD0` | | Launch a parked flying vehicle |
| `0x5F7E0` | | Set aliens and X-COM to -100 towards each other |
| `0x5CEB0` | `0x5D360` | Nearest dimension gate |
| `0x5EB20` | `0x5EEDC` | Vehicle enters a building |
| `0x51250` | `0x51348` | Order an X-COM vehicle home |
| `0x10390` | `0x10380` | Hourly organisation purchases (profile 6) |
| `0x6DE50` | `0x6DE64` | Alien-dimension defender spawn (profile 6) |
| `0x546D0` / `0x54990` | `0x54764` / `0x54A28` | Projectile update / projectile hit |
| `0x51E60`, `0x51E80`, `0x51EA0`, `0x51EC0` | not matched | Attack-mode buttons (profile 0-3) |
| `0x92270` / `0x922B0` | `0x91DB0` / `0x91DE4` | Relation <= -50 / >= 75 |

| Data | What |
|---|---|
| `0x12D8BE` | Behaviour profiles, 15 x 0x94 |
| `0xE72F4` | Attack-mode button handlers (4 pointers); `0xE72E4` the altitude buttons' |
| `0x1285E8` | Vehicle types, 0x7E each (OpenApoc's `VehicleData`); +0x2E constitution, +0x30 crash constitution, +0x42 aggressiveness |
| `0x179A5C` | Projectiles in flight, 50 x 0x15E; +0x13A firing vehicle |
| `0x1277E4` / `0x1277E5` | Relation thresholds: hostile <= -50, allied >= 75 (i8, constant) |
| `0x16EC28` | Relations, 28 x 28 i8; row = the organisation whose attitude it is |
| `0x129ED2` | General equipment, 0x12 each; +0 accuracy field (90 / 80 / 70 / 50 for the four weapons controls), +8 missile jamming |
