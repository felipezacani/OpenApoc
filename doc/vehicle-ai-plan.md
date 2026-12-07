# Plan: make the city vehicle AI behave like the original

An implementation plan built on [vehicle-ai-spec.md](vehicle-ai-spec.md). Follow the clean-room
rules in [reverse-engineering/README.md](reverse-engineering/README.md): code is written only from
the specs in this directory.

Written 2026-12-04, after the spec's open questions were closed (fork `master` @ `f23bb6be` plus
the spec update).

Status (2026-12-05): Phase 2 done, steps 1-14 on fork `master` (last: `a02ecdb2`). Phase 3
done: steps 15-18 (the default flight and the Overspawn) implemented and tested; see "Progress".

## Where we stand

The original drives every city vehicle, X-COM's included, from one set of routines steered by
15 behaviour profiles (spec section 1). OpenApoc has four attack modes, a closest-target rule,
weapon-range-based distances, random sidesteps and dodge rolls (spec "Comparison with OpenApoc").
Its low-level parts work well and stay: continuous movement and path finding, projectiles and
their lead, line of fire, damage, shields, cloaking, missiles, the arena. What changes is the
decision layer on top: who targets whom, where a vehicle wants to be, how fast, when it fires,
when it gives up.

No reverse engineering blocks the work. The spec's "Remaining unknowns" are details (Overspawn
target filters, a point-defence clamp, one routine that clears the give-up flag).

## Decisions (agreed 2026-12-04)

1. **Movement model: keep OpenApoc's mover.** The original moves in whole-tile steps to the
   26 neighbouring tiles and re-plans every half second (spec 3); OpenApoc moves continuously
   along paths. OpenApoc's mover stays and is fed the original's decisions: the movement goal
   (spec 5), the keep-distance point (spec 6), the evasive next step (spec 6) and the wanted speed
   (spec 5) become the mover's next waypoint and speed. The spec rules that pick a "next step" are
   applied to the tile the mover is about to enter. Rewriting movement into tile steps would touch
   every vehicle, the road network and the UI for little visible gain.
2. **The original's two bugs are not copied** (spec 7):
   - Point defence picks the nearest guided missile fired by a hostile organisation
     (relation <= -50), as OpenApoc does now, not only allied missiles.
   - Targeting modules reduce scatter the way the equipment screen shows: spread x (100 - b) / 100,
     with b combined as p1 + p2 / 2 + p3 / 3 + ... (step 10). Copying the bug would make
     unequipped craft never miss a target that flies straight.
   Both are listed in [README.md](README.md) as deliberate differences.

## Ground rules

- One branch per step (`feat/og-vehicle-ai-*`), one commit per rule, merged to fork `master`.
- Replace OpenApoc's behaviour with the original's; no toggles, unless the original has a bug
  that should not be copied (decision 2).
- Ticks: the spec counts original ticks (36 per second); OpenApoc has 144 (`TICKS_MULTIPLIER` 4).
  Convert in one place (a helper next to the vehicle AI), never inline.
- The original's RNG returns `0..n` inclusive: `random(100) < 50` is
  `randBoundsInclusive(rng, 0, 100) < 50` (50 of 101).
- Hostile in the original is relation <= -50, allied >= 75 (spec 7). OpenApoc's
  `Organisation::isRelatedTo` uses `< -50` for hostile; use the spec's tests in the new code.
- New saved state (profile, retreat threshold, give-up flag, legs, timers, last attacker,
  "fired at by type" memory) goes into `Vehicle` and the serialisation XML with defaults, so old
  saves load: a missing profile comes from the saved `attackMode` (X-COM) or the creation default.
- After each step update the "Known differences" list in [README.md](README.md).
- Checks: the vehicle arena (`data/arena.json`, `game/ui/arena/`) for every combat step, plus a
  city game run for steps that touch organisations and incursions. Add a debug log of each
  half-second decision (target, score, goal, wanted speed, evading) to compare with the spec.

## Phase 1: reverse engineering

Done (spec, 2026-12-04). Only the spec's "Remaining unknowns" are left; none of them blocks a
step below. Step 12 needs the first one.

## Phase 2: implementation

1. **Profile data.** Add the 15 profiles (spec 1: looks, keep distance per type, fire per type,
   chase per type, evade per type, detection range, mission type, retreat percent) to the game
   rules. Extract them from the program like other `UFO2P` tables (v1.0 file offset 0x18EF62,
   15 x 0x94) rather than typing them in. Per-type arrays are indexed by the original vehicle type
   order (spec 1); record that index on every `VehicleType` at extraction. Test: the extracted
   table matches spec 1 row by row.
2. **Profile on every vehicle.** `Vehicle::aiProfile` and `retreatThreshold` (percent x type
   constitution / 100), set by:
   - the attack-mode buttons (`cityview.cpp`) and the arena's `attack_mode`: Evasive 0,
     Defensive 1, Standard 2, Aggressive 3. `AttackMode` stays as the UI's view of profiles 0-3;
   - creation: Evasive for Airtaxi, Airtrans, Autotaxi, Autotrans, Civilian Car, Blazer Turbo
     Bike; Standard for every other type;
   - organisation purchases, building defence launches and alien-dimension defenders: 6;
   - UFOs by wave (`gamestate.cpp` incursion launch): Attack 5, Infiltration 7, Subversion 8,
     Overspawn 10, escorts 11;
   - running dry (step 9): 0.
   Also the mission type from the profile, where OpenApoc's missions have an equivalent.
3. **Decision cycle.** Split `Vehicle::update` into the original's cadence (spec 3): fire every
   tick; decide every 18 original ticks, staggered by vehicle index; shields every 36. Add the
   per-vehicle memory the decisions read: last attacker, "fired at by type" (35 ticks), damage
   taken since the last decision, holding still.
4. **Target choice** (spec 4): ordered target first (Evasive and Defensive only if hostile);
   profiles that look score every hostile within 2 x detection range in tile distance (distance,
   +200 if it targets us, +10 x (its weapon damage - our shield capacity) per weapon); the others
   answer only their last attacker; group members take the leader's target; the Transtellar
   taxi exception; the scramble of parked armed organisation flyers. Replaces
   `findClosestEnemy` and the patrol mission's auto-attack.
5. **Movement goal and speed** (spec 5): give-up goals (X-COM home with the "returning to base"
   message, UFOs to the nearest gate), escorts follow their escorted type, chase only for
   profiles with the chase flag, group follow with the original's offsets, else the standing
   order. Speed control replaces "always top speed": match the target's speed around the keep
   distance, 2/3 cruise without a target, full speed when giving up or chased. Remove the
   weapon-range divisors in `VehicleMission` AttackVehicle.
6. **Keeping distance** (spec 6) for flyers: the threat check, then the 8-point re-plan 4-5
   tiles away scored against all threats, the ordered target at its keep distance, the goal and
   the turn. Its winner becomes the mover's next waypoint. Replaces `findSidestep` and the 33%
   face-the-target turn.
7. **Evasion** (spec 6): while fired at by an evaded type within 35 ticks, random choice among
   the five best next steps and a speed between 2/3 and full. Removes the per-projectile dodge
   rolls in `FlyingVehicleMover::updateIdle` (10 / 50 / 80 / 100%).
8. **Firing** (spec 7): fire flag and per-type fire flags (always at the Overspawn), building
   missions firing at the building in 51 of 101 cases when they also have a vehicle target, no
   Stasis Bomb at buildings, aliens exempt from firing arcs, reload delay / 2 +
   `random(delay)`, the target remembering its attacker. Building fire aims at a random solid
   tile of the building.
9. **Ammunition**: an organisation vehicle (not X-COM, not aliens) with every weapon dry goes to a
   building of its own with profile 0, or drops its order; an organisation vehicle that chases
   with no usable weapon switches to profile 0.
10. **Accuracy, cloak, stasis** (spec 7): the spread model (speed factors 0.75 / 0.85 / 1.15,
    x 7 against a cloaked target, the module factor as decided in decision 2) in
    `City::accuracyAlgorithmCity`; decloak for 18 ticks after firing (9 after point defence)
    instead of 1.5 s; stasis 36 ticks, reset not added, speed set to 0, no decisions or fire
    while it lasts.
11. **Retreat and teleport** (spec 8): give up below the retreat threshold; organisation
    vehicles keep fighting at full speed; legs (10 for organisation raids, the wave slot's count
    for UFOs) end in going home with profile 0 or, for UFOs, giving up; the emergency teleport on
    losing more than 15% of health in half a second.
12. **Building defence and raids** (spec 10, 8): when a building is hit by a hostile, its owner
    launches up to 5 parked vehicles per type, split over its buildings, with profile 6.
    Replaces `Building::underAttack`'s "every vehicle patrols home 5 times". Organisation raids
    (`organisation.cpp`) get 10 legs.
13. **Point defence** (spec 7), hostile missiles per decision 2: target choice at the decision
    cadence, lead by half the flight time, its own coarser scatter.
14. **Remove** the replaced code: closest-enemy targeting, idle turning towards enemies, dodge
    rolls, sidesteps, distance divisors. (`updateCargo`'s "Aggressive vehicles do not ferry" is
    cargo handling, not combat AI, and is out of scope.)

Progress:

- Step 1 done: `VehicleAIProfile` (`game/state/rules/city/vehicleaiprofile.h`), extracted into
  `GameState::vehicle_ai_profiles` with `VehicleType::aiTypeIndex`; older saves take both from
  the game data on load. Test: `tests/test_vehicle_ai.cpp`.
- Step 2 done: `Vehicle::aiProfile` and `retreatThreshold`, set by `Vehicle::setAIProfile` (the
  attack-mode buttons and the arena go through `setAttackMode`; the arena also takes
  `ai_profile`). Organisations' starting fleets get 6 as well: the original's new-game setup runs
  the same purchase routine (spec section 1). OpenApoc's incursion "attack list" UFOs get 5.
  The original's mission type is not stored: OpenApoc's incursion missions already stand for it,
  and later steps read it from the profile. Older saves: X-COM from the saved attack mode, UFOs
  from their mission, organisations 6 (Evasive types keep 0).
- Step 3 done: `game/state/city/vehicleai.{h,cpp}` holds the decision layer. `VehicleAI::decide`
  runs every 18 original ticks per vehicle, staggered by a hash of its name, at any game speed;
  `fromOriginalTicks` is the one tick conversion. Memory on `Vehicle`: `lastAttacker`,
  `firedAtByType` (35 original ticks, keyed by the type's AI index) and `damageSinceDecision`.
  Shield recharge already matched spec 9 (1 point a second per generator) and stays.
  The fire step still runs every tick in `Vehicle::update`. "Holding still" is left for the step
  that reads it.
- Step 4 done: `VehicleAI::chooseTarget` sets `Vehicle::aiTarget` each decision (ordered
  vehicle, scored hostiles within the detection range, or the last attacker), with the
  Transtellar taxi exception and the scramble (take off, standing order: the same building).
  Decisions also run for parked vehicles, which the scramble needs. The fire step shoots at
  `aiTarget` when the profile may fire and fires at its type; `findClosestEnemy` and the patrol
  auto-attack are gone; the idle turn and the escort manoeuvre follow `aiTarget`. Not done: the
  group mode's shared target (OpenApoc has no group mode with a leader). Test: scenarios and a
  short headless fight in `tests/test_vehicle_ai.cpp`.
- Step 5 done: speed control sets `Vehicle::wantedSpeed`, which the movers use at each tile step
  (no acceleration model: the speed changes at the next tile). A chase is an `AttackVehicle`
  mission with `aiChase`, put above the standing order by `VehicleAI::updateChase` and finished
  when the target changes or the chase rule fails. `AttackVehicle` flies to the target's tile
  (one higher when the target is above the ground, a point up to 2 tiles off when on it); the
  weapon-range divisors are gone. Road vehicles stop at the profile's keep distance and face the
  target (the original routes them to it; they have no keep-distance re-plan). Left for later
  steps: the giving-up goals (step 11) and the escort's "nearest of the escorted type" (OpenApoc's
  escorts follow their wave's primaries, as before).
  Found while testing: only Megapol's parked vehicles run decisions (the original tests the
  owner, organisation 3, not a mission type as the spec first said). Even so, Megapol's police
  chasing gang vehicles kept turbo blocked for 2473 of the first 7200 seconds of a new game
  (before the new AI: 17), and `test_alien_lifecycle`, which waits on turbo, did not finish.
  Turbo now ignores organisation-only fights (user decision, 2026-12-04): 0 of 7200 blocked.
- Step 6 done: `VehicleAI::keepDistanceStep` runs at each tile step of a flyer
  (`Vehicle::getNewGoal`) during the missions that move it through the air. With a threat
  within the keep distance it picks the best of the 8 points (`keepDistancePoint`), routes one
  step towards it and drops the mission's route, which the mission plans again once the threats
  are gone. "Holding still" is a vehicle with no missions. `findSidestep` is gone. A Standard
  craft ordered to attack a UFO now holds at about 6 tiles instead of flying onto it. Re-reading
  `0x38E10` corrected the spec: the candidate points take the goal's height, and profiles that
  do not look count their target within k + 2 tile-distance units.
  Then corrected after tracing the routine's callers (spec 6 "When the re-plan runs" and
  "Damaged aliens flee wider"): the vehicle follows up to 7 planned steps towards the point
  (`Vehicle::keepDistancePath`) and re-plans at their end, every 7 steps along the mission's
  route (`stepsSinceReplan`, standing in for the original's re-plan at the end of each 7-step
  path) and, for flyers, at once when a threat is within the keep distance. Road vehicles keep
  distance too, routed along the roads. Flyers skip it when going down, when X-COM's and heading
  for a building or a dimension gate, and when not the aliens' and no weapon with ammunition
  bears on the engaged vehicle (`Vehicle::inFiringArc`, the arc test taken out of
  `getFirstFiringWeapon`). Damaged aliens count every hostile within tile distance 31. A
  Standard craft attacking a UFO now settles at about 9 tiles (2k + 4 = 20 tile-distance
  units).
- Step 7 done: `VehicleAI::nextStep` (from `Vehicle::getNewGoal`) takes the keep-distance step,
  then, while `evading` (above the crash threshold, fired at within 35 ticks by a type the
  profile evades), `evasiveStep`: the enterable neighbours ranked by OpenApoc's path distance to
  the goal (the keep-distance point when diverting), random(5) over the best five as `0x3F1B0`
  does, and the wanted speed set to 2/3 of top + random(top / 3). When the roll lands on a slot
  with no candidate the original makes no plan that time; OpenApoc takes the ordinary step
  instead. Applied at every tile step (the original picks the steps of each up-to-7-step plan
  this way), for flyers and road vehicles. The dodge rolls in `FlyingVehicleMover::updateIdle`
  are gone. After an AI step off a route, only attack and follow missions drop their route;
  route-following missions notice the gap and plan again (step 6 dropped every mission's route,
  which left some without a goal).
- Step 8 done: `VehicleAI::fire` replaces `Vehicle::fireAtBuilding` and the single "first weapon
  that can fire" shot: every weapon that can fire decides (`weaponAim`): on an `AttackBuilding`
  mission, the building when there is no target vehicle or `random(100) < 50`, never with the
  Stasis Bomb Launcher; otherwise the AI target when the profile fires at its type or it is the
  Overspawn (type index 33). `Vehicle::attackBuilding` aims at `buildingAimPoint` (a random
  column from height 1 up, twice, then every column from the top) with a line-of-fire check in
  which the building's own parts do not block. Firing arcs exempt the aliens' vehicles (was:
  UFO types), and guided weapons outside their arc no longer fire straight ahead: no weapon
  fires outside its arc. Reload: `fromOriginalTicks(2 x (d / 2 + random(d)))` with d the data's
  fire delay, because the original counts reloads down once per two ticks (spec 3, corrected);
  the average is OpenApoc's old fixed reload. Left as OpenApoc's: the target lead (OpenApoc's
  collision-based lead instead of t x speed / 4), point defence (step 13), the UFO's new target
  building when one is destroyed (step 12), dry weapons (step 9).
- Step 9 done: `VehicleAI::checkUnarmedChaser` at every fire step (an organisation vehicle whose
  profile chases and that has no weapon with ammunition turns Evasive; unarmed purchases with
  profile 6 do so on their first fire step, as in the original) and `weaponRanDry` after a
  shot empties a weapon (every weapon dry: a random building of the owner's it can enter,
  `0x92460` then the reachability check `0x4D9B0`, as a "go to building" order with Evasive;
  no building at all: orders dropped). OpenApoc's "weapon out of ammo" notification, never
  sent before, now goes out when an X-COM weapon runs dry. "Can enter" stands in for
  `0x4D9B0`: a landing pad for flyers, a car entrance for road vehicles.
- Step 10 done: `VehicleAI::spread` gives `City::accuracyAlgorithmCity` the spread (the data's
  accuracy field x 75 / 85 / 100 / 115 % by the firer's speed, x 7 at a cloaked target, x
  (100 - b) / 100 for the module bonus b, decision 2); the scatter routine already matched
  `0x5BED0`. Modules now combine as p1 + p2 / 2 + p3 / 3 (`VehicleType::getAccuracy`, was
  p1 + p2 / 2 + p3 / 4; the equipment screen shows the same value). The cloak returns 18
  original ticks after firing (was 1.5 s) and 9 after point defence; missiles homing on a
  cloaked vehicle turn by rate - random(rate x 7 / 4) (`0x566B0`, read from the disassembly:
  from turning away at 3/4 of the rate to the full rate). Stasis lasts 36 original ticks and
  a new hit starts it again (was the data's 288 OpenApoc ticks, added up). Not done: the
  original also sets the vehicle's speed to 0, which needs the acceleration model OpenApoc's
  mover lacks; the vehicle resumes at its wanted speed.
- Step 11 done: `VehicleAI::retreatCheck` (every decision: give up below the threshold and above
  the crash threshold; X-COM in the human city ordered home with `VehicleEscaping`, which
  OpenApoc had but never sent), `giveUpGoal` (aliens to the nearest gate, before chasing;
  organisations out of legs home as Evasive through `sendHome`, shared with running dry),
  `arrived` (legs, from `AttackBuilding`'s route end; flyers only, as the original), the
  original's next point around the building (`buildingWaypoint`, `0x3B670`) for flying building
  attacks, and `emergencyTeleport` (no charge needed, as the original). Giving up forces top
  speed and is cleared by gate crossing and by an alien going down. The wave table's per-slot
  legs and retreat percents are in `data/common_patch/gamestate/ufo_incursions.xml`
  (`UFOIncursion::legs` / `retreatPercent`; OpenApoc's incursions map one to one onto the 45
  waves, I1-I20, A1-A10, S1-S10, O1-O5, S8's two slots swapped). Approximations: legs exhausted
  by an organisation act at the next decision (≤ half a second later) instead of at the arrival;
  an escort is recognised by profile 11 rather than by the escort-of slot; the next point around
  the building takes OpenApoc's preferred altitude instead of keeping the height, and the
  original's `random(3) + 1` speed until the next decision is not copied; the teleport needs the whole footprint inside the map; the `0xF3C78` late-game
  override (20 legs) is not modelled, OpenApoc has no such flag; the default flight `0x3BA20`
  (radius and area per slot) is documented but OpenApoc's patrol is kept.
- Step 12 done: `VehicleAI::defendBuilding` replaces `Building::underAttack`'s "every vehicle that
  can defend patrols home 5 times": never for X-COM; for each type the owner has parked in the
  city, (count + buildings - 1) / buildings flyers, at most 5, with profile 6, out to a point
  around the building and back into it; at most 10 of the owner's vehicles out (Megapol 20).
  `VehicleAI::raidBuilding` replaces the UnauthorizedVehicle raid's selection (the data's
  `attack_vehicle_types` and `max_attack_vehicles` are no longer read): up to 2 flyers with a
  non-zero aggressiveness of the first type the organisation has more than one of, each with 10
  legs, then home. Spec section 10 corrected: the launch sets the target building +0x15A, not an
  attacker at +0x132. Approximations: the original's stock is a count, created at the attacked
  building (defence) or a random own building (raid); OpenApoc's parked vehicles take off from
  where they are parked, the attacked building's first. A launched vehicle still parked counts
  towards the 10 / 20. The 80-record limit is not modelled. OpenApoc's extractor gives types of
  manufacturer 0 an aggressiveness of 1000, which organisations do not own in practice.
- Step 13 done: point defence follows spec 7. `VehicleAI::choosePointDefenceTarget` runs at each
  decision (before the teleport) and keeps the nearest guided missile whose firer is alive and
  hostile (decision 2); `VehicleAI::fire` sends point-defence weapons at it
  (`VehicleAI::firePointDefence`: half the flight time ahead along the missile's motion, range,
  line of fire and arc as usual, cloak off for 9 ticks) and counts their last round towards
  "every weapon dry"; `VehicleAI::pointDefenceScatter` is `0x58400` on scaled city positions
  (they are the original's fine units). Replaced: `Vehicle::findClosestHostileMissile`, which
  checked arcs at every tick and fired point defence before, and instead of, every other weapon.
  The choice is not saved (a weak reference to the missile); after a load the next decision
  chooses again. Spec 7 now gives the scatter's distance estimate and short-range box in full.
  Approximation: the choice is the nearest by straight-line distance, the original's integer
  estimate `0x38A50` is not copied.
- Step 14 done: the leftovers of OpenApoc's own combat AI are gone. The idle turn in place towards
  the AI target (a vehicle with no mission turned until the target was inside its widest arc;
  the original changes heading only by moving, spec 6), the ground mover's empty idle hook, and
  the "let the enemy dodge us" reset of the target's idle timer on each shot (the dodge rolls it
  woke went in step 7). Already gone in earlier steps: closest-enemy targeting and the patrol
  auto-attack (4), the weapon-range divisors (5), the dodge rolls (7), the point-defence path
  (13). Kept: road vehicles at their keep distance still face the target (`AttackVehicle`, step
  5), and `VehicleAvoidance::Sidestep` is route planning around a tile taken by a vehicle, not
  combat. Phase 2 is complete.
- Step 15 done: the wave slots' default-flight radius and area are in `ufo_incursions.xml`
  (`UFOIncursion::flightRadius` / `flightArea`, copied to `Vehicle` at launch and saved).
  `VehicleMission::defaultFlight` is a patrol whose points come from `VehicleAI::defaultFlightPoint`
  (`0x3BA20` with its fallbacks, in the original's map coordinates, offset +20); each point after
  the first is an arrival that counts a leg (as mission type 0), and the flight ends when the
  vehicle gives up. An alien with no mission takes it, in both cities, instead of heading for a
  gate (human city) or OpenApoc's patrol (alien city); an escort with nobody left gives up, and an
  infiltrator or subverter gives up once it has deposited (mission types 2 and 3 do in the
  original), so both still leave at once. Approximation: the point's height is OpenApoc's
  preferred altitude, not the current height. Not done: an organisation vehicle on mission type 0
  arriving at a location order is removed from the city in the original (spec 8).
- Step 16 done: the extractor reads 34 vehicle records; the 34th (no name) is
  `VEHICLETYPE_OVERSPAWN`, of the new type `VehicleType::Type::Walker` (counted as ground), with
  the megaspawn icon of `vs_icon` (3) and OpenApoc's large-circle map icon (the original's map
  icon was not traced). Its animation is `VehicleType::walker_animation`: for each AD entry
  (state x 8 + facing), the frames, each the images drawn in order (`PCKSHADOW` of `OVER-S`, then
  `OVER-B`, `OVER-A` as the draw order names them). `TileObjectVehicle::getWalkerFrame` picks the
  frame as `0x411D0` does (walking when it has speed, standing on diagonals, south's frame 0 as 1)
  and the isometric view draws every image of it; `Vehicle::walkerState` / `walkerFrame` are
  saved. An older save takes the type from the game data (`GameState::loadGameData`, shared with
  the profiles' backfill). Checked in the vehicle arena: it stands on the road with its shadow.
- Step 17 done: `WalkerVehicleMover` (`vehicle.cpp`) and `WalkerTileHelper` (`vehiclemission.h`).
  Paths are OpenApoc's A* over the 26 neighbours where `VehicleAI::walkerMayStand` (`0x41DC0`)
  allows, step cost the distance, up to 1000 iterations (the original's road planner is not
  copied). Each step turns one eighth per original tick (4 OpenApoc ticks) before moving; height
  is the ground's (`Tile::getRestingPosition`), interpolated along the step; the walking frame is
  the progress through the step x 384 / 39. On each new step and when a smash animation ends,
  `VehicleAI::walkerObstacle` checks the step's box (3 tiles high) for walk-none scenery: smashing
  starts (state 5, 12-tick hold) or, when already smashing, `VehicleAI::walkerSmash` lands on the
  first tile: OpenApoc's `Scenery::die` (its damaged tiles and collapse stand in for `0x7F8D0`),
  the relation update for a destroyed tile, `Building::underAttack` (OpenApoc's message timer and
  the step 12 defence), an explosion. Approximations: speed is OpenApoc's conversion of top speed
  4 (about 2 s a tile); the destruction report is OpenApoc's own.
- Step 18 done: an Overspawn wave's primary UFOs get `VehicleMission::overspawnDrop` (a patrol
  with a flag) instead of a building attack: the goal from `VehicleAI::overspawnLandingSpot`
  (`0x70F00`; the UFO's height is its type's size in tiles; columns outside the original's map
  are skipped, and the order within each ring of the spiral was not traced), a 36-tick snooze on
  arrival, then `VehicleAI::deployOverspawn` (`0x70D50`, free spot `0x711A0`) and it gives up.
  The Overspawn starts with no legs and `VehicleMission::overspawnWalk`: the building of
  `VehicleAI::overspawnBuilding` (`0x70AD0`, from a random entry of the city's building list),
  spots from `VehicleAI::overspawnSpot` (`0x3B7C0`, 15 tries, then another building), each spot
  after the first an arrival (a leg, mission type 4); with no building left it is removed. Choices
  where the original was not traced: when every building picked in one go fails, it waits 36
  ticks and tries again; giving up does not send it to a gate (it keeps walking); an idle
  Overspawn (its orders cancelled) starts walking again. In a city without buildings (the vehicle
  arena) it removes itself at once, as the rule says.

Steps 1-4 are the core; after them every vehicle picks targets like the original. Steps 5-7 make
it fly like the original, 8-11 fight and give up like it, 12-13 change the city's response.

## Phase 3

Started 2026-12-05. The spec's remaining unknowns were closed first (spec section 11 rewritten:
the Overspawn walks through buildings, it does not roam roofs or fire). Coordinates: OpenApoc's
city is the original's 100 x 100 x 10 map at offset (+20, +20, +1) in a 140 x 140 x 13 map, so
every map rule of the spec is translated through one helper.

15. **Default flight** (spec 8, `0x3BA20`). The wave slots' waypoint radius and flight area go
    into `ufo_incursions.xml` next to the legs; a UFO keeps them (saved). An alien in the human
    city with no mission that is not giving up flies to the next default-flight point instead of
    leaving through a gate, and each arrival counts a leg (spec 8), so it leaves when its legs run
    out. In the alien city the point is any spot of the original's -10..100 range (inside the map),
    replacing OpenApoc's alien-city patrol for UFOs.
16. **The Overspawn's type and graphics** (spec 11). The extractor reads vehicle type 33 as
    `VEHICLETYPE_OVERSPAWN` (a new walker type) and its animation (`OVER-.AD/.UA/.UF` with the
    `OVER-S/A/B` packs) as per-state, per-facing frames of layered images; the city renderer draws
    a walker from them by its animation state and frame. Older saves take the type from the game
    data, as with the profiles (step 1).
17. **Walking** (spec 11). A walker mover: tile steps over the 26 neighbours where it may stand
    (`0x41DC0`, building ground floors included), planned by OpenApoc's path finder with that
    test; turning one eighth per original tick before moving; height from the ground tiles; walk
    frames from the progress through the tile. Smashing: solid scenery in the step's box stops it
    for 12 original ticks with the smash animation, then destroys the first such tile as a hit
    would and counts as an alien attack on the building's owner.
18. **Overspawn waves** (spec 11). The wave's UFO flies to a free open spot (`0x70F00`), holds
    for 36 original ticks, deploys the Overspawn below it (`0x70D50`) and gives up. The Overspawn
    picks a building (`0x70AD0`) and walks to spots at its foot (`0x3B7C0`), a new building when
    none is left, and is removed when no building is left. Replaces the "Implement Overspawn"
    plain attack.

Not planned: **tile-step movement** for every vehicle. Decision 1 stands; nothing in steps 1-14
showed that the continuous mover cannot follow the original's goals.
