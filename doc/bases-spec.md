# Bases: behaviour of the original game

What the original does with bases: facilities, stores, alien containment, manufacturing, buying a
base and the first base. Written from reading the original's final (GOG) city program
`UFO2P_GOG`; addresses are virtual addresses in that program. Strings are written `G.N`, group G,
index N of the original's string getter.

Related specs: wages, repair, healing and training in
[screens-and-periodic-steps-spec.md](screens-and-periodic-steps-spec.md); research and the
manufacturing topics in [research-spec.md](research-spec.md); base defence and the loss of a base
in [game-sequence-spec.md](game-sequence-spec.md) and
[organisations-spec.md](organisations-spec.md). The audit this spec settles is
[vanilla-audit/bases.md](vanilla-audit/bases.md).

## 1. Alien containment

**Space per specimen.** The original keeps one space value per species in a 15-entry byte table
(`0xDEF0D`; file offset `0x1405B1` in the CD's v1.0 `UFO2P.EXE`, same values in GOG). The table is
indexed by the original's alien order (Multiworm Egg, Brainsucker, Multiworm, Hyperworm,
Chrysalis, Anthropod, Skeletoid, Spitter, Popper, Megaspawn, Psimorph, Queenspawn, Micronoid,
Brainsucker Pod, Overspawn) and gives 2 1 5 1 2 1 1 1 1 12 12 20 1 1 20. A live and a dead
specimen of a species take the same space, with one exception: every reader of the table (stores
count `0x5F290`, and the arrival, screen and battle routines that read it) gives the **dead
Multiworm 1** instead of its table value 5.

So a live Psimorph takes 12 (OpenApoc had 5) and a dead Multiworm 1 (OpenApoc had 5). The
extractor now reads the table (`tools/extractors/extract_agent_types.cpp`) and applies the dead
Multiworm exception. The Overspawn, which OpenApoc adds in `common_patch`, already takes 20.

**Arrival** (`0x91AF0`, run when a carrier reaches a base, and after a base defence for its
loot, `0xB2B83`). The specimens on board are taken off and their space added up. Then:

- the base has no finished Alien Containment: "No Alien Containment Facility" (37.386) with
  Destroy (the specimens are lost) or Keep on board;
- the space is more than the containment's free space (capacity of the finished containment
  minus what it holds): the pop-up "Alien Containment space exceeded" (25.20, no title) with
  **Destroy** (38.160: the new specimens are lost) or **Alien Containment** (38.124: the
  containment screen opens with the new specimens in it);
- otherwise they are stored, with the arrival message.

In the containment screen (`0xBD760`) the player chooses, row by row, how many of each specimen
to keep; the kept total cannot go over the capacity (a move past it is clamped with 25.20 again).
Leaving the screen with new specimens asks "Confirm Alien Containment Orders" (37.382): Yes
stores what is kept and destroys the rest (`0xBF230`), No stays in the screen. So a base never
ends over capacity.

OpenApoc: the craft unloads, then `Base::checkAlienArrival` raises `AlienContainmentExceeded`
when the containment is over capacity; the city view shows the original's choice. Destroy takes
the new specimens out again; Alien Containment opens `AlienContainmentScreen` with limits
forced, which closes only once the base fits (No keeps the player in it). A base defence's
specimens now arrive as cargo in the base's building, so they pass the same check once the city
resumes.

**Alien Containment button** (`0x67930`). It opens the containment screen when the base holds
any specimen, whether or not it has a containment facility; otherwise "Alien Containment"
(37.394) "Alien Containment is not in use at this base." (37.395). OpenApoc had its own "Alien
Containment does not exist at this base." for a base without the facility; it now follows the
original (`Base::alienContainmentIsEmpty` counts specimens, not facilities).

## 2. Facilities

**The base grid.** Each base keeps an 8x8 grid of tile types. A facility's type is written on its
top-left tile; the other three tiles of a size-2 facility hold markers that point back to it. So
a count of tiles of a facility type is a count of facilities, built or still under construction.

**Lab and workshop cap.** When the player picks a facility to build (`0x690F0`), the original
first checks that its cost is *less than* the balance (otherwise "Funds exceeded", 37.360 and
37.361). Then, for a lab or workshop, it counts the base's labs and workshops of the same size:

- small ones (Biochemistry Lab, Quantum Physics Lab, Workshop, types 26, 28, 32) together;
- large ones (the Advanced versions, types 27, 29, 33) together.

A small one is refused when the base already has 6 small ones, a large one when it has 4 large
ones, with "Building Regulations" (37.358) and "Regulation 44(1)(e) of the health and safety at
work (labs and workshops) act (2074) prohibits the construction of more than 6 small or more
than 4 large labs or workshops in any one basement. ..." (37.359). Other facilities are not
capped. The Advanced types are never in the build list, so in play only the small cap matters.
The starting base is placed without this check.

OpenApoc: `Base::canBuildFacility` returns `TooManyLabs` for a paid build over the cap, and the
base screen shows the original's title and text.

**Destroying a facility** (`0x69C80`, check `0x6C700`). Corridors and the lift cannot be
destroyed. Otherwise the original refuses, under the title "Facility in use" (37.370), with one
text per kind:

| Facility | Refused when | Text |
|---|---|---|
| Living Quarters | the people left would not fit | "Can't destroy: living quarters in use." (37.9) |
| Stores | the stores left would be over-full | "Can't destroy: storage in use." (37.13) |
| Alien Containment | the specimens would not fit | "Can't destroy: containment space in use." (37.29) |
| Advanced Alien Containment | the same | "Can't destroy: advanced containment space in use." (37.33) |
| Biochemistry / Quantum Physics lab | a research topic is assigned to it | "Can't destroy: Biochemistry lab in use." / "Can't destroy: Quantum physics lab in use." (37.367, 37.368) |
| Workshop | it has an order with units left | "Can't destroy: workshop in use." (37.369) |

Otherwise it asks "Destroy facility" (37.40) "Are you sure?" (37.41). OpenApoc had one generic
"Cannot demolish this facility." for all; the base screen now shows the original's texts. (The
original does not count a Living Quarters still being built, so destroying an unfinished one can
be refused when the finished ones are full; this quirk is not copied.)

**Funds.** A balance equal to the cost is not enough: the cost must be less than the balance.
OpenApoc allowed an equal balance; it now refuses it as the original does.

## 3. Manufacturing

Orders live in a 100-entry table (`0x141668`, 16 bytes: base, lab, product, units left, units
done, progress). The research spec covers which products can be made (`0xAB090`).

**Placing an order** (workshop screen, `0xA6A09` calling `0xAAD30`). The original works out how
many units the base could make: the required items held, the balance divided by the unit cost,
and the free stores space divided by the unit's size. When any of these is zero the order is
refused with "You do not have enough:" (37.254) followed by what is missing: "Money" (37.255),
"Storage Space" (37.256) or the item names, joined by ", ". Otherwise the order starts at one
unit and the first unit's cost is charged at once. Craft need no storage space. The quantity
buttons were not traced further; the per-unit check below covers them.

**Each hour** (`0xABEC0`), for each order and each engineer working on it, the engineer's skill
is added to the progress. When the progress reaches the unit's time:

1. the unit is finished and goes into the base's stores (a clip as a full clip), without a
   storage check: the space was checked before the unit was started;
2. if it was the last unit, the order is complete ("Manufacture completed" pop-up);
3. otherwise, before the next unit:
   - if the balance is **not greater** than the unit cost, the order is cancelled with
     "Manufacturing halted" (37.366) and the base, the item, "Completion status: done/total" and
     "Production costs exceed your available funds." (37.363);
   - else, if the base's free stores space is less than the unit's size (`0xAA5F0`: free space
     is capacity minus usage, section 4; craft always pass), the order is cancelled with the
     same pop-up ending in "There is insufficient space to store production output of this
     item." (37.365);
   - else the next unit's cost is charged.

So the stores can end over capacity by at most the unit just finished (or by goods that arrive
meanwhile), but no order keeps filling them.

OpenApoc: `Lab::update` checks funds (strictly greater) and then storage before each next unit,
and the halt pop-up shows the matching text (`GameManufactureEvent::storageFull`). The research
select screen refuses an order whose first unit does not fit ("You do not have enough:\nStorage
Space"), next to its existing funds refusal. Not reproduced: the original also stalls a craft
order when its vehicle table (80 records) is full; OpenApoc has no such table.

## 4. Stores

**Capacity** (`0x5F110`): the sum of the capacity of the base's finished Stores (a facility still
being built adds nothing). **Free space** (`0x5F230`) is capacity minus usage.

**Usage** (`0x5EEA0`) is the sum of:

- each vehicle equipment item held x its size;
- each agent equipment item held x its size; clips are held as rounds, and count as rounds
  divided by the clip's capacity (integer division) x the clip's size;
- each vehicle ammo unit held x its size;
- **goods in transit**: the cargo on every Airtrans (vehicle type 14, whoever owns it) whose
  standing order is "go to building" with this base's building as the target, counted the same
  way by kind (agent equipment, vehicle equipment, vehicle ammo).

Specimens are not stores: they count against alien containment (section 1), and specimens in
transit do not count anywhere. The buy screen (`0x8ECA0`), the manufacturing checks (section 3)
and the destroy check for a Stores facility all use this usage, so two quick purchases cannot
overfill the stores before the first delivery arrives.

OpenApoc: purchases wait as cargo in the supplier's building until a vehicle carries them, and
transfers are cargo too. `Base::getCapacityUsed` for stores now adds every cargo item, other
than specimens, whose destination is the base's building, wherever it waits or travels: that is
what the original's Airtrans cargo is, since the original loads purchases onto a vehicle at
once.

OpenApoc also rounded a part clip up to a whole clip's space; it now uses the original's integer
division, so a part clip takes no space, in the stores and in transit alike.

## 5. Buying a base

**For sale** (`0x14D86`-`0x14DDB`, at new game): a building is for sale when the Government owns
it and its function is Slums or Warehouse. The base-select view opens the buy screen only for a
building with that flag (`0x66460`). OpenApoc's sites (buildings with a base layout, owned by
the Government) are the same buildings.

**Price** (`0x66C70`, at new game, stored in the building's price byte; the buy screen shows
byte x 2000, `0x66829`). An 8x8 window is laid over the building: on each axis it starts at
the larger of the building's first tile and its centre minus 3 (centre = (first + last) / 2, last
inclusive) and is at most 8 tiles long, clipped to the building. The price byte counts the map
columns of that window (levels 0 to 9) that hold a tile with the **basement** flag. So the price
is 2000 per basement column, from the map as it was at the start of the game: later damage does
not change it. (The audit had this as "building-part tiles"; the byte read is the scenery
type's basement flag, at +0x20 of the 0x34-byte scenery record `0x153068`.)

**Buying** (`0x66780`, result switch `0x66B99`): every refusal has the title "No Sale" (37.336),
checked in this order:

1. the building is below 10% intact (`0x70B70`): "Unable to buy base as building destroyed."
   (24.37);
2. the building is not for sale: "The owner does not wish to sell this building." (24.5);
3. 16 bases already: "Planning permission refused for this building." (24.4);
4. the price is not less than the balance: "Not enough money to buy this building." (24.3).

Otherwise the price is paid and the new base named.

OpenApoc: the price was the bounding box, min(w, 8) x min(h, 8) x 2000, and the only check was
a balance of at least the price. `Base::getPurchasePrice` now counts the basement columns of the
city's initial tiles and `Base::canPurchase` makes the four checks in the original's order; the
buy screen shows the matching text. What the purchase does to the previous owner's vehicles and
people is OpenApoc's own (they move to another of the owner's buildings) and was not compared.

## 6. Deliveries

### Purchases

**Where the goods leave from** (`0x915E0`). Among the seller's buildings, the nearest factory
(functions 21-27: Appliances, Arms, Robot, Car, Flyer, Large Flyer and Construction Factory);
when the seller has no factory, its nearest other building. Distance is the squared distance
between building centres, each centre (first + last) / 2 on each axis; on a tie the first
building in the list wins. Any factory beats any other building, however far. The same building
is used for bought craft (`0x91450`).

**Who carries them** (`0x911E0`). The seller's own Airtrans, created in that building and sent to
the base at once. An Airtrans of the seller still in that building, ordered to the same base and
with room for one more item, is filled first, so one order of several rows can share a truck.
Load per truck = (free space / item size) x units per item. On arrival the goods are added
without a storage check and the truck is removed. Transtellar takes no part. Goods whose seller is
X-COM or the aliens go straight into the stores.

**Refunds.** The original cannot always create the truck: its city has 80 vehicle records and a
256-entry cargo list, and a truck needs a landing spot and a route. When it cannot, the rest of
the row is refunded (price x remainder / units per item) and, after the screen closes, the game
shows "Industrial Action" (22.71) with 22.72. A bought craft needs 10 free records of the 80 and
a route (a road route for a road vehicle); when one cannot be made, every craft not yet bought is
refunded and the game shows "Vehicle Licensing Problem" (22.73) with 22.74.

OpenApoc has no fixed vehicle table or cargo list and every building can launch a flyer, so of
those causes only one can happen: the seller has no building to deliver from. The fork now
takes the order in that case (OpenApoc refused it on the row with its own text, "Manufacturer has
no intact buildings in this city to deliver goods from.") and refunds it with the original's
message when the screen closes: `Organisation::purchase` returns false without charging or
touching the market stock. The record limits themselves are engine limits and are not copied.

**Fork, with CallExistingFerry off (the original's default):** the goods are put in the seller's
building nearest-factory-first (`Organisation::getPurchaseBuilding`, which used to pick a random
building) and `Building::updateCargo` creates an Airtrans owned by the seller there at once; it
vanishes once delivered. Before, the carrier was a Transtellar ferry. With CallExistingFerry on
(an OpenApoc option) a Transtellar ferry is still fetched as before. OpenApoc keeps its own
destroyed-building skip (a destroyed building is never chosen; the original would choose it and
then fail to launch), its cargo expiry (6 hours, refunded) and its "seized" cargo, which only
apply when a delivery is stuck and so do not arise with the original's carriers.

### Transfers

**Carriers** (`0xA1990`, pairs sorted by distance with `0xA1B30`, each applied by `0xA1B60`).
Goods (`0xA28C0`) and specimens (`0xA2CB0`) go on a Transtellar Airtrans created on the spot in
the source base's building, ordered to the destination base and leaving at once; a truck made
earlier in the same confirmation, still in the source base, going to the same base and with
room, is filled first. A new truck for specimens counts as 20 units of alien space (`0xA2E85`).
Pairs of bases are handled nearest first. The trucks come from nothing (no Transtellar stock or
park) and are removed on arrival (`0x5F5E0`, `0x91AF0`), where the goods are added without a
storage check: "Transferred goods have arrived: " (28.485) or the specimen text 28.513.

**Refusal while Transtellar is hostile** (row handler `0xA0A40`): when a row is raised on an item
tab or the alien tab and Transtellar's attitude to X-COM is -50 or less, the row is put back and
the game shows "Transtellar" (9.9) "This hostile organization refuses to carry out the requested
transfer." (25.27). People and craft are never refused: they travel on their own.

**Failures**: a truck that cannot be made (no free vehicle record of 80, no landing spot or route,
cargo list full) leaves that row's remainder at the source base, and after all pairs the game
shows "Industrial Action" (25.22) with 25.23. As for purchases, these come from the original's
fixed tables and do not arise in OpenApoc.

**Craft** (`0xA2B80`): the craft's home becomes the new base and it is ordered home at once,
whatever it is doing; only a craft already inside its new home is left alone.

**People** (`0xA2BC0`): the home changes and the lab or workshop assignment is cleared; someone
in another building walks (people tubes, a Transtellar taxi only as a fallback); someone in a
craft inside another building gets out and walks; someone in a craft out in the city only gets
the new home. How agents travel is in [vanilla-audit/city.md](vanilla-audit/city.md).

**Fork.** With CallExistingFerry off (the original's default) `Building::updateCargo` already
creates a Transtellar Airtrans in the source building at once, which vanishes once delivered, so
the carriers match. The transfer screen now refuses a goods or specimen row as it is raised when
every transport company is hostile (`Base::getHostileTransportCompany`), with the original's
title (the company's name) and text; it used to refuse the whole transfer on confirmation,
people and craft included. A transferred craft is sent to its new home whatever it is doing
(`Base::transferVehicle`); OpenApoc used to send it only when it was parked at its old home.
Not changed: OpenApoc's 6-hour cargo expiry and "No free transport" warning, which belong to
CallExistingFerry on (an OpenApoc option) or to a delivery that cannot start. The threshold is
the same: OpenApoc's Hostile relation is an attitude of -50 or less
([organisations-spec.md](organisations-spec.md) section 0).

## 7. Vehicle equipment

The screen (`0x738F0`) works on a craft standing in any X-COM base's building, using that base's
stores (`0x76370`); with no base the stores list is empty and nothing can be taken off. The list
shows an item when the base holds more than 0 and the item is for the craft's kind (air, road
or both). OpenApoc matches.

**Slots** (8-byte records: x, y, w, h, type, fixed). Engine and weapon slots are fixed: an item
fits when it has the slot's type and is no wider and no taller than the slot, and it is placed at
the slot's origin whatever cell it was dropped on. General slots are 1x1 cells: the item must
cover only free general cells. Fixed slots of one type are never adjacent in the 24 layouts
(`0x12A31C`), so no item spans two. OpenApoc tested the item's rectangle from the drop cell
in every slot, so a drop low in a large slot was refused; `Vehicle::canAddEquipment` now applies
the fixed-slot rule to engine and weapon slots.

**Loading** (equip). The item takes min(capacity, the base's stock of its ammunition) from the
base, silently. OpenApoc's `VEquipment::equipFromBase` loads the same but raised its "not enough
ammo/fuel" event when the stock ran out; it now loads without it. Taking an item off puts its
loaded ammunition back (for engines the original keeps fuel x 1000 and returns fuel / 1000,
rounded down; OpenApoc keeps an engine's fuel in whole stores units, which gives the same).

**Passenger module.** Cannot be taken off while the passengers would not fit: "Equipment in use"
(19.15) "Passenger module cannot be removed as it is currently in use." (20.15). OpenApoc
matches; its title was upper case.

**Alien items.** Clicking an unresearched alien item in the stores shows "Alien artifact" (19.17)
"You must research Alien technology before you can use it." (20.17) and the item is not picked
up (`0x73C8E`). OpenApoc let it be picked up and refused only the drop; it now refuses the pick-up.

Original bug, not copied: alien weapons with no ammunition item (vehicle items 6, 7, 8 and 18)
read and write one of the base's agent equipment counts (slot 86) when equipped or taken off.

## 8. The first base

At new game (`0x15620`) the original picks a random building index (0 to count - 1), walks
forward from it (wrapping round) to the first building for sale, and keeps it when its layout
(`0xE0EE8`, layout = building index mod 16) has at least 20 non-empty cells (corridor or lift)
and its bounds satisfy x1 - x0 >= 3 and y1 - y0 >= 3. The bounds are inclusive, so the building
must be **at least 4 tiles wide each way**. Otherwise it draws again. The walk means a site after
a long run of buildings not for sale is likelier than one right after another site. Then the
building is handed to X-COM, the access lift and the starting facilities are placed and the
starting stores set (the lift and the stores already matching in OpenApoc; the facilities below).

**The starting facilities** (`0x157B0`). The 13 facilities of list `0xE3504` are placed in the
list's order: Vehicle Repair Bay, 3 Living Quarters, 2 Stores, Medical Bay, Biochemistry Lab,
Quantum Physics Lab, Alien Containment, Workshop, Training Area, Psi-Gym (facility types 25, 17,
17, 17, 18, 18, 20, 26, 28, 30, 32, 21, 22). The base grid then holds only corridor tiles (values
1 to 15, the corridor's shape) and the lift (16). For each facility, up to 100 tries:

1. a row r = `random(7)`;
2. from row r down to row 7: a column c = `random(7)`, then the first tile at or right of c in
   that row that is a corridor with nothing on it. A small facility is put there. The large one
   (only the Repair Bay is 2x2) is put there when that tile and the ones right, below and
   below-right are all free corridors; otherwise the row is given up and the next row tried
   (with a new random column). A row with no free corridor right of c is given up too;
3. when no row took it, the next try.

After 100 tries the facility is left out; nothing is undone. So the Repair Bay, placed first on
an empty layout, nearly always fits, and a tile at the right of a gap is likelier than one at its
left.

Original bug, not copied: the 2x2 test has no bounds check (it tests the row - 1 and the column
- 1 against 8, which always passes). A Repair Bay at column 7 of rows 0 to 5 would also take
column 7 of the next row and column 0 of the next two rows, when those are free corridors; below
that it reads the second grid after the base's, which is all zero, and fails. OpenApoc keeps
the facility inside the grid.

OpenApoc placed the facilities in the order of their names (the Repair Bay second to last), each
on a tile drawn uniformly among the free ones. When the Repair Bay found no 2x2 space left it
undid the whole base and started again, which logged a "destroyFacility ... OutOfBounds" warning
for every empty tile (52 at a typical new game) and would have looped for ever on a layout with
no 2x2 space. `Base::startingBase` now places them as the original (base.cpp). Test:
`tests/test_og_starting_base.cpp`.

OpenApoc picked uniformly among all buildings with a base layout, so it could start in sites the
original never uses (Warehouse Three on map 1; Warehouses Two, Six and Nine on map 2; Warehouses
Eight and Ten on map 5, per [vanilla-audit/data.md](vanilla-audit/data.md) 2.10).
`GameState::fillPlayerStartingProperty` now draws as the original, over the city's buildings in
the map file's order, with `Base::canBeFirstBase` as the test.
