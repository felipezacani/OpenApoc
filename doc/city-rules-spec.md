# City rules: behaviour of the original game

Reverse-engineered behaviour notes for the city outside the vehicle AI (which is in
[vehicle-ai-spec.md](vehicle-ai-spec.md)), written from reading the original's final (GOG) city
program, `UFO2P`. They contain no original code, decompiler output or disassembly; addresses are
given as evidence only. Written 2026-12-24 for milestone 2 of [vanilla-plan.md](vanilla-plan.md);
the gaps they close are in [vanilla-audit/city.md](vanilla-audit/city.md).

Units: the original's clock runs at 36 ticks a second, OpenApoc's at 144, so one original tick is
4 OpenApoc ticks. The original's `random(n)` returns 0 to n inclusive.

## 1. Fuel

**Burning.** Every 5 game minutes (`0x62780`, from the 5-minute step `0x4A9D0`) each X-COM craft
that is out in the city (not docked) and in the current city burns **its weight / 50** fuel
points from its first engine (`0x62D00` finds it; the divisor `[0xE7320]` is 50). The weight is
the type's plus every fitted item's (`0x772A0`). Moving, hovering or parked on the ground makes
no difference. Only X-COM craft burn fuel; nothing is spent on entering a building.

**The tank** of an engine holds its item capacity x 1000 points (filled at creation,
`0x5D9CC`). A Hawk with its standard fit weighs about 5,450 and burns 109 a step from 16,000:
about 12 hours aloft. A Phoenix Hovercar flies about 52 hours.

**Low and out of fuel.** After the burn:
- at 0 or less, the craft explodes (an explosion effect at it) and is lost, "Vehicle out of fuel"
  (24.30, message type 5). Nothing lands. The removal (`0x58040`) kills everyone aboard, with
  "Unit killed" (24.47) for each X-COM person (`0x58190` -> `0x7AED0`); every removal of a
  vehicle does this, not only this one;
- with one step (weight / 50) or less left, and a home base, the craft is ordered home; the
  "Vehicle low on fuel" message (24.29, type 8) is posted unless its order already was its home.

A docked X-COM craft with one step or less of fuel is not allowed to launch (`0x62DB0`), with the
same low fuel message.

**Refuelling** (`0x629E0`, the 5-minute step for a docked craft): at a building with an X-COM
base, an engine that is not full takes **one unit** of its ammunition item (Fusion Powerfuel or
Elerium) from the stores and gains up to 1000 points (`[0xE7324]`), never more than it is
missing. "Vehicle refuelled" (45.13, type 13) is posted when the tank becomes full. "Not enough
fuel to refuel vehicle" (45.14, type 14) is posted when the stores are empty, once per stay
(a flag in the craft), and when they run out before the tank is full. The original says nothing
in two corner cases (exactly one unit left that fills the tank, or a step with one unit left
that does not finish it); OpenApoc posts the obvious message there.

**Display.** The vehicle stats screen shows the fuel as a percentage of the tank (`0x62D40`).

**OpenApoc.** Engines hold their fuel in points (`VEquipment::getMaxAmmo`), stores count units;
part units go back to the stores rounded down when an engine is taken out, and fitting an
engine at a base fills it from whole units. Saves from before this rule held units; they are
multiplied by 1000 on load (`GameState::fuelInPoints`). The "crash when out of fuel" option
(`OpenApoc.NewFeature.CrashingOutOfFuel`) still decides between a crash and the original's
explosion. `Vehicle::die` reports each of the player's agents killed aboard, whatever removed the
craft.

## 2. Weapons with no ammunition item

Every vehicle equipment record (table `0x1296A4`, 24 bytes each) names its ammunition item at
+8, or -1 for none. The weapons with none are the two lasers that carry no capacity, the Light,
Medium and Heavy Disruptor Beams (capacity 450, 350, 100), the Plasma Defense Array (250) and one
ground weapon with no capacity. A weapon may fire when it has rounds left **or** has no
ammunition item (`0x59B70`); a shot takes a round only when there are rounds (`0x5A35F`). At
creation only items with an ammunition item get rounds (`0x5D9B2`-`0x5D9F0`), and the rearm step
(`0x5E690`) skips the rest. So those weapons never run dry, on UFOs and X-COM craft alike, and
their capacity is never used.

OpenApoc treats a weapon with `max_ammo` 0 as one that never runs dry, so the extractor gives
these weapons `max_ammo` 0. Saves made before the change keep the old rules data.

## 3. Losing a base

**When.** A base is lost (`0xB3DE0`):
- when its building counts as destroyed (section 4: human city, below 10% intact) after a
  projectile destroys one of its tiles (`0x55EE8`), after the Overspawn's step (`0x41580`), or
  when an alien craft firing at the building finds no solid part left (`0x5A5A0`); each posts
  "X-COM Base destroyed due to collapsing building." (24.36);
- when an attack on it finds no defenders (`0xACB00`, "X-COM base destroyed by hostile
  forces.", 24.44), or a base defence is lost (`0xB3FA0`).
Falling debris does not test the base itself; the next hit does. OpenApoc tests it whenever the
building loses a part (`Building::buildingPartChange`), which comes to the same.

**What happens** (`0xB3DE0`, helper `0xB3F60`):
1. The building goes to the Government; the base record is cleared, so its stores and its
   contained aliens are lost.
2. If no base is left the game is lost (`0x60BD0`). Otherwise:
   - research topics at the base are unassigned and keep their progress;
   - manufacturing orders at the base are cancelled, progress lost, nothing refunded;
   - every X-COM craft, then every X-COM person, whose home is the lost base gets a new home,
     handing out the remaining bases in turn (a round robin over the base slots).
3. **Nobody is killed and no tile is touched.** Craft and people inside stay where they are, in
   what is now a Government building, until the player moves them; nobody is ordered anywhere.

Not followed in the original: deliveries and transfers still on their way to the lost base.
OpenApoc keeps its own handling: purchases are refunded, transfers go to another base.

**People inside are still at risk.** Everyone inside a building stands on its road-terminal tile
and dies when that tile is destroyed, whatever the building's intact share
([hiring-and-ufo-recovery-spec.md](hiring-and-ufo-recovery-spec.md) B4); OpenApoc does the same
(`City::killPeopleAt`). Losing the base itself kills nobody. (OpenApoc once had this as the
option `CrewQuartersCollapseKills`, off by default, on the belief that the original kills nobody;
the option is gone.)

## 4. Investigate and Raid refused for a destroyed building

A building counts as **destroyed** when it is in the human city and below 10% intact: 10 x the
value of its general tiles still standing (levels 0-9 of its footprint) is below the total it
had at new game (`0x70B70`; the same measure as doc/first-infestation-spec.md 4). The building
screen's Investigate button (`0x714B6`) and Raid button (`0x717E1`) test it before anything else
and refuse with "Cannot investigate as building destroyed" (37.371) and "Cannot raid as building
destroyed" (37.372), each in a box with an OK button. Buildings in the alien dimension are never
refused this way.

OpenApoc: `Building::isDestroyed`; the building screen uses it for both buttons.

## 5. Score: "Damage to city"

When a projectile hits a tile (`0x54990`), in the human city, and the tile lies inside a
building's footprint, and the shooter is an X-COM or an alien craft, score category 6 ("Damage to
city") loses the hit tile's value (tile record +0xC, read before the damage is applied;
`0x56293`-`0x562AE`). It happens on **every** such hit, whether or not the tile was damaged or
destroyed. Hits by organisations, falling debris, tiles destroyed by collapse, and tiles outside
buildings (roads between them) score nothing.

OpenApoc: `Scenery::scoreHit`, from `Scenery::handleCollision`. Destroying a tile no longer
scores by itself.

## 6. The alien infiltration graph

Each organisation keeps 56 infiltration values (`0x13F4C8` + organisation x 0xE0): the current
value first, then one for each of the 55 days before; the list is shifted once a day (`0x6FDD0`).
The graph (`0x99DB0`) plots all 56, oldest on the left, 6 pixels a day, at y = 347 - 1.5 x
value, so the full scale is 0 to 200 (the infiltration cap) over 300 pixels, and the background's
middle line is 100. It is clipped to the rectangle (21, 51)-(357, 348) of the 640 x 480 screen.
The line is a smooth curve: a uniform cubic B-spline over the points (`0x46840`, the 1/6
(1, 4, 1) weights), each span drawn as 31 short lines, with the first and last points repeated
at the ends. Up to ten organisations are shown, chosen as before (the "top ten" button:
organisations with 0 < value < 200, highest first).

OpenApoc: `infiltrationscreen.cpp` draws the same, in a graphic placed at the clip rectangle;
`Organisation::updateDailyInfiltrationHistory` keeps the 55 past days (it kept every day, so
saves grew).

## 7. The Disruptor Multi-Bomb

The bomb (weapon record 15: speed 12, damage 98, range 500, lifetime 1600) names record 24 as
the weapon it splits into. It splits only when its lifetime runs out (UFO2P `0x54990`); a hit
before that is an ordinary hit. The split (`0x5C1B0`) makes nothing if the firing craft is gone.
Otherwise it walks the vehicle list in order and gives one fragment to each vehicle in the city
that the firer's owner is hostile to (relation -50 or less) and that is within the fragment's
range of the bomb (400 units, 12.5 tiles), until six are made; with fewer craft in reach there
are fewer fragments, and none when no craft is in reach. Each fragment starts at the bomb,
heading the bomb's way, and steers to its own target (a guided missile: record 24, speed 22,
damage 65, turn rate 28, range 400, lifetime 2400). No sound is played. OpenApoc made four
fragments of a hand-typed type (speed 12), in random directions, all after the bomb's own target,
with an added sound; the fragment type is now extracted from record 24 (the extractor read only
the first 24 records) and `City::handleProjectileHit` does the split as above, in OpenApoc's
vehicle list order.

## 8. Acceleration and top speed

**Values** (UFO2P `0x772A0`, whenever a craft's fit changes). For the human-built types, the
**first** engine in the craft's slots, and only it, gives the top speed (the engine's, + 4 when
the craft weighs under 350) and the acceleration (the engine's power / the craft's weight,
rounded down, then 1 to 10; the deceleration is the same). With no engine all three are 0. The
UFOs, the alien-tech craft and the Overspawn keep their type's values (top speed, acceleration
and deceleration from the type record; deceleration always equals acceleration in the data).
OpenApoc summed every engine and added the type's value to the acceleration without a cap.

**The ramp** (`0x39BEE`-`0x39CAD` for flyers and the Overspawn, `0x34220` for road vehicles).
The current speed moves towards the speed the vehicle's behaviour wants (vehicle-ai-spec.md 5) by
the acceleration every 2 game ticks (8 OpenApoc ticks), up or down, and never past it. It is 0
when a vehicle is made and when stasis stops it, and min(4, top speed) when it leaves a building.
No slowing near a destination. Heavy craft take longest: acceleration 1 from 4 to 20 takes 32
game ticks, under a game second, so the effect is small. OpenApoc moved at the wanted speed at
once; `Vehicle::updateSpeed` now ramps `currentSpeed` (saved), the movers use it, and at turbo
speed it is set at once.

**The speed scale.** The original moves a flyer through a tile step by 3 x speed a game tick
(2 x speed on a diagonal), and a step is one tile at 384 (`0x39960`, `0x39D4F`-`0x39DB8`); a road
vehicle by speed a tick against 128 for a straight road piece (`0x33CF0`, table `0xD6A04`). That
is speed / 128 tiles a game tick, 36 ticks a game second (clock `0x4AB30`): a Hawk (speed 14)
crosses the 100-tile map in about 25 game seconds. OpenApoc's movers moved speed / 8 tiles a game
second, 2.25 times slower straight on (2.12 on diagonals, 1.125 climbing), and a craft flew 2.25
times less far on a tank (fuel burns by time). Now each step lasts the original's 1536 / (3 x
speed) OpenApoc ticks, or 1536 / (2 x speed) on a diagonal, in the flying and road movers
(`cityVelocity` in vehicle.cpp, also the turbo tiles per tick). The Overspawn's walker keeps its
own rules.

**Projectiles** (`0x546D0`, once a frame like the craft mover). A projectile of speed S takes
S / 2 steps a game tick; each step moves one fine unit (32 a tile across, 16 a level) along the
longest axis of its direction, the other axes following on a line. Its age grows by 2 a straight
step, 3 a diagonal one, and 3 more when the step also changes height; it expires when the age
passes its lifetime, so a straight shot reaches lifetime / 2 fine units (weapon 0: speed 38,
lifetime 1600, 25 tiles in 1.2 game seconds). Beams and point defence follow the same rule. The
fire decision (`0x59FF8` and three similar sites) compares the weapon's range with the longest
axis of the offset to the target in fine units. OpenApoc moved S / 9 fine units an OpenApoc tick
along the straight direction (1.125 times slower straight, 1.59 on a diagonal), reached the whole
lifetime (twice as far) and measured the range straight. Now `Projectile::cityVelocity` and
`Projectile::cityAge` follow the original, guided projectiles keep their speed along the longest
axis after each turn, the aiming leads use the same speed, and the range test takes the longest
axis. With craft and projectiles both on the original's scale the ratio between them, and so the
hit geometry, is the original's.

**Guided turning** (`0x566B0`). A guided projectile re-steers once every 2 game ticks, moving
each of its two direction slopes (x/y, and horizontal/height) by up to its turn rate in slope
points towards the target (100 points = 45 degrees). A point is about 0.57 degrees near an axis
and 0.29 near a diagonal, 0.45 on average, so the turn is about 8.1 x rate degrees a game second.
OpenApoc turned 9 x rate; city projectiles now turn at the original's average,
`CITY_PROJECTILE_TURN_PER_TICK` (0.45 degrees a rate point every 8 OpenApoc ticks), still as a
smooth turn (the octant-and-slope stepping itself is not copied).

**Falling and going down.** The original has no falling vehicles: nothing moves a vehicle's
height by gravity (a road vehicle off its road and a craft out of fuel are destroyed; only
scenery falls). A craft below its crash constitution glides down as an ordinary flight
(`0x409C0` gives it a location order to the landing spot and ends its giving up): its own speed,
the usual acceleration and the usual tile steps, so OpenApoc's Crash mission, which uses the
normal mover, already moves at the original's rate. Fixed with it: a crashed craft of the Flying
type (the human-built flyers) was handed to OpenApoc's wreck-falling check instead of its Crash
mission and hung in the air, and only the aliens stopped giving up when going down. OpenApoc's
physical fall stays only on its own paths (the Crashing options, sliding wrecks, dropped carried
vehicles), none of which the original has.

## 9. Going down and wrecks

**Going down** (UFO2P `0x57A80`, at `0x57FC6`). When a hit leaves a vehicle's health **below**
its type's crash constitution (strictly below; at it the craft still flies and can be targeted),
the vehicle, whatever its type or owner, gets a wanted altitude of 0 and is sent to a landing
spot (`0x409C0`): the first column, on a square spiral out from it up to the edge of the map,
where its footprint fits on open ground or a roof (a General tile, not a road, not a landing pad;
`0x40860`) and no other vehicle stands (`0x40D20`). It keeps its speed, does not fire and is not
chosen as a target. On the way it lands wherever its footprint first fits (`0x39E06`). In the
alien dimension it then explodes and is gone; in the human city it becomes a wreck, with a smoke
effect and "UFO crash landed: name" (24.40, for every type, the text says UFO). Nobody aboard is
hurt and no scenery is damaged on the way down. In the original's data only the ten UFO types
have a crash constitution (15 to 350), so in practice only UFOs go down; every other vehicle is
simply destroyed at 0.

OpenApoc used `<=` and sent every non-UFO into a physics fall that ploughs through buildings;
`Vehicle::crash` now gives every flying type the glide (the Crash mission) and the wreck timer,
and the landing search covers the whole map instead of 10 tiles. Ground vehicles stop where they
are.

**Checked end to end** (2026-12-25, `tests/test_og_ufo_intercept.cpp`). A new game, stepped 6
ticks an update as the city screen steps at its fastest normal speed: a Phoenix Hovercar ordered
to attack an Alien Scout, and the Valkyrie ordered to attack an Alien Probe, each damage the UFO,
bring it down, see it land as a wreck with "UFO crash landed", and the Valkyrie with soldiers
aboard then starts the recovery. Nothing in the chain was broken. The end-to-end harness never
downed a UFO for other reasons: its only interceptors were the two Phoenix Hovercars; it stepped
the city 288 ticks (2 seconds) an update whenever it was not in turbo, while the city screen
steps 1 to 6; its UFOs came in escorted groups that destroyed a lone hovercar; and a damaged UFO
above its crash constitution flew off through a dimension gate and came back repaired. A Valkyrie
against an Alien Transporter took it from 400 to 193 (crash constitution 150) before retreating
home at 8 health. In 2 of 40 seeded fights the UFO was destroyed while gliding down, by a stray
hit from the fight going on around it. The original does the same: the projectile's vehicle scan
(around `0x55651`-`0x557FA`) tests only the vehicle's height span and shape, and the hit routine
`0x57A80` has no going-down check, so a vehicle going down can still be hit and destroyed.

**Wrecks** (`0x39E84`, `0x39A41`-`0x39B84`). A wreck's timer is 50 + random(75) steps of 500
original ticks (a step counter that falls by one every 2 game ticks, at every game speed), so it
lasts 11.6 to 28.9 game minutes, the same for every type; then it explodes and is removed, and
anyone still aboard dies with it (section 1). OpenApoc's guessed per-type table (10 minutes to 4
hours) is replaced. Not copied: at the ultra speed the original's time skip takes 9 steps a
minute off wrecks, about twice the normal rate.

## 10. People and taxis

**Walking first** (UFO2P `0x32DD0`, `0x30540`). **Correction (2026-12-26):** a recruit is the
exception. The hire calls the taxi at once when Transtellar is not hostile, and walking is only
the fallback ([hiring-and-ufo-recovery-spec.md](hiring-and-ufo-recovery-spec.md) A1). Everyone, X-COM soldiers and staff and
organisation people alike, walks through the people tubes. A person in a building looks for a
route first; only with a route does it leave. With none, or when a tube ahead is gone, it calls a
taxi from the building it is in (a person stopped in the tubes first goes back into a building).

**The taxi** (`0x7A890`). Refused when Transtellar is hostile to the person's organisation or
that organisation is hostile to Transtellar (relation -50 or less, either way). Refused, an X-COM
person gets "Unable to reach destination due to damaged people tube network and / or poor
diplomatic relations with Transtellar." and stays where it is (it stops trying); others just stay.
Otherwise Transtellar makes a taxi at the building for that person alone: an Airtaxi for rank 6
(an organisation's leader or an X-COM Commander), an Autotaxi for everyone else. An Autotaxi needs
a road route to the destination and an Airtaxi a landing pad; without one, the person tries again
later. The taxi takes the person to the destination; there is no waiting time limit. A destroyed
taxi kills the people aboard ("Unit killed" for X-COM people, section 1).

**In OpenApoc.** `AgentMission::start` now finds the route before leaving the building and asks
for a taxi when there is none (`AgentMission::requestTaxi`, with the two-way Transtellar test);
`AgentMission::callTaxi`, each second from `Agent::updateEachSecond`, makes the taxi and puts the
agent aboard. Staff no longer go straight to a taxi, hired and transferred agents walk too, and
`Building::updateCargo` no longer sends ferries for agents. A staff member refused a taxi with no
tube home is no longer sent home every second. The closest-building fallback in the tubes now
takes the closest building. Soldiers waiting for a taxi at once instead of walking is an extra:
`OpenApoc.NewFeature.AllowSoldierTaxiUse`, off by default.

**Top speed** (UFO2P `0x50AE0`, `0x11520`). The sixth time button, in the human city only, leaps
the clock to the next 5-minute mark each frame (OpenApoc's turbo, Speed5). Each leap puts every
person who is not aboard a vehicle and is not at its destination straight into it, walkers and
people stuck in the tubes alike, with the investigation arrival check. OpenApoc now does the same
at the start of `GameState::updateTurbo` for agents whose front mission is going to a building,
investigating one or waiting for a taxi; the normal mission finish then runs. (The original also
moves vehicles straight in during a leap, see below.)

**Vehicles at the top speed** (`0x11520`, `0x4D9B0`, arrival `0x5EB20`). Each leap also puts
every vehicle of the human city that is out and on its way to a building (any owner, any order
aimed at a building: going home, taxis, ferries, deliveries, the player's orders) straight into
it: a road vehicle always, even with no road route; a flyer when the building has a standing pad
tile (occupied or not), otherwise it stays out until a later leap. The arrival is the normal one
(unloading, base arrival). OpenApoc now does this at the start of `GameState::updateTurbo` for
vehicles whose next order, behind only the steps it is made of (taking off, flying, landing,
waiting), is going to or investigating a building; the order then finishes as usual. Not copied
from the same routine: flyers with a location order or an X-COM craft heading for a wreck are
also put on their goal, and wreck timers are cut (left to OpenApoc's simulated leap).

**Dead ends in the tubes** (`0x32DD0`). The first dead end turns the person round to look for the
next building on its route; OpenApoc re-plans from where the agent stands, which finds a way on
whenever one exists. At the second, the person enters the first building (in list order) whose
footprint holds its tile and calls a taxi from there, or, if it is in that building's destination,
stops there; outside every footprint it stays where it is until the top speed brings it in.
OpenApoc now does the same (`AgentMission::stuck`, saved) instead of entering the closest building.
Deliberate difference: an agent entering its destination this way finishes its mission normally
(an investigation starts), where the original skips the arrival check on this path.

**Route search** (`0x30540`). An exhaustive depth-first search over the building graph, at most 10
links deep, with no step limit; while no complete route is known, a route of 9 links ending
nearest the destination is kept and followed, and the person searches again at its end. OpenApoc's
tile search had a 2000-step limit, and in the human city about one pair of buildings in ten is
beyond it (47 of 469 sampled pairs, all of them joined by tubes), so those agents took a taxi
where the original walks. The limit is now the map's tile count, so a route is found exactly when
the tubes join the two buildings. Not copied (an original bug): a person whose destination is cut
off from a large part of the network walks partial routes for ever and never calls a taxi;
OpenApoc's agent calls the taxi. The original picks the route with the fewest link lengths plus 4
a link; OpenApoc's search the shortest in tiles; between two nearly equal routes the tube taken
may differ.

## 11. Dimension gates

**Where the gates are** (UFO2P `0x6EB10` at the new game, `0x70790` at each incursion; the
original's map is 100 x 100 x 10, OpenApoc's tiles are its + 20 in x and y and + 1 in z). A gate
needs the 3 x 3 x 3 box around it free of scenery; cells outside the map count as free.
- New game: each of the three human-city gates is drawn at x, y = random(99), level 2 +
  random(6), and drawn again (no limit) until x and y are at most 97, the level at most 7 and the
  box is free. So gates start anywhere on the map, evenly.
- At each incursion every gate tries up to 5 times a spot within 2 x week + 15 tiles of where it
  was (x and y each old - (2w + 15) + random(4w + 30), each drawn again until it is no more than
  10 tiles outside the map) at level 2 + random(6); the first free spot is taken, else the gate
  stays. The spread grows by 2 tiles a week.
OpenApoc drew the first gates around the centre (a normal distribution), clamped moved gates to
the map's edge, weighted the levels to the top and used a larger clearance test with 1000 tries.

**A craft that cannot pass** (UFO2P `0x3AC90`, test at `0x3AD45`). A craft tries to pass when it
stands on a gate cell of the shown city: an X-COM craft with a move order, or an alien craft that
is giving up. Whether it may pass is the type's rule (section 12). If it may not, nothing happens:
no crash, no damage, no message and no move; its order is done and it waits on the gate. OpenApoc
moved it to a random point within 2 tiles; now it stays. Crashing on the gate stays an OpenApoc
option (`OpenApoc.NewFeature.CrashingDimensionGate`).

**Where a craft goes after a gate** (`0x6EEF0`, for each X-COM craft arriving in the city now
shown; only X-COM craft travel between the cities as vehicles). It comes out of a gate with no
order, then:
- in the human city, it is sent home (`0x51250`; OpenApoc already did this);
- in the alien dimension, it is ordered to the first alien building, in the map's building order
  (Sleeping Chamber, Food Chamber, Farm, Maintenance, Incubator, Control, Spawning, Organic
  Factory, Megapod, Gate Generator), whose access topic is researched and which has not been won
  (`0x4A1E0`: its unlock topic not yet complete; the Gate Generator has none). The research chain
  opens them one at a time, so this is the building to raid next. If there is none, it moves to
  a random point up to 5 tiles from the gate (x and y each - 5 + random(10)).
OpenApoc only moved it up to 2 tiles in the alien dimension (#761).

**The alien fleet between visits** (#1317). The original keeps a count of UFOs per type for each
city (`0x143A6C`); a UFO that goes through a gate is added to the destination's count, one
destroyed is taken off. When the view leaves the alien dimension, every alien craft there is
deleted without a trace (`0x70710`); when it is entered again (`0x6E080`), as many are made as the
counts say (`0x6DE50`): new craft at full health, shield and ammunition, with the organisation
fighters' behaviour (hunt hostiles within 15 tiles, then return), each at a random spot
(x, y = random(99), z = 1 + random(8) in the original's coordinates) whose cells hold no scenery
and no craft (`0x60140`). So every visit meets the whole fleet, undamaged, in new places.
OpenApoc keeps the alien fleet as persistent craft (the counts behave the same), so
`GameState::remakeAlienFleet`, run when the alien dimension is shown, restores each one in place
of making it again: full strength, orders and targets cleared, the fighters' profile, a new
random free spot.

## 12. Deliberate differences: the shield and the Dimension Shifter

Decided (vanilla-plan.md decision 1): the fork does not copy these two original bugs. They are
listed here so they can be raised with others.

- **A hit that breaks the shield** (UFO2P `0x57A80`). The hit is half the weapon's damage plus a
  random 0 to the full damage. A shield larger than the hit takes it all. Otherwise the original
  sets the shield to 0 *before* subtracting it, so the whole hit goes on to armour and health, and
  every shield generator is removed from the craft. OpenApoc subtracts the shield first, so only
  the excess goes on (the generators are removed the same way). With a 200 shield and a 250 hit,
  the original does 250 (minus armour), OpenApoc 50.
- **Who passes a dimension gate** (`0x3AC90`, test `0x60BA0`: the type's built-in speed, type
  record +0x1A, is not zero). That is the UFO types 0-9, the Dimension Probe, Biotrans, Explorer,
  Retaliator, Annihilator and the Overspawn; OpenApoc's extracted `canEnterDimensionGate` is set
  for exactly these 16 types. The routine that would read a fitted Dimension Shifter (`0x5EA90`)
  is never called, so in the original the item does nothing. OpenApoc's
  `Vehicle::hasDimensionShifter` also lets any craft fitted with one through, which the fork keeps.

## 13. OpenApoc extras in the city (options, off by default)

These are OpenApoc features the original does not have. They stay in the code as options, off
by default (decision 2 of [vanilla-plan.md](vanilla-plan.md)); [openapoc-extras.md](openapoc-extras.md)
lists them with the questions to ask about them.

- **Nightly repair** (`OpenApoc.NewFeature.NightlySceneryRepair`). The original never repairs city
  scenery: the map is loaded once with no pristine copy, the only tile writers in play destroy
  tiles, and no periodic step restores them (vanilla-audit/city.md B1); the Construction Vehicle
  is only traffic. With the option on, OpenApoc's `City::repairScenery` runs every night: damaged
  tiles are restored at their value from the owner's funds, and destroyed ones are rebuilt by
  construction vehicles.
- **Towing wrecks** (`OpenApoc.NewFeature.RescueWreckTowing`). OpenApoc lets rescue-capable craft
  (Hawk, Valkyrie, Rescue Transport, Construction Vehicle, the alien-tech craft) pick up a crashed
  non-alien vehicle and carry it to its home building. Nothing like it was found in the original
  (vanilla-audit/city.md B17); a crashed craft there stays a wreck until its timer ends
  (section 9). With the option off, only crashed UFOs can be recovered (by a battle).
- **Weapon on/off switches** (`OpenApoc.NewFeature.VehicleWeaponToggle`). OpenApoc's vehicle panel
  lets the player switch each weapon of a craft off. The original's per-weapon switch is always
  on: nothing in the program turns it off (vehicle-ai-spec.md 2, vanilla-audit/city.md A2.8).
  With the option off the switches are hidden and ignored.

## 14. Small rules

- **Tile damage** (UFO2P `0x5B840`, called once per projectile that hits a tile). The damage is
  half the weapon's damage plus a random 0 to the full damage (OpenApoc's 50-150%). The tile is
  destroyed when that reaches its constitution; a constitution of 255 never breaks. OpenApoc
  destroyed it only above the constitution and did not know 255. The routine has no landing-pad
  test: the human city's pad tiles have constitution 30 and can be destroyed in the original.
  OpenApoc kept pads immune; now they break like any tile. The original looks for a standing pad
  tile whenever a craft is to land or a vehicle is made for a building (`0x4CDB0` scans the
  building's area for a tile whose type is a pad), so a building whose pads are all gone takes no
  flyers. OpenApoc's landing code already skipped destroyed pads; the vehicle AI's choice of a
  home building for flyers and the Airtaxi call now ask `Building::hasIntactLandingPad` too.
- **Which pad** (UFO2P `0x4CDB0`; `0x4D390` is the same scan ignoring one vehicle, `0x4CD70` the
  variant for a vehicle leaving the building). Every cell of the building's rectangle, levels 0-9,
  in z, x, y order, whose tile is a pad; a pad is taken when a vehicle in use, in the city and not
  parked, stands in the cell above it (when leaving, also when the pad cell is inside a vehicle's
  box). The nearest free pad wins by the sight measure of `0x38A50` (h = 2 max + min of the x and
  y differences, v = 2 dz, max(h, v) + min(h, v) / 2), the first in scan order on a tie, and the
  craft goes to the cell above it. With every pad taken nothing is found; a building with no pad
  at all is approached on an "onto" tile of the ring around its rectangle. The choice is made again
  at each decision of a standing order (`0x58EB0`). **Nothing checks the cell above the pad**, but
  the flying planner (`0x3C930`) refuses every cell with a tile in it, so a craft that picks a pad
  with something built over it can never reach it and hovers beside it, choosing it again each
  time: **original bug, not copied**. The CD's cities have 5 such pads (difficulty 1: three at
  Recyclotorium One; 2: one at Hydrozone One; 4: one at Nirvana Mansions), each in a building that
  also has open pads; the top-speed leap hides it at top speed. OpenApoc's
  `VehicleMission::start` now skips a pad whose cell above is blocked by scenery
  (`VehicleTargetHelper::isReachableTarget`, upstream PR #1801, for upstream issue #1800); a pad
  whose cover is destroyed is usable again. Not changed: OpenApoc measures straight-line distance,
  calls a pad taken when a vehicle is in the pad's own tile, goes to a taken pad when all are taken,
  and flies near a building with no pads. Test: `test_og_covered_landing_pad`.
- **Building workforce** (UFO2P `0x14FC0`, new game only). Each building's maximum workforce is
  workers per tile x building tiles / 2; 70% of it is staffed and 30% joins the city's unemployed.
  The maximum is never lowered afterwards: the only other writers are the debug editor and the
  steps that zero a building X-COM takes over (`0x1574F`, `0x66B56`, `0x9483C`). A damaged
  building keeps its staff and income. OpenApoc recounted the intact tiles every day and sacked
  the excess; that daily step is gone.
- **Altitude levels** (`0x51F70`-`0x51FA0`, table `0xE7238`). The four buttons set a flyer's wanted
  level to 2, 5, 8 or 11 (11 is above the 10-level map, so the planner treats it as empty), and a
  new vehicle gets 5 (`0x5D446`). OpenApoc's city levels are the original's + 1
  (`extract_city_map.cpp`, `z + 1`), so these are OpenApoc's 3, 6, 9, 12 and the default 6
  (`Vehicle::Altitude`): the same. No change.
- **A road vehicle off the road** (UFO2P `0x33CF0` -> `0x34B90`, every tick). Every road vehicle
  of any owner that is out in the shown city and not held is destroyed when the tile at its own
  position is not a road tile (an empty tile counts too): "Vehicle destroyed" (24.39), everyone
  aboard killed, an explosion. Nothing falls. Most road tiles become nothing or a non-road tile
  when destroyed (78 of 85 in `CITYMAP.DAT`), so destroying a road under a car destroys it.
  OpenApoc only noticed a tile with no scenery left (and also needed the goal tiles empty); the
  fall instead of the explosion stays an option (`OpenApoc.NewFeature.CrashingGroundVehicles`)
  for that case. Checked in a 20-minute run of the new-game traffic: no road vehicle was ever on a
  non-road tile, so no car is lost without a cause.
- **Vehicle numbers and names** (#1404; UFO2P `0x5D210`). Every vehicle made takes the next
  number of one serial shared by all owners (`0xD4D3E`, from 0). An X-COM craft is numbered by its
  own per-type counter instead (`0x13F440` + type x 4, counted up first, so the first Hawk is
  "Hawk Air Warrior 1"), but still uses up a serial; every other owner's vehicle is numbered by the
  serial. The name is the base, a space and the number, written once when the vehicle is made.
  The base is the type name, except for an alien UFO of a type whose "UFO type N" research is not
  complete at that moment: "UFO" (37.398), so it stays "UFO 12" after the type is researched (the
  Overspawn's base is "Overspawn", its type name). OpenApoc numbered every owner's vehicles by one
  counter per type, so a new X-COM craft could be "Valkyrie Interceptor 91", and showed an
  unresearched UFO as "UFO" with no number; `Vehicle::newName` and `GameState::vehicleSerial` (saved)
  now do as the original, and the city view shows the stored name.

## 15. Road traffic

**The original** (UFO2P `0x33CF0`, every tick for every road vehicle). A road vehicle drives
along a *track* through each road tile, from the edge it came in by to the edge it leaves by. The
track number (record `+0x62`) is the side it came in by + 4 x the side it leaves by (sides 0 to 3:
-y, +x, +y, -x), + 16 or 32 on a slope. The track table (`0xD6A04`, 8 bytes a track) gives each
track's length, in the units the progress (`+0x64`) counts in, divided by 4: straight 32, a right
turn 19, a left turn 34, turning back 54. It also gives the track's speed limit (2 or 3 on turns,
none straight on) and its list of points. The short turns are the right turns, so traffic keeps
to the right: the two directions of a road are different tracks and never meet. Record fields
used below: `+0x66` the side it leaves its tile by, `+0x6E` the speed, `+0x100` the top speed,
`+0x102` the wanted speed, `+0x104` "held by traffic". `+0xEC`-`+0xF0` is the tile beyond the exit
edge (a level up or down on slopes), and `+0xF8` / `+0xFA` the track and exit side it will take
there (`0x30BD0`).

The traffic checks run when a vehicle starts a new track. While it is held, or slower than 3,
they run every tick (`0x31FD0`). Each one looks at the other road vehicles out in the same city:
- **Ahead in the same tile** (`0x32000`). A vehicle in the same tile, leaving it by the same side
  and further along its track (on a tie, the later record): the wanted speed becomes 0 and the
  vehicle is held. It then slows to a stop by its deceleration. A comparison in the routine was
  compiled to always pass, so a creep speed set a few instructions earlier is always overwritten.
- **In the next tile** (`0x32190`). A vehicle in the tile beyond the exit edge, leaving it by the
  side this one will: the wanted speed becomes at most that vehicle's speed and its wanted speed.
  If that is 0, the tile is not a junction and the vehicle ahead is on a straight track more than
  18/32 of a tile ahead, the vehicle creeps up at 2 instead. Either way it is held.
- **At junctions** (`0x32190` and `0x324B0`, junction tiles only). A conflict table (`0xE6A30`,
  16 x 16 tracks) says which tracks cross. A vehicle in the next tile on a crossing track, or one
  about to enter the same tile on a crossing track, holds this one to at most 2 (0 when that one
  is stopped). Who gives way to whom depends on speed and progress.
- **Stop at the end** (`0x326A0`). Slower than 3, within 2 of its track's end and with the next
  tile blocked: the speed and the wanted speed become 0 at once.
- **Going again** (`0x32700`). When not held, the wanted speed is the next track's limit, or the
  top speed. When held and stopped, with nothing ahead in its tile and not at its track's end, it
  tries 2, and the next tile is checked again.

**No route** (`0x30A10`, checked 2026-12-28 in the GOG build). When the route search finds no way to
the goal, the vehicle is only marked as having no route (`+0x273`) and keeps its order: it does not
crash and is not removed. At the top speed it is put into its building all the same (section 14). OpenApoc
marked a road vehicle that gave up on its route as crashed, with smoke, for instance when the
road was destroyed on both sides of it. Since 2026-12-28 it stops where it is
(`VehicleMission::setPathTo`). Unlike in the original, the order ends when it gives up.

**OpenApoc** had none of this, so road vehicles drove through one another. It moves a road
vehicle from tile centre to tile centre along one line down the middle of the road. Now
`Vehicle::updateTraffic` applies the same-tile and next-tile rules, the creep and the stop, every
update before the speed ramp (`updateSpeed`, section 8):
- A vehicle's place is the tile it is in and the side it leaves that tile by. The exit side is
  the way to its goal tile, or, on the way in to its tile's centre, the way to the route's next
  tile. Its progress is how far through the tile it is, 0 to 1. The next tile and the side it
  will leave that one by come from the mission's planned route.
- A vehicle ahead in the same tile, leaving it the same way, sets the most speed allowed
  (`trafficSpeedCap`) to 0. The ramp slows the vehicle down and the mover stops it at 0.
- Vehicles in the next tile, leaving it the way this one will, cap the speed at their own speed,
  wanted speed and cap. When the cap is 0, the creep rule gives 2 (no junction, the vehicle ahead
  going straight, more than 18/32 of a tile ahead). OpenApoc does not keep the side a vehicle
  came into its tile by, so one on its way out of its tile counts as going straight.
- A cap of 0 from the next tile makes the vehicle wait at the edge of its own tile
  (`trafficStopAtEdge`). The mover stops it there at any speed, where the original stops it only
  below speed 3 and a faster car can run on into the occupied tile.
- Only road vehicles on their way somewhere count. One standing with no goal is skipped, so
  nothing waits for ever behind a parked car. Nothing applies at top speed, whose turbo leap
  moves many tiles at once (section 10).

Not copied yet, because OpenApoc has no tracks: the lanes (vehicles going opposite ways still pass
through each other in the middle of the road), the junction conflict table and the give-way
order, the turn speed limits, and the turning-back track. All of them need the original's track
geometry. Test: `test_og_road_traffic`.
