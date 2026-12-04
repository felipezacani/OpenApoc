# Vehicle AI: behaviour of the original game

Clean-room behaviour notes, written from analysis of the original executables. They contain no
original code, decompiler output or disassembly; the raw analysis artifacts stay in the private
reverse-engineering workspace and must not be copied into OpenApoc.

Status: first pass, 2026-12-04. The data that drives every vehicle (the behaviour profiles), the
update cycle, target choice, movement goals, speed control, keeping distance, evasion, firing,
retreat and the building defence response are established. Weapon accuracy, the building and
point-defence fire routines and some fields are described only in outline; see "Open questions".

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
- **Point defence** in the original, as written, only picks guided missiles fired by an
  organisation whose relation to the defender is at least 75 (allied), in both builds. So it never
  shoots at hostile missiles. This looks like a bug; see "Open questions".
- When a building is hit by a hostile, its owner **launches defenders**: up to 5 of each
  vehicle type it has parked, with profile 6.

## Source

- Analysed in the patched GOG build, which is what players run: `UFO2P.EXE` SHA-1
  `e7488bf3de2efeaa3c1c72d3763eeeb35f727c56`. Addresses below are GOG addresses unless marked
  v1.0.
- Checked against CD v1.0 (`UFO2P.EXE` SHA-1 `6be861d611548f5a00b0b3bc49a82ed29d25fd4a`) with
  `compare_semantics.py`: every routine in "Addresses" except the emergency teleport has a v1.0
  twin with the same data references and only the usual encoding differences. The profile table
  and the incursion wave table are byte-identical in both builds.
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
| 9 | unused | yes | 8 all | yes | no | all | 5 | 4 | 10% |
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
  so does the alien-dimension defender spawn (`0x6DE50`).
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
| +0x02 | i16 | -1 free; 1 flying; 2 road vehicle (other values not analysed) |
| +0x2E | i16 | Home X-COM base index |
| +0x4E / +0x50 / +0x52 | i16 | Movement goal tile x / y / z |
| +0x6E | u16 | Current speed |
| +0xCF / +0xD0 / +0xD2 | u8 / i16 / i16 | Standing order: 0 = go to building +0xD0, 1 = vehicle +0xD0 (attack or follow), 2 = location (+0xD0, +0xD2), 0xFF = none |
| +0xD5 | u8 | Patrol route mode (waypoints at +0xD6 / +0xE0, index +0xEA) |
| +0xFC / +0xFE | u16 | Acceleration / deceleration, from engine power / weight, 1..10 |
| +0x100 | u16 | Top speed, from the engine (+4 when the vehicle weighs under 350) |
| +0x102 | u16 | Wanted speed (section 5) |
| +0x107 | u8 | Landed or parked (set on entering a building, cleared on take-off) |
| +0x10A | i16 | Building the vehicle is in, -1 when out in the city |
| +0x11A | i16[3] | Equipment slot of each weapon, -1 = none (first three weapons in slot order) |
| +0x120 | i16[3] | Ticks until each weapon may fire again |
| +0x126 | i16[3] | Weapon switched on (likely; the fire routine requires it) |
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
| +0x174 | u8 | City it is in (0 human, 1 alien dimension) |
| +0x176 | u16 | Weight (type weight plus equipment) |
| +0x17A | i16 | Current shield |
| +0x18D | u8[45] | Equipment item in each slot |
| +0x1BA | i16[45] | Ammunition per slot |
| +0x214 | i16[45] | Damage per slot (equipment stops working at a per-item limit) |
| +0x271 | u8 | Falling / crashing countdown (non-zero while going down) |

Equipment tables used (data addresses, both builds): items `0x1296A4` (0x18 bytes: +0 category
0 engine / 1 weapon / 2 general, +1 index into the category table); weapons `0x129B3C` (0x22
bytes, OpenApoc's `VehicleWeaponData`: +0 speed, +4 damage, +8 fire delay, +0xC guided, +0x10
range, +0x18 point defence); engines `0x129E90` (6 bytes: power, top speed); general equipment
`0x129ED2` (0x12 bytes: +0xA shielding, +0xC cloaking, +0xE teleporting).

## 3. Update cycle

`0x573A0`, every tick, for every vehicle in the current city:

1. Count down the weapon reload timers (by 1 per tick at normal speed; faster game speeds
   subtract more).
2. Out in the city: run the fire step (section 7). The vehicle the player is steering in the
   "manual" panel mode is skipped.
3. Out in the city (or on a mission of type 3): every 18 ticks, staggered by record index, run the
   decision step `0x586C0`:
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

Movement itself (`0x39960`, from the city main loop) is tile-based: a vehicle moves to one of
8 neighbouring directions or vertically, following a planned path of up to 7 steps, and re-plans
when it reaches the end, when another vehicle blocks the next tile, and when a threat is near
(section 6).

## 4. Target choice (`0x58930`)

1. **Orders first.** If the standing order is "vehicle" (+0xCF = 1), the ordered vehicle exists,
   is not going down, has not dropped under its crash threshold, belongs to someone else, and
   is hostile (relation <= -50) **or** our profile is 2 or 3 (Standard or Aggressive), it becomes
   the target. So Evasive and Defensive only attack ordered targets that are hostile.
2. **Profiles that look for targets** (+0x00 = 1). Every other vehicle is a candidate when it is
   hostile (our owner's relation towards its owner <= -50), out in the city in our city, not
   going down unless hostile, not under its crash threshold, within tile distance <= 2 x the
   profile's detection range, and does not fail the check at `0x5C880` (a special case for
   organisation 9 when it is not hostile; not analysed). Score:
   - minus the fine box distance between the two (in 1/32 tiles; height uses the vehicle's
     height / 2 + z),
   - plus 200 if that vehicle's current target is us,
   - plus, for each of its weapons, 10 x (weapon damage - our shield capacity) (can be negative).
   The highest score becomes the target. Candidates also include vehicles that are going down
   when a second relation test (`0x92270` again, likely the other way round) says hostile.
   **Scramble**: an armed vehicle that is not X-COM's and is parked in a building when it picks a
   target is given its own building as standing order and launched (`0x5FBD0`). So parked
   organisation fighters take off by themselves when a hostile comes within their detection
   range.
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
for profiles that look for targets, any hostile vehicle out in the city with a non-zero keep
distance k for its type within fine distance k x 32 (k tiles) is a threat; for the others only
the current target. A threat makes the route planner re-plan.

**Re-plan around threats** (`0x38E10`, used by the flying route planner `0x3C930`):

1. Threats are the hostile vehicles that carry a weapon, are not going down, have a keep
   distance for their type, and are within tile distance 2k + 4 (k + 2 tiles). A landed or parked
   vehicle only counts if one of its type fired at us in the last 35 ticks. Profiles that do not
   look for targets consider only their target.
2. If there is any threat: let s = the nearest threat's tile distance, clamped to 4..5. Candidate
   points are the 8 compass points s tiles away at the current height.
3. Each candidate scores: the sum of its tile distances to all threats, but for the vehicle we
   have been ordered to attack the term is replaced by 2k + 4 when farther than that, else by
   d - 4 x (2k + 4 - d) (being too close costs four times over); minus its tile distance to our
   movement goal; minus 2 per eighth of a turn needed to head there. The best point becomes the
   next step.

The effect: a craft keeps its ordered target at its preferred distance, stays away from other
threats and stays near its course. Road vehicles do not use this.

**Evasion under fire**: when the profile's evade flag (+0x6A) is set and a vehicle of a type the
profile evades (+0x6B) fired at us within the last 35 ticks, the route planners (`0x3C930`
flying, `0x3F770` road, and `0x33CF0`) switch to evasive routing. Which routes that produces was
not analysed.

## 7. Firing (`0x59B70`)

Skipped while going down, under the crash threshold, when the profile may not fire (+0x24), and
while a flag at +0x26F is set (not analysed). For each of the 3 weapons:

1. It must have ammunition (or use none), be reloaded, be switched on and not be damaged beyond
   its limit.
2. **Normal weapon**:
   - On a building mission (mission type 1 or 4, target building set): if there is no target
     vehicle, or `random(100) < 50`, fire at the building (`0x5A5A0`; not with weapon index 14).
   - Otherwise, if there is a target and the profile may fire at its type (or the target is type
     33): fire at the vehicle (`0x59E20`).
3. **Point-defence weapon**: fire at the projectile chosen by `0x59530` (`0x5B2C0`).

If no weapon could be used at all and the profile chases, a vehicle of an organisation other than
X-COM and the aliens switches to profile 0.

**Fire at a vehicle** (`0x59E20`):

1. Fine box distance d to the target; it must be below the weapon's range.
2. Lead the target: t = d / projectile speed; the aim point moves t x the target's speed / 4 along
   its current heading (a road vehicle along its road segment), vertically t x vertical speed / 8.
3. Line-of-fire check (`0x538B0`); when blocked, mark the weapon "no line of fire" (+0xF8 slot
   status 3) and do not fire.
4. Firing-arc check (`0x5B900`); when outside, mark "out of arc" (status 5).
5. Aim adjustments (`0x5BDA0`, `0x5BED0`, likely accuracy; not analysed) and launch the
   projectile (`0x543D0`). If the launch fails, retry next tick.
6. On a launch: the target remembers us as last attacker (+0x134) and our type for 35 ticks
   (+0x136); the weapon's reload is fire delay / 2 + `random(fire delay)` ticks; one round of
   ammunition is used. An X-COM weapon that runs dry reports it. An organisation vehicle (not
   X-COM, not aliens) with every weapon dry looks for a building of its own (`0x92460`): if found,
   it is ordered there, with profile 0; otherwise it drops its order.

**Point-defence target** (`0x59530`): among the 50 projectiles in flight, the nearest guided one
whose firer still exists and whose firer's owner has relation >= 75 towards our owner. Both
builds test "relation >= 75" here (GOG `0x922B0`, v1.0 `0x91DE4`), while target choice tests
"<= -50". Read literally, point defence only shoots down missiles fired by allies.

## 8. Retreat and emergency teleport (`0x586C0`)

- When health falls below the retreat threshold (+0x168) while still at or above the crash
  threshold, the vehicle is marked as giving up (+0x16A).
- An X-COM vehicle that gives up in the human city, out of buildings, whose home base exists,
  and that is not already ordered to its home building, reports "returning to base" (message 6)
  and is ordered home (`0x51250`).
- An alien vehicle that gives up heads for the nearest gate (section 5).
- For other organisations the flag only raises the wanted speed to top speed (section 5); no
  route home was found.
- **Heavy damage**: if the damage taken since the last decision (+0x162) is more than 15% of the
  current health, the vehicle is above its crash threshold and it has a working teleporter
  (`0x5EA00`), it teleports (`0x3C620`): up to 10 tries of a spot `random(50) - 25` tiles away in x
  and y, at height `random(8) + 1`, inside the map and with its whole footprint free.

## 9. Shields

Shield capacity (+0x132) is the sum of the shielding value of every shield generator fitted
(`0x772A0`, which also sets top speed, acceleration and the weapon slots). Every 36 ticks
(`0x5BC00`), while the shield (+0x17A) is below capacity, each working shield generator adds 1
point, never past capacity.

## 10. Building defence (`0x5C520`)

Called when a projectile hits a building (`0x54990`) whose owner is hostile to the firer. For each
vehicle type the owner has parked, it launches (count + number of buildings - 1) / number of the
owner's buildings vehicles, at most 5, each with profile 6 and the attacker remembered in +0x132
of the launch record. Profile 6 then hunts every hostile within 15 tiles and chases it.

## Comparison with OpenApoc (2026-12-04, fork master 676bb6a1)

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
| Point defence | Only allied missiles (apparent bug) | Hostile missiles |
| Building defence | Up to 5 vehicles per type, profile 6 (hunt and chase within 15 tiles) | Every vehicle that can defend, patrol around home 5 times |
| Scramble | Armed parked organisation vehicles take off when a hostile enters their detection range | Only when their building is attacked |
| Movement | Tile steps in 8 directions, re-planned every half second | Continuous movement and paths |

## Open questions

1. Point defence: confirm in play whether the original's point defence ever fires at alien
   missiles. The code tests relation >= 75 in both builds. Decide whether OpenApoc should follow
   it.
2. Evasive routing: what the route planners do differently when evading (`0x3C930`, `0x3F770`,
   `0x33CF0` around their +0x6A tests).
3. Accuracy: `0x5BDA0` / `0x5BED0` (aim adjustment before launch) and the building fire routine
   `0x5A5A0` and point-defence fire routine `0x5B2C0` were not read.
4. Retreating organisation vehicles: no route home was found; check the other readers of +0x16A.
5. The check at `0x5C880` (organisation 9, agent records with +0x7D = 3) and vehicle type 33.
6. The "landed or parked" flag +0x107 and the flags at +0x26E / +0x26F / +0x26C were named from
   their writers only.
7. Profiles 4, 9, 12, 13 and 14 have no writer in either build; mission type 4 (profile 9) is
   therefore never used by a UFO.
8. The scramble (section 4) calls `0x5FBD0`, read here only as "launch"; confirm what it does
   with the vehicle's previous order.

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
| `0x5EA00` | `0x5EDDC` | Best working teleporter |
| `0x5E970` | `0x5ED5C` | Best working cloak (same form as `0x5EA00`, general +0xC) |
| `0x3C620` | not matched | Emergency teleport |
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
