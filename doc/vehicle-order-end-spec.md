# End of a vehicle attack order: behaviour of the original game

Reverse-engineered behaviour notes, written from analysis of the original executables. They contain
no original code, decompiler output or disassembly; the raw analysis artifacts stay in the private
reverse-engineering workspace and must not be copied into OpenApoc.

## Source

- Analysed in the patched GOG city program (`UFO2P.EXE` SHA-1
  `e7488bf3de2efeaa3c1c72d3763eeeb35f727c56`, Ghidra program `UFO2P_GOG`), 2026-12-26. Addresses are
  GOG addresses. Companion to OpenApoc doc/vehicle-ai-spec.md (sections 2-6), whose field names and
  addresses are reused: standing order +0xCF (0 building, 1 vehicle, 2 location, 0xFF none) with
  +0xD0 / +0xD2, movement goal +0x4E / +0x50 / +0x52, current target +0x158, holding still +0x107,
  current speed +0x6E, wanted speed +0x102, heading +0x68, owner +0x12C (0 X-COM, 1 aliens),
  health +0x12E, city +0x174, going-down countdown +0x271.
- Prompted by OpenApoc play: after the ordered UFO was shot down the craft hovered, kept another
  UFO as its target, never turned, and was hit repeatedly from outside its firing arc.

## 1. When the ordered vehicle goes (`0x581D0`, `0x582C0`)

Two routines release every reference to a vehicle V. `0x582C0` only does that; `0x581D0` does the
same and then removes V from the map (`0x607A0`). For every vehicle W in the current city:

1. if W's current target (+0x158) is V, it becomes none (-1);
2. if W's standing order is "vehicle V" (+0xCF = 1, +0xD0 = V), it becomes a **location** order
   (+0xCF = 2) on W's **own movement goal** x and y (+0x4E, +0x50 copied to +0xD0, +0xD2). The
   height of W's goal (+0x52) is left as it is. While W was attacking, its goal was V's tile (the
   decision step and the threat re-plan set it from V each time, at V's height), so the new order
   points at the tile where V last was;
3. then, if W is X-COM's, the game is in the human city, and **no alien vehicle is left in the
   human city with health at or above its type's crash threshold** (`0x58390`, which always answers
   "some left" in the alien dimension), W is ordered **home** (`0x51250`: order "building" = its
   home base's building, mission type 1 dropped to 0; a road vehicle gets its route; in the alien
   dimension it would be the nearest gate instead). Otherwise W keeps the location order.

No message is posted by either routine or by `0x51250`. The player sees only the messages about V
itself (section 4).

When they run:

| Event | Where | Routine |
|---|---|---|
| V is hit and its health drops **below its crash threshold** for the first time (not on later hits while it is already down) | damage `0x57A80` at `0x57FD0`..`0x57FFF`: V's speed is zeroed and it is sent down (`0x409C0`), then the release | `0x582C0` |
| V's health reaches 0 from a hit (destroyed in the air) | `0x57A80` -> destroy `0x58040` | `0x581D0` |
| V, already under the crash threshold, finishes its fall on the ground: in the human city it becomes a crash (countdown +0x271 = 50 + `random(75)`, message 24.40); in the alien dimension it is destroyed | movement `0x39960` at `0x39E14`..`0x39F32` | `0x581D0` (crash) or `0x58040` -> `0x581D0` |
| V leaves through a dimension gate into the other city | arrival `0x3AC90` at `0x3AD40`..`0x3AE56` | `0x581D0` |
| V is removed for other reasons (a Space Liner reaching its spot, a road vehicle with no route, vehicles entering buildings use `0x607A0` directly) | `0x3B41E`, `0x3A0CB`, `0x5EB20` | `0x58040` / none |

So for an attack order the order ends at the moment the target **starts going down**, not when it
lands or is destroyed. A target that later crashes or is destroyed releases again, which finds
nothing left to change. Whether `0x58930` can pick the falling wreck again as a current target at
the next decision was not checked (open questions).

The order-1 rule of doc/vehicle-ai-spec.md section 5 ("when it is going down, its height plus its
fall") therefore only matters for an order that points at a vehicle already going down when the
order is given or read (`0x58EB0`, `0x38E10`, `0x3AC90`); the release above removes it at the start
of the fall. At an arrival on such an order, an X-COM craft calls `0xB3AE0` / `0xACB00` (not read,
see open questions).

## 2. A craft without a vehicle order

### 2.1 Location order reached (the usual case after section 1)

The craft flies on to the location (its goal is already there; `0x58EB0` does not re-plan when the
goal equals the order's x and y). On arrival (`0x3AC90`, `0x3B3C2`..`0x3B429`), for a vehicle with a
location order, mission type 0, no patrol, not the aliens', standing on the order's x and y: its
current speed becomes 0 and it is marked **holding still** (+0x107 = 1). The order stays a location
order.

While holding still, the movement routine skips the vehicle entirely (`0x399CB`): no steps, no
route planning, no threat check, no evasion. The speed control (`0x596A0`, `0x5990D`) also skips
it. Firing is not part of movement, so it should still fire at its target when a weapon bears (not
traced, see open questions).

When the decision step picks a target (`0x58CE7`), the hold is cleared. The next movement tick finds
the craft on its goal: a vehicle whose next tile is its own tile completes the "step" at once
(`0x39D86`..`0x39DAD`), arrival runs, sees the location order on the spot again and sets the hold
again (inferred from the code path, not watched). So in practice the craft stays put for as long as
its order is a location it is on.

### 2.2 No order at all (0xFF)

An X-COM craft is left with 0xFF only by creation, leaving a building, a gate crossing before its
new order, or the ammunition rule for other owners; section 1 never produces it. Each decision:

- target choice as usual (`0x58930`: Standard looks for hostiles within 15 tiles, and a hold is
  cleared when one is picked);
- movement goal: `0x58EB0` changes nothing (no chase for X-COM profiles, no order to follow); the
  goal stays wherever it last was;
- speed control `0x596A0` as usual (with a target the keep-distance speeds; without one 2/3 of top
  speed);
- on arrival with no order an X-COM vehicle does nothing more (`0x3B5F6`); an alien vehicle is given
  a new default-flight point as a location order; any other owner's vehicle is re-planned if its
  order is a building and otherwise removed (`0x3B62B`..`0x3B65A`; the branch at `0x3B5FD` that would
  give a location order on the spot is unreachable).

Once on its goal it never moves again until something changes the goal (a player order, retreat,
the gate rule).

### 2.3 Threats and evasion do not move a craft on its goal

When a step ends on the movement goal, the movement routine calls arrival and then skips route
planning **and** the threat check (`0x3A036`..`0x3A052` jump past both when the position equals the
goal). The threat re-plan `0x38E10` itself returns at once when the vehicle is on its goal
(`0x38F03`..`0x38F3C`), and evasion lives inside the route planners (`0x3C930`, `0x3F770`, via
`0x3F1B0`), which are not called. So being fired at never moves or turns a craft that is on its goal,
holding still or not. Only a craft that is still travelling to its goal keeps distance and evades.

### 2.4 Heading

A flying vehicle's heading (+0x68) is written only from the direction of a horizontal tile step
(`0x3A762`; vertical steps keep it), and reset to 0 by creation, the emergency teleport and gate
crossings. Road vehicles take their road segment's direction (`0x30D60`, `0x32B50`), the Overspawn
turns by its own routine (`0x41C00`). There is no rule that turns a stationary vehicle: **a craft
never changes heading without moving.**

## 3. Turning towards a target outside the firing arc

The firing-arc test (`0x5B900`; aliens exempt) compares the heading with the direction to the aim
point. Since the heading only follows movement (2.4), an X-COM craft ends up facing a target only by
flying towards it:

- with a **vehicle order** on that target: the movement goal is the target's tile; when it has
  weapons but none bears on the ordered vehicle, the flying planner skips keeping distance and keeps
  flying at it (`0x3D4F4`..`0x3D5B4`, `0x3DE60`, vehicle-ai-spec section 6), which turns it until a
  weapon bears;
- while travelling anywhere else, only incidentally (keep-distance points score -2 per eighth of a
  turn, which favours its current heading, not the target).

An idle Standard craft (location order reached, or no order) with a target outside its arcs never
turns towards it, in any condition found: no chase for X-COM profiles (+0x47 = 0 in profiles 0..3),
no movement on the goal, no turn rule. The OpenApoc behaviour observed (hovering, target kept, never
turning, hit from outside the arc) is what the original does too while other UFOs are still flying.
What differs is when the last flying UFO goes down: the original then sends the craft home at once
(section 1, step 3).

The craft still leaves when its health drops below its retreat threshold (Standard 25%): the
decision step orders it home with the "returning to base" report (vehicle-ai-spec section 8).

## 4. Messages

Nothing tells the player that the order has ended or that the craft is going home. The messages are
about the target: on each hit the damage bands "Vehicle lightly / moderately / heavily damaged: "
(24.12 / 24.11 / 24.10) for the hit vehicle, "Vehicle destroyed: " (24.39, with "destroyed by" and
the firer's name when known) when it is destroyed in the air, "UFO crash landed: " (24.40) when a
downed UFO reaches the ground in the human city. Going under the crash threshold posts no message
of its own (only the damage band of that hit).

## 5. Comparison with OpenApoc

OpenApoc (fork working tree 2026-12-26): `VehicleMission::isFinished` for `AttackVehicle`
(game/state/city/vehiclemission.cpp, around line 1412) ends the mission when the target is gone, off
the map, in another city, crashed / sliding / falling (unless `attackCrashed`), or at 0 health;
`Vehicle::popFinishedMissions` (vehicle.cpp) then leaves the craft with no mission ("going idle").
`VehicleAI::keepDistanceStep` and `nextStep` (vehicleai.cpp) do nothing without a mission;
`VehicleAI::chooseTarget` keeps choosing targets; the idle mover only drops carried vehicles and
adjusts altitude.

1. **When the order ends.** Original: when the target first drops under its crash threshold, is
   destroyed, crash-lands or leaves through a gate. OpenApoc: when the target is crashed, sliding or
   falling, gone, off the map or in another city, or at 0 health. Close; OpenApoc's falling and
   sliding states stand for "going down".
2. **What replaces it.** Original: a location order on the craft's movement goal (the target's last
   tile, at the goal's height). OpenApoc: no mission. The craft stops where it is instead of flying
   on to the spot where the target was.
3. **Going home.** Original: an X-COM craft in the human city is ordered home at once when no alien
   vehicle above its crash threshold is left in the human city. OpenApoc has no such rule: the craft
   stays idle in the city until the player orders it (or its retreat threshold is reached).
4. **Other attackers of the same target.** Original: any vehicle whose current target was V loses it
   at once (+0x158 = -1), not only those ordered at it. OpenApoc's `aiTarget` is re-chosen at the next
   decision; `canBeTargeted` keeps falling targets out. Not equivalent in practice: until that decision a craft kept firing at the falling UFO and could
   destroy it in the air before it landed (seen in `test_og_ufo_intercept` once craft flew home).
5. **Holding still and turning.** Same in both: an idle craft does not move or turn, does not keep
   distance or evade, and does not face a target outside its arc. OpenApoc's observed behaviour
   matches the original here; the original only gets out of it by rule 3 (no UFO left) or by
   retreat.
6. **Messages.** Same: no "order ended" or "returning" message in either for this case (the
   original's "returning to base" is only for retreat).
7. **Wreck order.** Original: an order that names a vehicle already going down follows its height
   plus its fall, and an X-COM craft arriving there calls `0xB3AE0` / `0xACB00`. OpenApoc keeps the
   mission only with `attackCrashed`; the comparison of the two was not done.

## 6. Open questions

1. `0xB3AE0` / `0xACB00`, called when an X-COM craft with a vehicle order arrives at a target that is
   going down (`0x3B541`..`0x3B575`), were not read (possibly the crash-site / recovery prompt).
2. Whether the player's order panel (`0x4B1B0`) can give a vehicle order on a vehicle that is already
   going down (which is what would make the "plus its fall" branch reachable) was not checked.
3. The location order keeps only x and y; the height the craft holds at is whatever its goal height
   was when the order was converted (normally the target's height from the last decision or
   re-plan). Not watched in a running game.
4. The flying planner's behaviour when called with the vehicle already on its goal was not traced,
   because the movement routine does not call it in that case (2.3); a goal change by the player is
   the only way out, as far as found.
5. Whether the target pick `0x58930` excludes vehicles going down or under their crash threshold,
   and whether weapon fire for a holding vehicle runs unchanged, were not traced.

## 7. Status in the fork (2026-12-26)

Done, following the original:

- Items 2 and 3: when an X-COM craft's attack order ends (`Vehicle::popFinishedMissions`,
  `VehicleAI::attackOrderEnded`), it goes home if it is in the human city and no alien vehicle
  there is at or above its crash threshold (`VehicleAI::aliensLeftInHumanCity`); otherwise it gets
  a location order on the tile where the target last was. Only X-COM craft so far: other owners'
  vehicles still go idle, since OpenApoc's organisation vehicles get their next orders elsewhere.
- Item 4: a vehicle that drops under its crash threshold stops being anyone's target at once
  (`VehicleAI::dropAsTarget`).
- Tests: `test_vehicle_ai` (`testAttackOrderEnd`), `test_city_dimension_gate`,
  `test_og_ufo_intercept`.

Item 5 is the original's behaviour and is kept: a craft that holds at the target's last tile while
other UFOs fly does not turn towards one outside its firing arc.
