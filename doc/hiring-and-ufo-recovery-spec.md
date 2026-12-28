# Hiring, staff losses and UFO recovery: behaviour of the original game

Behaviour of the original game, described in our own words from the GOG city program (UFO2P),
2026-12-26. It contains no original code, decompiler output or disassembly. Addresses are GOG code
addresses; data addresses are the same in v1.0. Confidence: **sure** = read from the code and its data;
**likely** = consistent with everything read, one link not followed; **guess** = inferred.

Person records: 180 x 0xCE at `0x144918`. Fields used here (earlier specs give the rest):
+0x21 organisation (0 X-COM), +0x22 rank, +0x23 staff type (0 agent, 1-3 scientist kinds),
+0x24 home base, +0x54 inventory record (-1 none), +0x57 pay class, +0x60 workplace building,
+0x6E activity (string group 13), +0x76/+0x78/+0x7A position (1/32 tile), +0x7C city,
+0x7D where: -1 free record, 1 in a building, 2 walking in the tubes, 3 aboard a vehicle;
+0x7E current building (or vehicle when +0x7D = 3), +0x80 destination building, +0x82.. tube
route (building list), +0x98 route index, +0x9A/+0x9C/+0x9E next tile, +0xB0 applicant flag,
+0xCA investigation target, +0xCC "new recruit" flag.

---

## A. Hiring

### A1. What a hire does (sure)

**The screen** ("Hire and Fire", set-up `0x7CA40`, toggle `0x7E8F0`, commit `0x7ECA0`):

- On entry it copies X-COM's funds into a working balance (`0x1A6084`) and, for each active base,
  computes free places = living-quarters capacity - X-COM people whose home is that base
  (`0x5F110(base, 17)` - `0x5F180(base)`).
- Toggling an applicant onto the current base: refused with "Accommodation exceeded / Hiring not
  possible due to lack of available accommodation." (22.87/22.88) when the base has no free place;
  refused with "Funds exceeded / Hiring not possible due to lack of funds." (22.89/22.90) when the
  working balance minus the fee would go below 0. Otherwise the base's free places drop by one and
  the fee is taken from the working balance. Toggling it off gives both back.
- **Fee** = 200 x (person +0x57 + 1). +0x57 is set at creation from the agent type (type record
  +0x2E plus random(+0x2F)); the data gives 2 for agents, hybrids and androids and 3 for the three
  scientist kinds, so **$600 per agent, $800 per scientist**, once, at hiring (the weekly wage is a
  separate charge). The same screen sacks X-COM staff (toggling them off a base); sacking gives no
  money back.
- On leaving with OK the commit runs; "Cancel Hire and Fire / Are you sure?" (22.105/22.106) leaves
  without it. The commit finally writes the working balance into X-COM's funds.

**The commit for a hired applicant** (`0x7ECA0`, 0x7ED2C..0x7EDC0):

1. The applicant flag is cleared, the new-recruit flag +0xCC set, organisation = X-COM, home base =
   the chosen base, destination = the base's building, activity 1 ("Returning to base"), tail
   target and +0x74 reset.
2. Agents only (staff type 0): an inventory record is allocated (`0x7A4F0`, see A2).
3. The person is **not moved**: it is still in the building where it lived as an applicant (its
   former organisation's building, +0x60, chosen at creation by `0x79350`). Organisation people
   never commute (the five-minute people step `0x784B0` does nothing), so an applicant is always
   inside that building.
4. If Transtellar and X-COM are not hostile either way (relation -50 or less, `0x92270` both
   directions), the taxi routine `0x7A890` is called **at once**: an Autotaxi (vehicle type 25), or
   an Airtaxi (type 11) for rank 6, is created at that building for this person and sent to the
   base building; the person goes aboard (+0x7D = 3). An Autotaxi with no road route to the base
   is removed again at once and the person stays in the building.
5. If Transtellar is hostile, or the taxi could not be made, the person is left in the building
   with its destination set. The people walker (`0x32DD0`, every frame) then searches a tube route
   (`0x30540`); with a route it walks; without one it calls the taxi routine again, which (with
   Transtellar hostile) posts "<name>: Unable to reach destination due to damaged people tube
   network and / or poor diplomatic relations with Transtellar." (24.45) and sets the destination
   to the building it is in: **it stops trying and stays there for good**, as X-COM staff of that
   base (it counts against the base's accommodation, is paid, cannot work in a lab).

**Arrival message.** "New recruit arrived: <name>" (24.42, message type 0) is posted only by the
routine that takes a person out of a vehicle into the building the vehicle is in (`0x7AFF0`,
0x7B13F..0x7B1FD), when the building holds the person's home base and +0xCC is set; +0xCC is then
cleared. A recruit that **walks** in through the tubes gets **no message** and keeps +0xCC set (the
tube arrival in `0x32DD0` only sets the building and runs the investigation check `0x60930`). While
travelling by vehicle towards its home base a person with +0xCC shows "Reporting to base" (13.6)
instead of "Returning to base" (13.1) on the agent panel (`0x4F861`).

`0x7AFF0` also **re-homes** an X-COM person unloaded at a base that is not its home when that base
has a free place (X-COM people with home there < its living-quarters capacity).

### A2. Failed hires (sure)

The only failure in the commit: an agent for whom no inventory record can be found. There are 150
records (`0x173DC8`, 0x9E each); `0x7A4F0` reclaims records whose owner is no longer in use, so it
fails only with 150 living agents holding one. Only X-COM agents get these records (`0x7A4F0` is
called only at new game and here), and the applicant caps keep agents near 100, so in practice it
never happens. When it does, the record is freed at once (organisation set to 1 first, so no "Unit
killed"); the fee has already been taken from the balance and is lost.

There is **no** other failure: no time limit, no check of the route or the base at the commit. A
recruit can still be lost or stranded on the way:
- taxi refused (Transtellar hostile) with no tube route: stranded in its old building (A1.5);
- killed: aboard a taxi that is destroyed (any vehicle removal kills everyone aboard,
  `0x58040` -> `0x58190` -> `0x7AED0`, "Unit killed"), or standing on a tile that is destroyed
  (B4);
- the base lost meanwhile: the base-loss routine gives it a new home base but does not change its
  destination, so it arrives at the old building (now the Government's), gets no message (no base
  there) and stays.

Callers of the record-free routine `0x7AED0` (complete list, no jumps to it): `0x33BD0` (tile
destroyed), `0x58190` (vehicle removed), `0x79B30` (new game), `0x7A5D0` (daily applicant leavers),
`0x7ECA0` x2 (sack, failed hire), `0xB2E80` (after a battle). `0x7AED0` is the only code that frees a
record (+0x7D = -1). It posts "Unit killed: <name>" (24.47) only when +0x21 is still 0; the sack,
failed-hire, battle and new-game callers set +0x21 = 1 first.

### A3. Living quarters (sure)

- Capacity: 10 per finished Living Quarters cell (facility 17, capacity word `0xDC01A + 17*0x10`;
  cells under construction do not count), `0x5F110`.
- Occupancy: every X-COM person (agents and all scientists alike) whose home is the base, wherever
  it is (travelling, stranded, in a craft), `0x5F180`.
- Checked: on the hire screen (A1); when an X-COM person is unloaded at a base that is not its home
  (re-homing needs a free place); when demolishing a Living Quarters ("Can't destroy: living
  quarters in use.", 37.9, `0x6C700`: refused when occupancy > capacity without that facility).
- **Not** checked at arrival. Over capacity has no effect: nobody is turned away, evicted, made
  unhappy or killed. (Base facilities are not tied to city tiles in the original, so losing tiles
  never reduces capacity.)

---

## B. Staff losses at a base

### B4. People killed by damage to buildings (sure for the mechanism, likely for how often)

**Where people stand.** A person inside a building is not "in" the base: it has a tile position.
At city set-up `0x14D60` gives every building a gathering tile (+0x0E/+0x10/+0x12): the tile in its
footprint, any level, that is a road terminal (tile type road, road type terminal, exactly one road
connection), or -1 when there is none (+0x14.. lists up to six people-tube junction tiles). A
person who enters a building from a vehicle is put on that tile (`0x7AFF0`); a person created in a
building is put on it (`0x79350`); a person who walks in through a tube junction then drifts
towards it, one 1/32 tile per frame per axis, as long as it is at its destination
(`0x32DD0`, the branch for +0x7D = 1 and +0x7E = +0x80).

**Who dies.** Whenever a city tile is destroyed (`0x7F8D0`: replaced by its damaged tile and queued
to fall), `0x33BD0(x, y, z)` frees every person in use, not aboard a vehicle, in the current city,
whose current tile is that tile, or (for a person on a tube route) whose next tile is that tile, axis
by axis. X-COM people get "Unit killed: <name>". So:
- **everyone standing on a building's road-terminal tile dies when that tile is destroyed** - all
  X-COM staff "inside" a base building whose road entrance is shot away, crushed by debris or
  smashed by the Overspawn, scientists included;
- people walking in a tube die when the tube tile they are on or stepping into is destroyed (a tube
  missing further on only makes them re-route);
- buildings without a road terminal keep their people at an off-map position, so their people are
  never hit this way.

`0x7F8D0` is reached from projectile tile damage (`0x5B840`), falling debris (`0x7FA60`,
`0x80030`, `0x80630`), the Overspawn's smashing (`0x41580`) and the clearing of a won alien building
(`0xB4A50`, alien dimension). Road tiles mostly have constitution 15 (openapoc-extras), so a road
entrance is easy to destroy. The building's "10% intact" state, the base being lost, alien
infiltration and organisation attacks kill nobody by themselves (city-rules-spec 3).

**Other losses.**
- **Base defence**: staff take part (base-defence selection `0xAD240`, all classes, cut in
  proportion to the 36 places). After the battle (`0xB2E80`) every X-COM person whose unit is dead,
  carries the flag at unit +0x24 (word 0x12), or ended on another side (mind control) is freed,
  without "Unit killed"; after a lost or aborted battle every unconscious X-COM unit counts as dead
  (battle-end-spec 1). Staff are therefore lost in base defences. (Also noted: for a base defence
  `0xB3B30` counts any X-COM person in the base building as a defender, staff type not tested, so a
  base held only by scientists is fought by scientists.)
- **Aboard a vehicle that is removed** for any reason (destroyed, out of fuel, ...): `0x58040`
  frees everyone aboard (+0x7D = 3, +0x7E = vehicle) with "Unit killed" for X-COM people.

**Leaving on their own: never** (sure). No code changes +0x21 of an X-COM person except freeing
the record, and the `0x7AED0` callers above are all there is: no resignations (the texts "Staff
resign at:" / "Resignations:", 24.23/24.24, are never looked up), nothing for morale, unpaid wages,
bad debts (those end the game, `0x60BD0`) or relations, and no organisation takes staff. Only
applicants leave (daily, `0x7A5D0`).

### B5. Other ways a base's scientist count drops (sure)

- Sacked on the Hire and Fire screen (record freed; an agent's equipment goes back to the base
  stores first, `0x7EEA0`).
- Re-homed: unloaded at another base with a free place (`0x7AFF0`); base lost (new home round
  robin, `0xB3DE0`).
- Killed: tile destroyed (B4), vehicle removed (taxi, craft), base defence.
- Not at the base: a scientist works only while at its home base, in the current city, at full
  health (`0xAB6D0`); stranded or travelling scientists count for accommodation and wages only.

**For the user's report** ("hired scientists never showed up", "later only 3"): in the original the
likely causes are, in order: recruits that walked in arrive without any message (so they look as if
they never came); recruits stranded at their old building when Transtellar is hostile and no tube
route exists (24.45 shown once); staff killed on the base's road-terminal tile when it was
destroyed, or in a base defence; and craft or taxis destroyed with staff aboard. Damage to the base
building as such (its intact percentage) does nothing.

---

## C. UFO recovery

### C6. How a wreck is recovered (sure)

A wreck is a vehicle in the human city whose wreck countdown +0x271 is non-zero (set only when a
going-down vehicle lands, `0x39E96`; cleared at creation `0x5DA39` and `0x6F145`).

- **The order.** Clicking a wreck with X-COM vehicles selected turns the command into a move onto
  that vehicle (`0x4B2DD` forces command 3; it cannot be attacked by order): each selected vehicle
  gets a vehicle order (+0xCF = 1, +0xD0 = wreck); a flyer flies to the wreck's tile at the wreck's
  top (z + height), a ground vehicle drives towards the nearest road tile (`0x4B8EB`..`0x4B96A`).
- **The trigger** (`0x3AC90`, 0x3B4A0..0x3B575, run when a vehicle reaches its goal tile): the
  vehicle is in use, out in the city, has no UFO mission, a vehicle order on a target that is in
  use, out in the city and in the current city; the vehicle is a **flyer** (+0x02 = 1); then if the
  target is a wreck, the vehicle belongs to X-COM, and **at least one agent** (staff type 0, so
  soldiers, hybrids and androids; scientists do not count) is aboard (`0xB3AE0`), the battle
  starter `0xACB00` is called with kind 1 (UFO), the wreck, attacker -1 and the craft.
  Ground vehicles (all-terrain ones included) can be sent but never start it; a craft with no agent
  hovers over the wreck and nothing happens. Any flyer type with an agent aboard works.
- **No battle for the Alien Probe and Alien Scout** (UFO types 0 and 1, `0xB3CD0`: kind 1 needs a
  battle unless the type is 0 or 1; their downed-crew rows are all zero). `0xACB00` then posts
  "Unmanned UFO recovered: <UFO name>" (24.41) at the wreck, opens research topic 78 + type ("UFO
  type 1/2"), and removes the wreck. Nothing else: no items, no score, no aliens.
- **Every other type** needs a battle: when the craft has an agent aboard (`0xB3B30`, kind 1: an X-COM
  agent aboard that craft in the current city) the "Loading" screen (22.107) and the battle set-up
  `0xACDC0` follow, with scenario type 3, no building (-1), the wreck as the UFO (`0x244064`) and
  the craft as the one that landed (`0x244088`), briefing 20 "Crashed UFO".
- Top speed (`0x11520`): X-COM craft with a vehicle order on a wreck are put on their goal at each
  leap (city-rules-spec 10), so the trigger runs then.

### C7. When it can be done, and when it is lost (sure)

- Available from the moment the UFO lands as a wreck until its countdown runs out; never while it
  is still going down. It is **never required**: nothing happens if it is ignored.
- Countdown: 50 + random(75) steps of 250 ticks of the vehicle's step counter (city-rules-spec 9:
  11.6 to 28.9 game minutes, the same for every type). At 0 (`0x39B2D`..`0x39B84`) an explosion
  effect is placed and the wreck removed; no aliens leave it, no scenery or people are damaged by
  that code. At top speed each leap takes 9 x (5 - minute mod 5) steps off, removing it outright
  when that is enough (`0x11660`..`0x116AD`).
- Crew: not stored per UFO. The battle's aliens are the type's fixed downed-crew row
  (`0xDCEBC`, i32[10][14], species 0..12 read; `0xAECF0` kind 1 with the UFO's type), capped by
  the 60-unit / 36-alien battle limits. It does not depend on damage, on the crash, or on aliens
  the UFO had already dropped; nobody aboard is hurt going down.
  Rows (species order of the map file: egg, brainsucker, multiworm, hyperworm, chrysalis,
  anthropod, skeletoid, spitter, popper, megaspawn, psimorph, queenspawn, 12, 13): Probe and Scout
  none; Transporter 2,0,2,0,2,4,0,4,1; Fast Attack 0,2,0,0,0,6,0,2,1; Destroyer 5:8,6:3,7:3;
  Assault Ship 4:2,5:6,6:2,7:4,8:4; Bomber 5:3,6:7,8:2,12:3; Escort 5:3,6:7,8:2,9:1;
  Battleship 5:8,6:5,7:5,8:5,9:3,10:1,12:3; Mothership 5:4,6:9,8:5,9:2,10:2,12:3 (index:count).
- Alien dimension: a UFO going down there explodes when it lands (the landing branch of `0x39960`
  takes the alien-dimension path: explosion effect and removal at `0x39E7A`, instead of the wreck
  set-up at `0x39E96`) - no wreck, no recovery.
- On another organisation's building: the landing spot is any open ground or roof (city-rules-spec
  9); the battle has no building, so the owner, relations and the damage payment D play no part
  (those apply to building battles only, `0xB3FA0` scenario 1/4, `0xB4FA0` kinds 0/2/4).

### C8. What a recovery gives (sure unless marked)

After a UFO battle (`0xB3FA0`, scenario 3):
- **Won** (`0x244084` = 1): topics 75, 76, 77 (Alien Propulsion System, Alien Control System,
  Alien Energy Source) and 78 + type ("UFO type N") are opened. The UFO type's fitted equipment
  (vehicle type record +0x51, 45 cells) is loaded into the landing craft, one unit per cell, when
  that craft has a cargo module (`0x72F00` > 0; `0x91A00` adds to the craft's cargo, kind 2 =
  vehicle equipment, delivered to base stores by `0x91AF0`). Items 44-48 (Small and Large
  Disruption Shield, Cloaking Field, Teleporter, Dimension Shifter) only when their unlock flag
  4-8 (UFOs-shot-down score thresholds, `0xB4B80`) is set; the beams and bomb launchers always.
  Filler cells (255) are loaded too, as "item 255"; at a base that adds to a word past the
  equipment stores in the base record (looks like an original bug; effect not checked).
- Battle loot as for every battle (battle-end-spec 3): on a win everything left on the map,
  corpses and stunned aliens included; items only with a cargo module, aliens only with a
  bio-transport module, on the landing craft only.
- Score: the battle's own score into "Tactical missions" (`0x989C0` at `0xB3FB6`). The "UFOs shot
  down" score (type's score word, `0x989D0`) is given once when an X-COM shot brings the UFO down
  or destroys it (`0x57D56`, `0x57FE6`; a per-vehicle flag +0x272 stops a second award), not at
  recovery (likely: the flag write was not looked at).
- **The wreck is removed after every UFO battle**, won, lost or aborted (`0xB4330`): there is no
  second attempt.

### C9. UFOs that are not wrecks (sure)

UFOs never land intact in the open. Their missions hover over a building and drop aliens into it
(infiltration), attack a base (a base defence battle, `0xACB00` kind 5), or fly about. The
recovery trigger requires the wreck countdown, and a click on a live UFO is an attack order, so an
intact UFO cannot be boarded or assaulted: it can only be shot down (then recovered) or its aliens
fought later in the building they were dropped into (investigation, kinds 0/2).

---

## D. Walkers and destroyed tube tiles (question 10)

### D10a. A tube tile destroyed under or ahead of a walker (sure)

- The only killing is done **at the moment a tile is destroyed**: `0x7F8D0` (any cause: shots
  `0x5B840`, debris `0x7FA60`/`0x80030`/`0x80630`, the Overspawn `0x41580`, `0xB4A50`) calls
  `0x33BD0(x, y, z)` for that tile. Every person in use, not aboard a vehicle (+0x7D 1 or 2), in
  the current city, whose **current tile** is that tile, or who is on a tube route
  (+0x82[+0x98] != -1) and whose **next tile** (+0x9A/+0x9C/+0x9E) is that tile, is freed through
  `0x7AED0`: "Unit killed: <name>" (24.47) for X-COM people (+0x21 = 0), silently for the others.
  (The test is made axis by axis, "current or next" per axis; walkers step along one axis at a
  time, so in practice it is "on that tile or stepping into it".)
- This happens whatever the tile is replaced by: the damaged tile may still be a tube, the person
  dies anyway. Not when `0x7F8D0` refuses for a full falling-debris queue (128 entries,
  `0x182E2C`): then the tile is not destroyed and nobody dies.
- Nobody is killed later for standing on or reaching a missing tile; nobody falls, is dropped or
  is put into a building because a tile went. The walker (`0x32DD0`) never steps onto a tile
  without the matching tube connections (tile +0x21.., checked on both the current and the
  neighbour tile, opposite-direction table `0xDC74C`), so a gap ahead is a dead end:
  - first dead end: +0xA6 = 1 and it carries on (city-rules-spec 10: turns round);
  - second dead end (+0xA6 already 1, 0x337A2..0x337EA): the route is cleared; `0x32D40` looks for
    the first building in list order whose footprint (x, y; any level) holds its tile. Found: it is
    put in that building (+0x7D = 1, +0x7E = it); if that is its destination it stops there,
    otherwise it calls a taxi (`0x7A890`). Not found: nothing is changed (see D10b).
  - Both of these exits (and the taxi call when a building's tube junction tile is empty,
    0x3300E..0x3301B) **return from the walker**, so the people after it in record order are not
    moved in that frame (an original quirk; they move the next frame).
- People inside a building stand on its road-terminal tile (B4) and die the same way when that
  tile is destroyed.

**Compared with OpenApoc** (as reported: it kills any walker whose tile has no scenery left): the
original kills at destruction time only, also kills walkers stepping into the destroyed tile, and
also kills when the replacement tile is still a tube; it never kills a walker afterwards for being
on an empty tile.

### D10b. A walker stopped outside every building footprint (sure)

It keeps +0x7D = 2 with no route. The walker's branches for "no route" both require +0x7D = 1, so
from then on `0x32DD0` does nothing with it: it stands still, for ever. Only these touch it:
- the **top-speed leap** (`0x11520`, 0x11960..0x11A00): every person not aboard a vehicle, in the
  current city, whose current building +0x7E differs from its destination +0x80 (a walker's +0x7E
  is the last building it was in) is put into its destination: +0x7D = 1, +0x7E = +0x80, route
  cleared, +0xA6 = 0, position = the destination's road-terminal tile; then the investigation
  arrival check (city-rules-spec 10);
- `0x33BD0`, if its own tile is destroyed later (it dies);
- `0x60930` (investigation arrival) tests +0x7D = 2 but does not move anyone.
No other code reads +0x7D = 2 (search for the constant compare: only `0x33027` and `0x60A22`), and
no timer or taxi rescues it. A person whose destination equals its last building (+0x7E = +0x80)
is not moved even by the leap (not seen to arise from the walker; likely impossible).

---

## Corrections to other specs

- vehicle-ai-spec (and OpenApoc's copy), vehicle +0x271: it is the **wreck countdown**, set when a
  going-down vehicle lands (50 + random(75)) and counted down to the explosion; it is 0 while the
  vehicle is still going down.
- city-rules-spec 10 "Walking first": true for the walker, but the hire commit calls the taxi
  routine directly (no route search first) whenever Transtellar is not hostile; walking is the
  fallback. (Other senders, e.g. the agent screens, were not checked here.)
- The mission routine `0xACB00`, kind 1: the arguments are the wreck's vehicle index and the
  X-COM craft (not the UFO type); `0xAECF0` reads the type from the vehicle.

## Open questions

- What the rest of the game does with the stray "item 255" from UFO filler cells (C8).
- How many city buildings, and which X-COM base buildings, have a road terminal (B4); not counted.
- `0x79350` positions a new person from a register that may not hold its building index on the
  normal path (0x79987..0x799B4); harmless for applicants (they are inside their building either
  way), not followed further.
- Person +0x6D (set to 2 on hiring) not identified.

## OpenApoc (compared 2026-12-26)

Checked against the fork's code and with a scratch headless harness (not committed) that hired
every scientist applicant each night and followed them: 4 days at normal speed (6 ticks an
update, the city screen's fastest normal speed) and four games of 14 days at top speed.

**Results.** In a quiet game every recruit arrived (most within 5 game minutes) and no staff
member was lost in 14 days on any seed. Destroying the people tubes within 25 tiles of the base
30 seconds into the walk killed a physicist who was in a destroyed tube tile (as the original
would, D10a) and let the others re-route home.

| Rule | Original | OpenApoc | Status |
|---|---|---|---|
| Hire fee, sacking | $600 agent, $800 scientist, once; sacking is free (A1) | `agent_salary`, `agent_fired_penalty` 0 | same |
| Living quarters | checked on the hire screen only (A3) | the recruit screen's accommodation check | same |
| Where recruits start | inside their former organisation's building (A1) | `GameState::addApplicant` puts them in a building of their organisation | same |
| How recruits travel | a taxi at once when Transtellar is not hostile either way; walking only when it is, or when an Autotaxi has no road route (A1) | the same since 2026-12-27 (`Agent::hire`); before, recruits walked first | same |
| Arrival message | "New recruit arrived" only when a recruit gets out of a vehicle at its base; walkers arrive silently (A1) | posted at the end of the taxi ride; a recruit who walks is announced too | differs (minor, kept) |
| People inside a building | stand on its road-terminal tile; all die ("Unit killed") when that tile is destroyed; buildings with none keep their people off the map (B4) | the same since 2026-12-27 (`City::killPeopleAt`, from `Scenery::die` and `Scenery::collapse`); before, only the option `CrewQuartersCollapseKills`, off by default, did it | same |
| Walkers and destroyed tubes | die when the tube tile they are on or stepping into is destroyed, even if its damaged replacement is still a tube; never later (D10a) | the same since 2026-12-27 (`City::killPeopleAt`); before, they died whenever their tile had no scenery left | same |
| Walker stopped outside every building | stays until the top-speed leap moves it (D10b) | the same (`AgentMission::start`, "stuck") | same |
| Base defence | staff take part and can die (B5, battle-maps-spec 2) | the same | same |
| Staff leaving on their own | never (B5) | never | same |
| Who can start a recovery | an X-COM flyer with at least one agent aboard; ground vehicles never (C6) | the same; ATVs only with the extra `ATVUFOMission` | same |
| Probe and Scout | no battle: "Unmanned UFO recovered", only "UFO type N" opened, no items, no score, wreck removed (C6) | the same (`UfoRecoveryUnmanned`) | same |
| Other UFOs | a battle; the wreck lasts 11.6-28.9 minutes and a recovery is never required (C7) | the same (city-rules-spec 9) | same |
| After the battle | win: the alien craft topics and "UFO type N" opened, the UFO's fitted equipment to the landing craft (advanced items by the shot-down score); the wreck removed after any outcome (C8) | the same (`Battle::finishBattle`, `Vehicle::equipDefaultEquipment`) | same; "item 255" not copied |

**What the player in the 2026-12-26 report most likely saw.** Recruits who never arrived:
walkers killed in a destroyed tube (each gives a "Unit killed" city message), or stopped in the
tubes outside every building, where at normal speed they stay for good. In the original most
recruits would have ridden a taxi instead. Scientists lost at the base: in this fork, with the
option off, a building's damage kills nobody, so the likely causes are a base defence or staff
in a destroyed vehicle; in the original, a destroyed road entrance of the base building would
also have killed every person inside.

**Fixed 2026-12-27** (tests/test_og_hiring.cpp): hiring calls the taxi first and walks only when
Transtellar refuses or no taxi can be made (`Agent::hire`); a destroyed city tile kills everyone
standing on it, people inside a building on its road-terminal tile and walkers on their tile or
the one they step into, with "Unit killed" (`City::killPeopleAt`); walkers no longer die later
for standing where a tile is missing; the option `CrewQuartersCollapseKills` is gone (an old
settings file that still names it only gets an "unknown option" warning). The arrival message
for a recruit who walks is kept: it tells the player the recruit is in.
