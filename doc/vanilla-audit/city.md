# Vanilla gap audit: the city world and city vehicles, outside their AI (UFO2P_GOG vs fork master 400d4878)

The vehicle AI itself is in `doc/vehicle-ai-spec.md` and is not redone here. The audit was done in
three parts; each part below has its own full feature table (feature | status | impact | effort |
confidence), the gaps with addresses and file:line, and its open questions.

## Gaps ranked by impact (all parts)

| # | Gap | Status | Impact | Effort | Confidence | Part |
|---|---|---|---|---|---|---|
| 1 | Fuel burns 10-40x too fast: original burns weight / 50 per 5 minutes from capacity x 1000 (`0x62780`); OpenApoc one unit per ~278 s whatever the weight | wrong | high | S | high | A 2.1 |
| 2 | Every owner burns fuel in OpenApoc (organisation and civilian craft die after ~40-55 min); original: X-COM only | wrong | high | S | medium-high | A 2.2 |
| 3 | Scenery is never repaired in the original; OpenApoc repairs nightly with construction vehicles and charges owners | wrong (extra) | high | S | medium (negative result) | B1 |
| 4 | Base lost as soon as its building drops below 10% intact (`0x55EE8`, `0x70B70`); OpenApoc only when no part is left. Documented as matching, still wrong | wrong | high | S | high | B2 |
| 5 | Beam weapons without an ammo item (Disruptor Beams, Plasma Defense Array) never run dry in the original; OpenApoc gives them rounds, UFOs run out | wrong | medium-high | S | high | A 2.4 |
| 6 | Alien infiltration graph scaled 0..100 (original 0..200): the upper half, where takeovers happen, is clipped flat; 42 days instead of 56, straight lines | wrong | medium | S | high | C5-C6 |
| 7 | Agent travel: original walks everyone through tubes first, falls back to an on-demand Transtellar Autotaxi (Airtaxi only for leaders); OpenApoc makes non-soldiers wait for an Airtaxi, soldiers never fall back, message raised whatever the Transtellar relation | partial / wrong | medium | M | medium | C1-C3 |
| 8 | Investigate / Raid refused below 10% intact, with two texts; OpenApoc only when no part left, raid text for both | wrong | medium | S | high | B3 |
| 9 | Buying a base building: price +0xBA x 2000, refusals 24.3/24.4/24.5/24.37 by for-sale flag, 16-base cap, funds, 10% intact; OpenApoc own price, Government-only, no refusals | wrong | medium | M | high | B4 |
| 10 | No acceleration/deceleration (power/weight clamped 1..10) in OpenApoc movement | missing | medium | M | high | A 2.5 |
| 11 | Broken shield lets the whole hit through in the original (likely bug); OpenApoc absorbs first | wrong (decision) | medium | S | high | A 2.6 |
| 12 | Dimension Shifter does nothing in the original (gate passage is by alien-tech type); OpenApoc lets any shifter-fitted craft through | wrong | medium | S | medium-high | A 2.7 |
| 13 | Score "Damage to city": original subtracts tile value on every X-COM/alien hit on a building tile; OpenApoc per destroyed tile, any cause, roads too | wrong | medium | S | medium | B5 |
| 14 | Non-UFO craft below crash threshold fly to the nearest ground and land harmlessly in the original; OpenApoc makes them fall and plough | wrong | medium | M | medium | B6 |
| 15 | Wreck lifetime 50 + random(75) x 500 ticks (~12-29 min) for all types; OpenApoc guessed per-type table up to hours | wrong | medium | S | medium | B7 |
| 16 | Lost base: original only hands the building to the Government; OpenApoc kills everyone and collapses it | wrong | medium | S | medium | B8 |
| 17 | Collapse model (damaged forms until one carries the weight, block falls, rubble tiles 0xD4-0xD7) vs OpenApoc's support simulation | wrong | low-medium | L | medium | B9 |
| 18 | Building maximum workforce fixed at new game in the original; OpenApoc recomputes daily from intact tiles | wrong | low-medium | S | medium | C12 |
| 19 | Fuel details: refuel one unit per 5 min (OpenApoc instant), parked ground vehicles burn fuel, threshold and message wording | wrong | low | S | medium | A 2.3 |
| 20 | Gate movement clamped (not redrawn), height distribution; initial gates centred instead of uniform | partial | low | S | high / medium | C10-C11 |
| 21 | Tile destroyed at damage >= constitution (OpenApoc >), one damaged step | wrong | low | S | medium | B12 |
| 22 | Altitude levels 2/5/8/11 vs 3/6/9/12 (base level not compared) | unclear | low | S | low | A 2.8 |
| 23 | OpenApoc extras: weapon on/off toggle, rescue craft towing crashed non-UFO craft, city teleporters and soldier taxis (options) | extra | low | - | medium / low | A 2.8, B |

Matching (details in the parts): top speed rule, no-engine refusal, shield capacity and recharge,
instant rearm, module capacities, vehicle hit damage (50-150%, shield first, armour by side), no
blast damage in the city, shot-down scores, unmanned Probe/Scout recovery, road vehicle dying on a
destroyed road, investigate-building prompt, infiltration top-ten choice, day/night palette cycle.
Equipment malfunction and missile jamming match only in effect, through likely original bugs.

Documentation error found: `doc/game-sequence-spec.md` line 169 says the fuel step burns engine
power / divisor; it is weight / 50 (part A 2.1).


## City audit, part A: vehicle equipment and its stats in use (outside the AI)

Original = `UFO2P_GOG.elf` (GOG build); addresses are GOG. OpenApoc = fork master (2026-12-24).

### 1. Feature table

| Feature | OpenApoc status | Impact | Effort | Confidence |
|---|---|---|---|---|
| Fuel consumption rate (weight / 50 points every 5 min, capacity x 1000 points) | wrong | high | S | high |
| Fuel used by X-COM craft only | wrong (all owners burn fuel, never refuelled) | high | S | medium-high |
| Fuel burnt while parked out in the city / hovering | wrong (ground vehicles idle burn nothing) | low | S | high |
| Fuel spent on entering the home building | wrong (OpenApoc only, one unit each time) | low | S | high |
| Out of fuel: craft lost, explosion, agents aboard killed | correct (default option off); not re-checked for passengers | - | - | medium |
| Low fuel threshold (one step left; at launch refused) | partial (one OpenApoc unit = 1/8..1/18 of the tank, not one 5-minute step) | medium (follows from the rate gap) | S | high |
| Refuel at base: 1 store unit (1000 points) per 5 min, messages 45.13 / 45.14 | wrong (instant full refuel) | low | S | high |
| Rearm at base from stores, instant, messages 45.11 / 45.12 | correct (small message differences) | low | S | high |
| Weapons with no ammunition item (disruptor beams, Plasma Defense Array) never run out | wrong (they have 450/350/100/250 rounds and stop; UFOs never get them back) | medium-high | S | high |
| Weapons with ammunition: rounds per item, use one per shot, "Weapon out of ammo" | correct | - | - | high |
| Reload (fire delay / 2 + random) | correct (fixed earlier, vequipment.cpp:71-80) | - | - | high |
| Top speed: first engine's top speed, +4 under weight 350; alien-tech types use the type's speed | correct | - | - | high |
| Acceleration / deceleration = power / weight, 1..10, used to ramp the current speed | wrong (no ramp in movement; stat shown uncapped and type value added) | medium | M | high |
| No engine: launch refused with 24.35; alien-tech types need none | correct | - | - | high |
| Shield capacity = sum of generators; recharge 1 / generator / second | correct | - | - | high |
| Shield broken: generators destroyed | correct | - | - | high |
| Shield broken: damage passing through | wrong (OpenApoc subtracts the shield; original passes the full hit) | medium | S | high |
| Armour by hit side (6 values), damage D/2 + random(D) | correct; side choice **Fixed** 2026-12-24 (hit voxel, extracted-data-spec.md section 8) | - | - | medium |
| Equipment damage per slot ("Malfunctioning", destroyed on docking) | correct in effect (dead in the original: nothing raises it) | - | - | medium |
| Weapon on/off toggle in the city view | extra in OpenApoc (original flag always on) | low | - | high |
| Missile Evasion Matrix / cloak jamming | correct in effect (original's test only counts docked vehicles, so no effect; OpenApoc has no effect) | low | - | medium |
| Dimension Shifter lets a human craft use gates | wrong (OpenApoc allows it; original ignores the item, gates need an alien-tech type) | medium | S | medium-high |
| Teleporter as a player order | correct (none in the original; OpenApoc's is an opt-in option) | - | - | high |
| Cargo / passenger / bio capacities (50 / 4 / 20 per module) | correct (data) | - | - | high |
| "Passenger module cannot be removed" rule | correct | - | - | high |
| Use of cargo / bio space (deliveries, aliens kept on board) | not checked | - | - | - |
| Altitude buttons (4 levels) | partial (levels 2/5/8/11 vs 3/6/9/12; z origin not compared) | low | S | low |
| Manual control (39.7, 38.74) | not checked | - | - | - |
| Weight: sum of type and items; drives speed bonus, acceleration, fuel | partial (only the speed bonus uses it in OpenApoc) | covered above | - | high |

### 2. Gaps

#### 2.1 Fuel consumption rate (high)

Original. Every 5 game minutes (`0x62780`, called from the 5-minute step `0x4A9D0` at `0x4A9D2`)
each X-COM vehicle (owner +0x12C = 0) that is out in the city (+0x10A = -1) and in the current
city burns **weight / 50** fuel points from its first engine slot (`0x62D00` finds it; divisor
`[0xE7320]` = 50, no writer; weight +0x176 = type weight + every item's weight, set by `0x772A0`).
An engine's tank is its item capacity (item table `0x1296A4` +6) x 1000 points (filled at creation,
`0x5D9CC`: engines get capacity x 1000, other items capacity). Moving or not makes no difference.
Examples: Hawk with its standard fit, weight ~5,450, SD Elite 16,000 points: 109 a step, about
12 hours aloft. Phoenix Hovercar (~960, SD Sports 12,000): about 52 hours.

OpenApoc. `Vehicle::updateEachSecond` (game/state/city/vehicle.cpp:2217-2283) adds 144 to a
counter every game second while flying (or a ground vehicle is moving) and takes one engine unit
per 40,000 (vehicle.h:59-61), i.e. one unit per ~278 s whatever the weight; tank = item capacity
units (8..18). An SD Standard lasts ~37 minutes, an SD Elite ~74 minutes: 10 to 40 times faster
than the original, and the same for a bike and a Hawk.

How I know: decompile of `0x62780`, `0x62D00`, `0x772A0`, `0x5D210`; `[0xE7320]` read as 50; OpenApoc
code read. Note: game-sequence-spec.md line 169 says the step burns "engines' power / a global
divisor"; it is the vehicle's **weight** / 50 ("documented but wrong" in the spec text).

**Fixed** on the fork with 2.2 and 2.3: "City: Fuel burns and refuels as in the original"
(doc/city-rules-spec.md 1).

#### 2.2 Every owner burns fuel in OpenApoc (high)

Original: the burn and the refuel are only for owner 0 (`0x62780` tests +0x12C = 0). UFOs and
alien-tech types carry no engine; organisation and civilian vehicles never use fuel.

OpenApoc: the same code (vehicle.cpp:2219-2232) has no owner test, and every organisation and
civilian type is created with an engine with capacity (vehicle_types.xml: police, taxis, civilian
cars, transports). They are only ever filled at creation (`equipDefaultEquipment`,
vehicle.cpp:3739) and refuelling only runs at player bases (gamestate.cpp:1748-1752). So a police
hovercar or air taxi that flies ~37-55 minutes in total silently dies (`die(state, true)`,
vehicle.cpp:2272-2280; no message for non-player owners), and each return to its home building
costs a unit (vehicle.cpp:1396-1407). Confidence medium-high: from code reading, not seen in play.

**Fixed** on the fork by 88dc7bd3 ("City: Only the player's vehicles use fuel", upstream 795eb522).

#### 2.3 Smaller fuel differences

- Parked out in the city: the original burns fuel whenever the craft is outside a building; OpenApoc
  skips idle ground vehicles (vehicle.cpp:2222-2226). Low.
- OpenApoc spends a unit on entering the home building (vehicle.cpp:1396-1407); nothing like it in
  the original. Low.
- Low-fuel threshold: original "one 5-minute step or less" (`0x62780` and the launch check
  `0x62DB0`, message 24.29, launch refused); OpenApoc "one unit left" (vehicle.cpp:2237, 3083-3093),
  which is 1/8..1/18 of a tank. Consistent with its own units; fixing 2.1 fixes this.
- Refuel (`0x629E0`, the else branch of `0x62780` for docked craft): base of the building
  (`0x70650`), adds at most 1000 points (one store unit) per 5 minutes, takes ceil(points / 1000)
  units from the base stores; "Vehicle refuelled" (45.13, message type 13) when the tank is full;
  "Not enough fuel" (45.14, type 14) when stores are empty (once per docking, flag +0x107 bit 2) or
  run out before full. OpenApoc refuels the whole tank at once every 5 minutes
  (gamestate.cpp:1767-1797, vequipment.cpp:211-250) and says "not enough" only when the stores hit
  0 after taking some. Low.

**Fixed** on the fork: "City: Fuel burns and refuels as in the original".

#### 2.4 Weapons with no ammunition item never run dry (medium-high)

Original: item table `0x1296A4` +8 is the ammunition item; -1 for lasers, the three Disruptor Beams
and the Plasma Defense Array. The fire step `0x59B70` lets a weapon fire when its rounds are
non-zero **or** its ammunition item is -1; the shot routines (`0x59E20` at `0x5A35F`, and the
building / projectile variants) take a round only when rounds > 0. At creation only items with an
ammunition item get rounds (`0x5D9B2`-`0x5D9F0`). So Disruptor Beams (capacity 450 / 350 / 100) and
the Plasma Defense Array (250) fire for ever, on UFOs and X-COM craft alike; capacity is unused.
Rearm (`0x5E690`) skips them.

**Fixed** on the fork: "City: Weapons with no ammunition item never run dry"
(doc/city-rules-spec.md 2).

OpenApoc: the extractor keeps capacity as max_ammo for them
(tools/extractors/extract_vehicle_equipment.cpp:69-71; vehicle_equipment.xml: Light 450, Medium
350, Heavy 100, Plasma Defense 250, no ammo_type). `VEquipment::fire` takes a round per shot and
sets OutOfAmmo at 0 (game/state/city/vequipment.cpp:89-116); no recharge exists anywhere. X-COM
craft get them back free at base (vequipment.cpp:232-235); UFOs never do, so a UFO's Heavy
Disruptor Beam is empty after 100 shots (about a minute or two of fighting).

#### 2.5 No acceleration in movement (medium)

Original: `0x772A0` sets, for human types (10-19, 25-32), top speed +0x100 = engine top speed
(`0x129E94`), +4 if weight < 350, and acceleration +0xFC = deceleration +0xFE = engine power
(int32 at `0x129E90`) / weight, clamped to 1..10. Alien-tech types keep the type's values from
creation (`0x5D5E0`/`0x5D5EF`: type +0x16 acceleration, +0x18 deceleration). The movement routine
(`0x39BEE`-`0x39CAD`) raises the current speed +0x6E by the acceleration (every other tick at slow
speed, otherwise x game speed / 2) up to the wanted speed, and lowers it by the deceleration. Heavy
craft with weak engines take time to reach speed and to stop.

OpenApoc: movement uses `getMoveSpeed()` directly (vehicle.cpp:334, 532, 755, 817, 3239-3247): full
wanted speed at once. `getAcceleration` (vehicletype.h:166-192) is only shown on the stats sheet
(game/ui/general/vehiclesheet.cpp:107); it adds the type's value and is not capped at 10 (an SD
Special on a light vehicle shows 100+). Note: the extractor field `dimension_travel` (type +0x18)
is really the deceleration; using it as "can enter gates" gives the same set of types as +0x1A,
so no effect.

**Fixed**: "City: Vehicles speed up and slow down by their acceleration" (doc/city-rules-spec.md
8). Correction: the impact is low, not medium: accelerations are 1 to 10 a step of 2 ticks, so
even the slowest craft reaches its top speed in under a game second. The rate is the same at every
game speed (per 2 game ticks). Also found: the top speed takes the first engine only, which
OpenApoc summed over all engines.

#### 2.6 Broken shield: full hit passes (medium)

Original (`0x57A80`): damage = D/2 + random(D). If the shield (+0x17A) is larger than the hit it
absorbs it all. Otherwise the shield is set to 0, every shield generator is removed from the craft
(`0x5C740`, capacity +0x132 = 0) and the **whole** hit goes on to armour and health: the code
subtracts the shield after zeroing it (`0x57B0F`-`0x57B1F`), so the absorbed part is not removed.
Then armour by side (+0x17C..+0x186; damage <= armour = 0), then health; health below the type's
crash constitution (+0x30) makes it fall.

OpenApoc (vehicle.cpp:2552-2560): `damage -= shield` before armour. A shot that breaks a 200 shield
does 200 less damage than in the original. Probably an original bug; worth a decision.

**Decided: kept as a deliberate difference** (decision 1; doc/city-rules-spec.md 12, test
tests/test_og_shield_shifter.cpp).

#### 2.7 Dimension Shifter (medium)

Original: gate passage at a gate (`0x3AC90`, test at `0x3AD45`) requires `0x60BA0`, i.e. the
vehicle type has a built-in speed (type +0x1A non-zero: UFOs, Dimension Probe, Biotrans, Explorer,
Retaliator, Annihilator, Overspawn). The routine that finds the best working Dimension Shifter
(`0x5EA90`, general +0x10) has no caller and no pointer to it exists in the program; nothing else
reads general +0x10. So the item does nothing.

OpenApoc: `Vehicle::hasDimensionShifter` (vehicle.cpp:3339-3355) also returns true for any craft
fitted with a Dimension Shifter (item usable on air craft), so e.g. a Valkyrie with one can cross
gates. Confidence medium-high (indirect calls through computed addresses cannot be ruled out
completely, but there is no stored pointer).

**Decided: kept as a deliberate difference** (decision 1; doc/city-rules-spec.md 12). Rechecked:
OpenApoc's `canEnterDimensionGate` is set for exactly the 16 types with type +0x1A != 0, so
without a Shifter both agree.

#### 2.8 Smaller items

- Equipment damage: the per-slot damage +0x214 is zeroed at creation (`0x5DA14`) and on docking
  (`0x5EB20`, which also removes items whose damage reached item +0x10 = 100); weapons stop at item
  +0x12 (60/75, "Malfunctioning"). A search of every `0x214` operand found no instruction that
  raises it, so in practice equipment never malfunctions. OpenApoc has no equipment damage: same
  in effect. Medium.
- Weapon toggle: OpenApoc lets the player switch weapons off (game/ui/tileview/cityview.cpp:1170,
  `VEquipment::disabled`); the original's switch +0x126 is always on (vehicle-ai-spec.md 2). Extra.
  **Fixed**: an option, off by default ("City: The vehicle weapon switches become an option, off
  by default").
- Jamming: `0x564E0` (from the projectile update at `0x54B31` / `0x551E4`, every other tick) skips a
  guided missile's homing step when a vehicle hostile to its firer, within 200 units, has a working
  jammer (best general +8: Missile Evasion Matrix 40, Cloaking Field 20) and random(100) < value. It
  only considers vehicles with +0x10A != -1, i.e. docked in a building, so it never helps a craft
  in flight (likely an original bug). OpenApoc shows the value only (vehiclesheet.cpp:242). Same
  in effect.
- Altitude buttons (handlers `0x51F70`..`0x51FA0` via `0xE72E4`): set +0x54 of every selected flyer
  to 2 / 5 / 8 / 11 (table `0xE7238`) and re-route one that is holding still. OpenApoc uses 3 / 6 / 9
  / 12 (vehicle.h:221-227). Whether the z origins agree was not checked. Low.
  **Not a difference**: OpenApoc's city z is the original's + 1 (`extract_city_map.cpp`, `z + 1`),
  so 2 / 5 / 8 / 11 are OpenApoc's 3 / 6 / 9 / 12; the default at creation is 5 (`0x5D446`), i.e.
  OpenApoc's Standard 6 (doc/city-rules-spec.md 14).
- Rearm (`0x5E690`, every 5 minutes, X-COM craft at a base, `0x5E910`): per weapon with an
  ammunition item, fills completely if the stores have enough (message 45.11, type 11), otherwise
  takes all that is left and says 45.12 once per docking (flag +0x107 bit 2 of the high byte).
  OpenApoc (vequipment.cpp:225-250): same amounts; it reports "not enough" also when the stores
  had exactly enough, and has no once-per-docking flag. Low.

### 3. Open questions and not done

- Speed units: original top speeds 3-20 (engine table, type +0x1A) vs OpenApoc's movement scale
  were not compared.
- What happens to passengers when OpenApoc's out-of-fuel `die` runs (the original kills every
  agent aboard via `0x58190` -> `0x7AED0`, from the agent-record test +0x7D = 3, +0x7E = vehicle;
  `0x7AED0` taken as "agent dies", not traced). **Settled and fixed**: `0x7AED0` kills the person
  and posts "Unit killed" (24.47) for an X-COM one; OpenApoc's out-of-fuel removal now adds the
  explosion and `Vehicle::die` reports the player's agents ("City: Out of fuel, an explosion and
  the crew reported killed"; doc/city-rules-spec.md 1).
- Use of cargo and bio space (purchase deliveries, aliens kept on board, "Keep on board") and the
  manual-control mode (strings 39.7 / 38.74) were not checked.
- Default altitude at creation not found. **Settled**: level 5 (`0x5D446`), OpenApoc's 6.
- Whether OpenApoc organisation vehicles really vanish in play (2.2) was not seen in a run.

## City audit, part B: damage, scenery, buildings, crashes, ownership, roads

Original = `UFO2P_GOG.elf` (all addresses GOG). OpenApoc = fork master (400d4878). Already settled elsewhere and not redone: vehicle
AI (vehicle-ai-spec.md), the city messages (game-sequence-spec.md 6), relation changes per cause
(organisations-spec.md 4), the building auction (organisations-spec.md 3.4: never called),
acquisition texts (unused), illegal flyer raids (organisations-spec.md 1, kind 6).

### 1. Feature table

| Feature | OpenApoc | Impact | Effort | Confidence |
|---|---|---|---|---|
| B1 Scenery repair over time (construction vehicles, owner pays) | **wrong**: OpenApoc rebuilds daily; the original never repairs city scenery | high | S (switch off) | medium |
| B2 X-COM base lost when its building drops below 10% intact | **documented but still wrong**: OpenApoc only when no building part is left | high | S | high |
| B3 Investigate / Raid refused for a building below 10% intact | **wrong**: OpenApoc only when no part left; one text for both buttons | medium | S | high |
| B4 Base purchase rules (for-sale flag, price, 16-base cap, destroyed building, four refusal texts) | **wrong**: own price formula, Government + layout rule, no refusals | medium | S | high |
| B5 Score category 6 "Damage to city" | **wrong**: per destroyed tile by anyone, roads included; original per hit by X-COM or aliens on a building tile | medium | S | medium |
| B6 Crash-landing of non-UFO flyers | **wrong**: OpenApoc drops them physically (they plough through and destroy scenery); original glides every vehicle to the nearest ground spot | medium | M | medium |
| B7 Crash-site (wreck) lifetime | **wrong**: OpenApoc 10-90 min (small UFOs) to 1-4 h (big ones), 1 h others; original about 12-29 game minutes for every vehicle | medium | S | medium |
| B8 Base loss: building fate | **wrong**: OpenApoc collapses the whole building and kills everyone in it; original only hands it to the Government | medium | S | medium (agents' fate not checked) |
| B9 Collapse / falling debris model | partial: different model (physics vs mass-vs-strength chain); no rubble tiles | low-medium | L | medium |
| B10 Projectile damage to vehicles (50-150%, shield first, shield generators removed when broken, armour by face, crash threshold) | correct | - | - | high |
| B11 Area / blast damage of city projectiles | correct (none in either) | - | - | high |
| B12 Projectile damage to tiles | partial: `>` vs `>=` constitution, single damaged step instead of the mass chain | low | S | high |
| B13 Score categories 3 and 4 (UFO / X-COM craft shot down) | correct | - | - | high |
| B14 Unmanned UFO recovery (types 1, 2) | correct (research-spec covers) | - | - | high |
| B15 Crash in the alien dimension: destroyed at once | correct | - | - | high |
| B16 Road vehicle on a destroyed road | correct (destroyed; collapse wording missing, known) | low | - | medium |
| B17 Towing crashed non-UFO vehicles home (rescue vehicles) | OpenApoc extra; not found in the original. **Fixed**: an option, off by default ("City: Towing wrecks home becomes an option, off by default") | low | - | low |
| B18 Fire in the city | correct (none in either) | - | - | medium |
| B19 Civilian traffic spawning / density | covered by organisations-spec.md 6 (purchases) | - | - | - |
| B20 "Illegal vehicle" label (37.91) | not checked (use site not found) | low | - | - |

### 2. Gaps

#### B1. Scenery is never repaired in the original

Original: the city map is loaded once into the buffer at `[0x182DFC]` (100 x 100 x 10 u16, set up at
`0x14296`, filled from `CITYMAPn` by `0x71280` at `0x14AC1`); no pristine copy is kept. The only
writers of tile ids in play are the destroy routine `0x7F8D0` (damaged-form chain), the falling
column `0x7FA60` / debris `0x80030` (clear tiles, rubble `0xD4`-`0xD7`), and the raze routine
`0xB4A56` (sets a building's tiles to a constant). None restores an earlier tile. The periodic step
lists (game-sequence-spec.md 4, enumerated from the clock) contain no repair of scenery; the hourly
`0x6CA40` repairs X-COM craft only. The weekly economy `0x946B0` only *counts* building tiles with
value > 5 (`0x94758`-`0x9476F`), so damage lowers a building's economy permanently. The Ufopaedia
text of the Construction Vehicle ("used to build and repair any type of building") is flavour: the
vehicle type is only traffic.

OpenApoc: `City::dailyLoop` -> `City::repairScenery` (`game/state/city/city.cpp:311-314`, `496-680`):
every damaged tile is restored daily for its value from the owner's balance, and destroyed tiles are
rebuilt by any vehicle whose name contains "Construction" (`findConstructionVehicles`,
`city.cpp:668`), owner paying value x `SceneryRepairCostFactor`. So OpenApoc's city heals every
night; the original's damage, building "destroyed" states and lost economy are permanent.

Confidence medium: "no repair" is a negative result (no restoring writer found among the tile-id
writers and the clock's steps), not a read of every routine.

**Fixed** on the fork (decision 2: an option, off by default): "City: Nightly building repair
becomes an option, off by default" (doc/city-rules-spec.md 13).

#### B2. Base lost below 10% intact (documented but still wrong)

Original: projectile hit on a tile (`0x54990`, at `0x55EE8`-`0x55F89`): in the human city, when the
tile was destroyed and the building is now below 10% intact (`0x70B70`: 10 x sum of tile value
+0xC over type-0 tiles of the footprint, levels 0-9, below the original total +0x0C) and holds an
X-COM base (`0x70650`), message 24.36 and `0xB3DE0` (base lost). The same test runs from the
Overspawn step `0x41580` and building fire `0x5A5A0` (game-sequence-spec.md 9).

OpenApoc: `Building::buildingPartChange` (`game/state/city/building.cpp:1029-1056`) kills the base
only when `isAlive()` is false, i.e. no building-part tile is left (`building.cpp:1109`,
`countActiveTiles`). `isAtLeastTenPercentIntact` exists (`building.cpp:167`) but is used only by
alien movement (`building.cpp:913`). game-sequence-spec.md's message table marks the message
"Same (6517c0f6)"; the text is, the trigger is not. Bases survive far more damage in OpenApoc.

**Fixed** on the fork with B8: "City: Lose a base as the original does" (doc/city-rules-spec.md
3).

#### B3. Investigate / Raid refused below 10% intact

Original: the building screen's Investigate button (`0x714B6`) and Raid button (`0x717E1`) test
`0x70B70` (human city only) and refuse with 37.371 "Cannot investigate as building destroyed" and
37.372 "Cannot raid as building destroyed".

OpenApoc: `game/ui/city/buildingscreen.cpp:101-110` refuses both buttons only when
`!building->isAlive()` (no part left), always with the raid text.

**Fixed** on the fork: "City: Refuse to investigate or raid a destroyed building"
(doc/city-rules-spec.md 4).

#### B4. Buying a building for a base

Original (`0x66780`, result switch `0x66B99`): price = building +0xBA x 2000 (`0x66829`-`0x6684D`).
On Buy: building below 10% intact -> 24.37 "Unable to buy base as building destroyed"; building
+0xB6 (for-sale flag) 0 -> 24.5 "The owner does not wish to sell this building."; 16 bases already
(`[0xD4D3C]` >= 16) -> 24.4 "Planning permission refused for this building."; X-COM balance below
the price -> 24.3 "Not enough money to buy this building."; otherwise pay and name the base.
(game-sequence-spec.md 6 lists the refusal texts as unused; they are used here.)

OpenApoc: `game/ui/city/basebuyscreen.cpp:31` price = min(w,8) x min(h,8) x 2000;
`baseselectscreen.cpp:91` only Government buildings with a base layout open the screen; `Buy`
(`basebuyscreen.cpp:77`) silently does nothing without funds; no destroyed test, no base cap. The
extractor reads both fields (`tools/extractors/extract_buildings.cpp:110-111`:
`isPurchesable`, `purchasePrice`) but nothing uses them (`grep` finds no reader).
Not checked: which buildings the original's base-select view lets you click, and what it does to
the previous owner's vehicles and people.

**Fixed** with bases 2.7 (commit "City: Buy a base at the original's price and with its
refusals"). The base-select view opens the buy screen only for a building flagged for sale
(`0x66460`), as OpenApoc's. The price counts basement columns (see
[bases-spec.md](../bases-spec.md) section 5).

#### B5. Score category 6 "Damage to city"

Original: `0x54990` at `0x56293`-`0x562AE`: for a hit on a tile inside some building's footprint, in
the human city, by a vehicle owned by X-COM (0) or the aliens (1), category 6 -= the hit tile's value
(tile record +0xC, read before the damage). It is applied on every such hit, whether or not the
tile was damaged (the test of the damage result at `0x562B3` comes after). Hits by organisations,
falling debris, roads and tiles outside buildings score nothing.

OpenApoc: `Scenery::die` (`game/state/city/scenery.cpp:1331-1336`, `1412-1417`) subtracts the value
whenever a tile is destroyed outright or a falling tile dies, any cause and any tile (roads too),
outside the alien city; nothing for hits that only damage or do not damage.

Confidence medium: the branch structure is read from the disassembly; the identity of the record
in `[esp+0x58]` as the hit tile comes from `0x5C940` at `0x55D8F` (tile type lookup).

**Fixed** on the fork: "City: Score damage to the city per hit, as the original does"
(doc/city-rules-spec.md 5).

#### B6. Crash-landing of non-UFO flyers

Original: `0x57A80` (vehicle damage), when health drops below the type's crash threshold
(type +0x30, `0x57FC6`): speed +0x54 = 0 and `0x409C0`, which spirals out up to 200 tiles for a
ground spot (`0x40860` / `0x40D20`, levels 9..0) and gives the vehicle a location order there
(+0xCF = 2). No type or owner test: every vehicle, X-COM's and organisations' included, flies to
the spot. On arrival (`0x39E06`-`0x39F70`) in the human city the wreck starts its timer and
"UFO crash landed: name" is posted (also for non-UFOs; no owner test seen); in the alien
dimension it explodes and is removed (`0x39E40`-`0x39E7A`). No scenery is damaged on the way.

OpenApoc: `Vehicle::applyDamage` (`game/state/city/vehicle.cpp:2597-2611`) gives UFOs the Crash
mission (similar) but sends every other vehicle into `startFalling` (`vehicle.cpp:2004`): a physics
fall that ploughs through scenery (`vehicle.cpp:972-1000`: tiles die, collision damage that may
destroy the craft), then `crash` -> SelfDestruct. So OpenApoc's downed craft wreck buildings and
often leave no wreck. `UfoCrashed` is raised only for UFOs (`vehiclemission.cpp:1319`).

**Fixed**: "City: Craft glide down below the crash constitution; wrecks last 12-29 minutes"
(doc/city-rules-spec.md 9). Corrections: +0x54 is the wanted altitude, not the speed (the craft
keeps its speed); the spot is a General tile, not a road; `UfoCrashed` was already raised for every
type on landing; only the UFO types have a crash constitution in the data, so in play the change
is the strict threshold and the landing search.

#### B7. Wreck lifetime

Original: on landing `+0x271` = 50 + random(75) (`0x39E84`-`0x39E96`) and the step counter +0x70
= 250; +0x70 counts down 1 per 2 game ticks (`0x39A41`-`0x39AAA`, jump table `0x39930` by game
speed); each time it reaches 0, +0x271 -= 1 and +0x70 = 250 (`0x39B2D`-`0x39B44`); at 0 an
explosion effect and the vehicle is removed (`0x39B4C`-`0x39B84`). That is 50-125 x 500 ticks,
about 12-29 game minutes, the same for every type. The time-skip path `0x11660` lowers +0x271 by
9 x (5 - minute mod 5) per call.

OpenApoc: `VehicleMission::selfDestruct` (`game/state/city/vehiclemission.cpp:48-60`, `482-495`):
10-90 min (Probe, Scout) up to 60-240 min (Battleship, Mothership), a guessed table ("TODO: find a
way how to extract"), 1 hour for others. Crashed UFOs are much easier to reach in OpenApoc.

Confidence medium: the per-tick rate of +0x70 depends on reading the speed switch right; the
ultra speed (600) has no case and was not followed.

**Fixed** in the same commit as B6 (doc/city-rules-spec.md 9). The speed switch was read again:
every speed takes one step per 2 game ticks; ultra speed uses the time skip (not copied).

#### B8. Base loss: the building

Original `0xB3DE0`: building owner +0xC8 = 2 (Government), +0xC9 = 0, base record cleared, base
count - 1, defeat check `0x60BD0`, research slots of the base released. No tile is touched.

OpenApoc `Base::die` (`game/state/city/base.cpp:81-145`): kills every agent and vehicle in the
building (`base.cpp:127-136`), owner = Government, then `building->collapse(state)`
(`base.cpp:140`, every part made to fall). Not checked: whether the original's agents and craft at
the lost base die elsewhere (after a lost base defence they are dead anyway).

Settled 2026-12-24: nobody dies and no tile is touched; the routine also rehomes craft and people
and releases research and manufacturing (doc/city-rules-spec.md 3). **Fixed** on the fork: "City:
Lose a base as the original does".

#### B9. Collapse and falling debris

Original: destroying a tile (`0x7F8D0`) replaces it by its damaged form (+0x2A) repeatedly until
the form's strength (+0x28) is at least the mass (+0x27) of everything above, or nothing; ground
level never becomes empty (id 1). The column above an emptied tile becomes a falling block
(`0x7FA60`, up to 64, records at `0x142668`), with neighbours that lose support destroyed too.
A falling block (`0x80030`) damages a vehicle in its tile box as weapon 12 (68, so 34-102) on the top
face, smashes tiles below and in the 3 x 3 around whose constitution (+0xB) is below
mass + speed / 4 - 4, and on landing in the human city leaves a rubble tile `0xD7`/`0xD6`/`0xD5`/`0xD4`
by mass (< 11, < 26, < 46, more).

OpenApoc: support graph and per-tile falling (`scenery.cpp:1421-1620`); a falling tile that dies
damages vehicles in the 8 neighbouring tiles but not its own (`scenery.cpp:1259-1306`, `x == 0 &&
y == 0` skipped) with the tile's strength, and leaves smoke, no rubble (no rubble in city code;
`grep rubble` hits only battle code). Different model; visible results (rubble heaps, which
neighbours fall) differ.

#### B12. Tile damage threshold

Original `0x5B840`: damage = weapon damage / 2 + random(weapon damage); destroy when damage >=
constitution (+0xB) and constitution != 255. OpenApoc `Scenery::applyDamage`
(`scenery.cpp:1224-1243`): 50-150% of the projectile's damage, destroy when damage > constitution,
one damaged step, landing pads immune (original: not checked; likely constitution 255).

**Fixed** (the threshold and 255): "City: A tile breaks when the damage reaches its constitution"
(doc/city-rules-spec.md 14). Correction: landing pads are not 255; the human city's two pad tile
types have constitution 30, and `0x5B840` and its caller (`0x55E59`) have no pad test, so pads can
be destroyed in the original. **Fixed** too: "City: Landing pads can be destroyed"; a building
with no standing pad takes no flyers, as `0x4CDB0` checks the live tiles.

#### Correct items, evidence

- B10: `0x57A80` = weapon damage / 2 + random(weapon damage) (`0x57AB8`-`0x57ADF`); shield +0x17A
  absorbs; when it is used up `0x5C740` zeroes capacity and shield and clears every shield
  generator's slot (`0x5C759`-`0x5C819`) - OpenApoc erases shield modules the same way
  (`vehicle.cpp:2557-2569`); then the face armour +0x17C..+0x186 (BX 0-5) is subtracted
  (`0x57B4C`-`0x57C42`); OpenApoc `handleCollision` (`vehicle.cpp:2652-2705`). Stasis weapon
  (index 14, damage 0) only freezes (`0x558CC`).
- B11: one projectile hits one vehicle or one tile (`0x54990`); explosions there are effects only
  (`0x5CD90` type 3). OpenApoc `City::update` (`city.cpp:244-279`) the same.
- B13: `0x989D0` (once per vehicle, +0x272): UFO brought down with an X-COM shooter +type score to
  category 3; X-COM craft -type score to category 4. OpenApoc `adjustRelationshipOnDowned`
  (`vehicle.cpp:2034-2052`).
- B15: `0x39E37`; OpenApoc `vehiclemission.cpp:1313-1325`.

### 3. Open questions / not done

- B1 rests on not finding a restoring writer; a full xref of writes into `[0x182DFC]` would settle it.
- Which buildings the original's base purchase view accepts clicks on; what happens to the seller's
  vehicles and people (OpenApoc rehomes them).
- Whether a crashed X-COM or organisation vehicle can be "recovered" in the original: `0x3B4A0`-
  `0x3B575` starts a kind-1 battle (`0xACB00`) for an X-COM flyer carrying agents (`0xB3AE0`) on
  a vehicle order against any crashed vehicle, no owner or type test seen; what map a non-UFO gets
  was not followed. OpenApoc instead tows crashed non-UFOs home with rescue vehicles
  (`vehiclemission.cpp:2316-2338`), not found in the original.
- The wreck's final explosion: effect only, damage not checked.
- 37.91 "Illegal vehicle" use site not found.
- Road traffic density and spawning were left to organisations-spec.md 6; road route planner to
  vehicle-ai-spec.md.
- Whether agents at a lost base die in the original (B8). Settled: they do not
  (doc/city-rules-spec.md 3).

## Part C: people, travel, gates, screens, lighting (UFO2P_GOG vs fork master 400d4878)

Routines read: 0x32DD0, 0x7A890, 0x4E420, 0x60930, 0x70790, 0x6EB10, 0x6CDD0.

### Table

| Feature | OpenApoc | Impact | Effort | Confidence |
|---|---|---|---|---|
| C1 Agent travel: tubes first, Transtellar taxi as fallback, created on demand | partial / wrong | medium | M | medium |
| C2 "Unable to reach destination ... Transtellar" message condition | wrong | low | S | medium |
| C3 Taxi type: Autotaxi (road) for everyone, Airtaxi for organisation leaders | wrong (always Airtaxi) | low | S | high |
| C4 Investigate building: "all arrived, proceed?" prompt, battle on Yes | correct | - | - | medium |
| C5 Alien infiltration graph: scale 0..200 | wrong (0..100, top half clipped) | medium | S | high |
| C6 Alien infiltration graph: 56 days of history, curves | wrong (42 days, straight lines; history never trimmed) | low | S | high |
| C7 Infiltration graph "top ten" choice | correct | - | - | high |
| C8 Day/night palette cycle (pal_03 / pal_02 / pal_01, 3-6-9 / 15-18-21 h) | correct (OpenApoc blends continuously, original in 32 steps) | - | - | high |
| C9 No day/night in the alien dimension | correct | - | - | medium |
| C10 Dimension gate moves at each incursion: offset +-(2 x week + 15), redraw inside -10..110, height 2..8 uniform, 5 tries | partial (clamped to the map's 0..100, height weighted to the top, 1000 tries) | low | S | high |
| C11 Initial human-city gates: uniform anywhere on the 100x100 map | wrong (normal around tile 50, sd 25) | low | S | medium |
| C12 Building maximum workforce fixed at new game; damage does not lower it | wrong (recomputed daily from intact tiles) | low-medium | S | medium |
| C13 Agent tab status lines (travelling, training, wounded) | correct (not compared text by text) | low | - | low |
| C14 Building screen, score screen ("Performance log"), organisation info | correct / covered by other specs | - | - | medium |
| C15 Cut features with strings only (Observe VIPs, Spy on Organization, Dimension Map, VIP spotted) | correct (no use site in the GOG program) | - | - | medium |
| C16 Population counts (city unemployed / workforce at new game) | correct (70% staffed, 30% to the unemployed pool) | - | - | medium |

### Gaps

#### C1-C3 How people travel between buildings

Original. Every person record (`0x144918`, 180 x 0xCE; X-COM staff and organisation people alike)
is moved by `0x32DD0` each tick in the current city. A person in a building (+0x7D = 1) whose
destination +0x80 differs from its building +0x7E asks `0x30540` for a route; the route is a list
of buildings (+0x82, index +0x98) joined by the buildings' tube exits (building +0x3A exit count,
exit tiles at +0x16/+0x22/+0x2E). The person then walks (+0x7D = 2) through the people tubes in
1/32-tile steps. Whenever there is no route, or the map cell ahead is empty (a destroyed tube,
`0x5C910` returns 0), it falls back to `0x7A890`: if Transtellar (organisation 9) and the
person's organisation are not hostile either way (`0x92270` both directions), Transtellar creates
a taxi at the person's building (`0x5D1B0`, owner 9): an **Autotaxi (type 25)**, or an **Airtaxi
(type 11) when the person's rank +0x22 is 6** (an organisation leader); it gets a building order
to the destination with mission type 5 and the person boards it (+0x7D = 3, +0x7E = vehicle). An
Autotaxi with no road route (`0x4DB40`) is removed again. If Transtellar is hostile, an X-COM
person gets message 24.45 ("Unable to reach destination due to damaged people tube network and /
or poor diplomatic relations with Transtellar") and its destination is reset to where it is
(0x7AAC1-0x7AB92); others just stay.

OpenApoc. `AgentMission::start` (`game/state/city/agentmission.cpp:385-445`): non-soldiers go
straight to "await pickup" (`allowTaxi` forced true for every non-soldier role, lines 213 and
257), soldiers only walk (taxi only with the `AllowSoldierTaxiUse` option, `alertscreen.cpp`), and
a soldier whose tube path fails raises `AgentUnableToReach` (lines 409-415) and stops; no taxi
fallback, and the message is raised whatever the Transtellar relation. The pickup is served by
`Building::updateCargo` spawning a ferry of a random type with `provideFreightAgent`, which the
extractor sets only for the Airtaxi (`tools/extractors/extract_vehicles.cpp:49`, Autotaxi
commented out), from an organisation with `providesTransportationServices`
(`building.cpp:214-345`), so road taxis never carry anyone. Agents also time out of waiting after
3 hours (`agentmission.h:13`), which the original has no counterpart for (not seen in 0x32DD0).

Impact: the player sees scientists and recruits sit waiting for an air taxi instead of walking;
soldiers whose tube route is cut stay put with a misleading message instead of taking a taxi;
road taxis carrying agents (which other organisations' vehicles spare, vehicle-ai-spec 4) do not
exist. How I know: decompile of 0x32DD0 and 0x7A890; OpenApoc read. Not checked: what `0x30540`
does exactly (I read only its use as "route found or not"), whether walking speed matches.

**Fixed** on the fork: "City: People walk first and call a taxi only when no tube leads there"
(doc/city-rules-spec.md 10). Corrections, from a second reading:
- Rank 6 is the same field for every person: an organisation's leader **and an X-COM
  Commander** get the Airtaxi.
- There is no 3-hour timeout in OpenApoc either: `PICKUP_TIMEOUT` is counted down but nothing ends
  the wait on it; agents waited for ever.
- OpenApoc's in-building "unable to reach" branch was dead (the agent left the building before
  the route was tried), and its closest-building fallback picked the last building of the list
  (the loop assigned the distance the wrong way round).
- `0x30540` is a search over the building graph (tube links, at most 10 buildings deep, partial
  routes allowed), with no owner test, like OpenApoc's tile search; the walking speed matches
  (1/32 tile a step, about 1.8 game seconds a tile).
- The taxi is called only from a building; a person who meets a destroyed tube while walking turns
  back first and calls one from the building it reaches.

**Fixed** too: "City: People arrive at once at the top speed and stay stuck in the tubes as in the
original": the top speed's instant arrival, the footprint-or-stay rule at a dead end, and no step
limit on the tube route (doc/city-rules-spec.md 10).

#### C5-C6 Alien infiltration graph

Original (`0x99DB0`, drawing; the screen is around `0x9A11B`). Each organisation has 56 int32
values at `0x13F4C8 + org x 0xE0` (current value first), shifted once a day by `0x6FDD0`. The
graph plots all 56 (0x37 + 1 points), oldest on the left, 6 pixels per day, as smooth curves
(`0x46840` with control points at 0.5 between neighbours), with y = 347 - 1.5 x value, so the
full scale is 0..200 (the infiltration cap, 0xC8 at `0x6FD3C`-`0x6FD95`) over 300 pixels.

OpenApoc (`game/ui/city/infiltrationscreen.cpp:21` and `:28`): 42 steps ("6 weeks") and
`max_infiltration_value = 100`, values clamped to 100, so every organisation above 100 draws as a
flat line at the top: the second half of the range, where takeovers happen, is invisible. Straight
segments (`// TODO: Make curved lines`). `Organisation::updateDailyInfiltrationHistory`
(`organisation.cpp:564`) pushes a value every day and never trims the list (saves grow).

The top-ten button matches (`0x99880`: organisations 2..26 with 0 < value < 200, sorted,
200 treated as 0; OpenApoc `reset_shown_orgs`).

**Fixed** on the fork: "City: Draw the infiltration graph as the original does"
(doc/city-rules-spec.md 6).

#### C10-C11 Dimension gates

Original. Gates are kept per city in `0x1439E0` (0x2D4 per city, 10 slots: x +4, y +0x18,
z +0x2C, linked city +0x40, linked gate +0x54); new game places 3 (`0x6CDD0` -> `0x6EB10`): in the
current city at random(99), random(99) and a random height, in the other city unplaced (-1). At
each incursion `0x70790` moves every human-city gate: x and y each get
- (2 x week + 15) + random(4 x week + 30), redrawn until inside -10..110, z = 2 + random(6); the
spot must have an empty 3 x 3 x 3 box; at most 5 tries, else the gate stays.

OpenApoc (`game/state/city/city.cpp:360-470`, OpenApoc tiles are original + 20 in x/y, + 1 in z):
moving uses the same +-(2 x week + 15) offset but clamps to 20..120 (original 0..100) instead of
redrawing (gates pile up on the border), z is 4 + {1,1,3,4,6}-weighted 0..4 (original 3..9
uniform in OpenApoc terms), and the clearance test is a different shape (`canPlacePortal`, 1000
tries). Initial human gates come from a normal distribution around tile 70 (original 50), sd 25,
so they start near the centre instead of anywhere. Impact low: it changes where UFOs come from.

**Fixed**: "City: Dimension gates placed and moved as in the original" (doc/city-rules-spec.md
11). Rechecked: the original's box test counts only map tiles (3 x 3 x 3 around the gate), and a
new game's gates are drawn with no try limit.

#### C12 Building workforce after damage

Original new game (`0x14FC0`, per building): maximum workforce +0xC0 = function workers per tile
(table `0xDEF1C` + 2, stride 0xC) x tiles of value above 5 / 2; current +0xC2 = 70% of it; 30% to
the city pool `0xDEEF8`; income per capita +0xC6 and fixed costs +0xBE get 90-110% random
scaling; wage +0xC4 = 65. The only other writers of +0xC0 are a debug edit field (`0x24E40`) and
the zeroing of X-COM's buildings in the weekly step (`0x9483C`); I found no writer that lowers it
when a building is damaged.

OpenApoc (`building.cpp:110-118`, run daily from `city.cpp:318`) recomputes the maximum from the
intact building tiles every day and sacks the excess, so damaged buildings lose workers and
income. Confidence medium: I listed the writers of +0xC0 by offset only; a write through another
base register would be missed. OpenApoc's new-game numbers (`building.cpp:102-103`, 70%) match.

**Fixed**: "City: Damage no longer lowers a building's workforce" (doc/city-rules-spec.md 14). The
writers of +0xC0 were listed again over the whole program: besides `0x15184` (new game) and the
debug field, only three zeroings when X-COM takes a building (`0x1574F`, `0x66B56`, `0x9483C`).

### Correct (short)

- C4: `0x60930` runs when a person or vehicle arrives at a building whose detection cooldown +0xBC
  is non-zero; when every X-COM person and vehicle sent there (+0xCA / vehicle +0x274) is inside,
  it asks 37.157 / 37.158 and starts the battle (`0xACB00`), or settles at once when `0xB3CD0`
  says no battle is needed. OpenApoc: `Building::decreasePendingInvestigatorCount` and the
  `CommenceInvestigation` handler (`cityview.cpp:4177`).
- C8/C9: `0x4ADA0` (called each frame from the main loop, `0x10CA8`, only while `0xD5060` = 0)
  picks the pair and a 0..32 blend factor by hour: night < 3 and >= 21, night->twilight 3-6,
  twilight->day 6-9, day 9-15, day->twilight 15-18, twilight->night 18-21. OpenApoc
  `citytileview.cpp:1047-1128` is the same (continuous blend recomputed every 2 game minutes;
  forced noon in the alien dimension). `pal_04`/`pal_05`/`pal_99` are other screens' palettes.

### Open questions

- `0x30540` (tube route between buildings): not read; whether it refuses tubes owned by hostile
  organisations is not known.
- The 3-hour pickup timeout in OpenApoc and what the original does with a person whose taxi is
  destroyed (vehicle +0x7D = 3 passengers of a destroyed vehicle): not checked.
- Organisation people (VIPs, leaders) move around in the original's person table; OpenApoc's
  non-X-COM agents stay put. Only matters for cut VIP features and the alliance check that never
  fires (organisations-spec 3.3), so not pursued.
- Vehicle tab status lines (group 13 "At", "Returning to base", ...): not compared.
