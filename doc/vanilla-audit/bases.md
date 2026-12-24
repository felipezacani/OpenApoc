# Bases and base management: original (UFO2P GOG) vs OpenApoc

Binary: `UFO2P_GOG.elf` (GOG city program). Addresses are virtual addresses in that ELF.
OpenApoc: fork master at 400d4878. String `G.N` = group G, index N of the getter `0x63800`.

Already covered by the doc/ specs and not redone here: weekly wages and upkeep, repair (12/hour per
bay), craft rearm/refuel at base (`0x5E690`), agent clip rearm (`0x87B70`), healing and training
rates, the facility completed pop-up (`0x6BC00`), base defence triggers (UFO deposit,
organisation raid), base defence outcome and loss of the last base (`0xB3DE0`, `0x60BD0`), the
"No Alien Containment" Destroy loop fix, and the research rules including lab skill sums.

Data settled on the way (useful for the map): the base record array starts at `0xD942E`, 16 slots
of 0x2BE bytes (+0 building, +2 name, +0x15 in use, +0x16 8x8 tile types, +0x56 8x8 build days,
+0x96 vehicle equipment u16[49], +0xF8 agent equipment u16[87], +0x1A6 vehicle ammo u16[59],
+0x21C aliens u16[30] (ids 0..14 alive, 15..29 dead), +0x2BC "known to the aliens"). Facility type
table `0xDC010`, 34 x 16 bytes: types 0..15 are corridor shapes, 16 the lift, 17 Living Quarters,
18 Stores, 19 Cells, 20 Medical, 21 Training, 22 Psi, 23 Security, 24 Adv. Security, 25 Repair,
26 Bio lab, 27 Adv. Bio, 28 QP lab, 29 Adv. QP, 30 Alien Containment, 31 Adv. AC, 32 Workshop,
33 Adv. Workshop. +0 cost, +5 size, +6 build days, +8 weekly cost, +0xA capacity, +0xD "in the
build list".

## 1. Summary table

| # | Feature | OpenApoc status | Impact | Effort | Confidence |
|---|---|---|---|---|---|
| 1 | Lab / workshop count limit per base (6 small, 4 large, "Regulation 44(1)(e)") | missing | medium | S | high |
| 2 | Manufacturing halts when stores are full | missing | medium | S | high |
| 3 | Alien containment space exceeded on arrival (Destroy / Alien Containment dialog) | missing | medium | M | high |
| 4 | Stores usage counts goods in transit to the base | partial (inventory only) | low-medium | S | medium |
| 5 | Alien containment sizes: live Psimorph, dead Multiworm | wrong | low | S | high |
| 6 | Base loss with other bases left: rehome away craft and agents, cancel transfers and orders | partial (not traced fully) | low-medium | M | medium |
| 7 | Buying a base: price formula | wrong (approximation) | low | S | high |
| 8 | Buying a base: refuse a building below 10% intact | missing | low | S | high |
| 9 | Buying a base: 16-base cap | missing (moot, at most 8 sites) | low | S | high |
| 10 | First base: building at least 4x4 with a layout of at least 20 tiles | partial (any site) | low | S | high |
| 11 | Destroy refusal texts ("Can't destroy: ... lab in use.", "Facility in use") | wrong (generic text) | low | S | high |
| 12 | Alien Containment button with no aliens: "not in use" message | wrong (invented "does not exist" text) | low | S | high |
| 13 | Manufacturing order-time "not enough storage space" (37.254-37.256) | not checked | low | S | low |
| 14 | Base sites (which buildings, per difficulty) and their 8x8 layouts | correct | - | - | high |
| 15 | Facility data: cost, size, build days, weekly cost, capacity | correct (repair bay capacity handled as a rate, see spec) | - | - | high |
| 16 | Which facilities can be built (Cells and the Advanced types never) | correct | - | - | high |
| 17 | Placement: corridor tiles only, size-2 on four corridor tiles, no adjacency rule | correct | - | - | high |
| 18 | Construction funds check, build days shown on tile, daily countdown | correct | - | - | high |
| 19 | Destroy: capacity checks (quarters, stores, containment, labs in use) and refund cost x days left / build days | correct | - | - | high |
| 20 | Starting base: 13 facilities (Repair, 3 LQ, 2 Stores, Medical, Bio, QP, AC, Workshop, Training, Psi) | correct | - | - | high |
| 21 | Hiring: free quarters slot and remaining funds >= one week's wage; wage charged at confirm; firing free | correct | - | - | high |
| 22 | Base screen buttons (equip vehicle/agent, hire, buy/sell, transfer needs 2 bases, research, containment) | correct apart from #12 | - | - | high |
| 23 | Facility info panel: capacity and usage % | correct | - | - | medium |
| 24 | Manufacturing: engineer skill sum per hour, cost charged per unit, halt on funds, craft need a free vehicle record | correct (except #2) | - | - | high |
| 25 | Buy/sell: funds, storage and hostile-supplier limits; sell price = current price | correct | - | - | high |
| 26 | Buy/sell delivery logistics (supplier building nearest the base, reuse of a parked supplier truck, "Industrial action" refund, "Vehicle Licensing Problem") | not checked in detail | low | M | low |
| 27 | Transfers between bases: limits and messages (25.16-25.27) | correct as far as checked; time and transport not compared | low | - | low |
| 28 | Vehicle equipment screen: passenger module and alien-tech rules; equipping only at a base | correct as far as checked | - | - | medium |
| 29 | Vehicle storage per base | correct (no per-base cap in either; the original's limit is the global 80-record vehicle table) | - | - | medium |
| 30 | Base defence battle, loss of the last base | documented (organisations-spec, first-infestation-spec, game-sequence-spec) | - | - | - |

## 2. Gaps

### 2.1 Lab and workshop count limit (missing)

Original: the facility pick routine (`0x690F0`) counts the base's labs and workshops before it
lets the player place one. Small ones (Bio lab, QP lab, Workshop; types 26, 28, 32) are capped at
6 together and large ones (types 27, 29, 33) at 4 together. Over the cap it shows "Building
Regulations" (37.358) with "Regulation 44(1)(e)..." (37.359) and refuses.

OpenApoc: `Base::canBuildFacility` (game/state/city/base.cpp:256) checks bounds, corridors,
occupation and money only. grep for "Regulation" and for a lab count in game/ finds nothing.
The Advanced types are never in the build list in either game, so in practice the cap that
matters is 6 small labs and workshops per base.

How I know: decompile of `0x690F0` and the strings at those indices.

**Fixed** (commit "Bases: Cap labs and workshops at 6 small and 4 large"). Checked again: the
count reads the base's tile grid, where a size-2 facility marks only its top-left tile with its
type, so it counts facilities, under construction included. Rule in
[bases-spec.md](../bases-spec.md) section 2. Test: `tests/test_og_lab_cap.cpp`.

### 2.2 Manufacturing does not halt when stores are full (missing)

Original: the hourly workshop step (`0xABEC0`, orders at `0x141668`, 16-byte records) checks,
before each next unit, first that the balance is greater than the unit cost (else "insufficient
funds" 37.362/37.363 with 37.366, order cancelled, game paused), then that the base still has
storage space for the item (`0xAA5F0`). With no space it halts with 37.364/37.365 and cancels the
order. Only then is the cost charged. Craft need a free vehicle record (`0x34FE0` / `0x5D1B0`)
or progress stalls.

OpenApoc: game/state/city/research.cpp:496-535 puts the finished item into inventory, and
563-565 charges the next unit on funds only. There is no storage check in the manufacturing path
(grep for getCapacityUsed / Stores in research.cpp: none), so stores can be overfilled without
limit.

How I know: decompile of `0xABEC0` and `0xAA5F0`; OpenApoc read and grepped.

**Fixed** (commit "Workshops: Stop manufacturing when the stores are full"). Checked again, with
two details the audit left out: the finished unit is stored without a check (the check is for
the *next* unit), and the funds test is strict (a balance equal to the cost halts). The
order-time check (open question 1) refuses an order whose first unit does not fit; now in
OpenApoc's research select screen too. Rule in [bases-spec.md](../bases-spec.md) section 3.
Test: `tests/test_og_workshop_storage.cpp`.

### 2.3 Alien containment space exceeded on arrival (missing)

Original: when a craft unloads aliens at a base (`0x91AF0`):
- no containment at all: "No Alien Containment Facility" with Destroy / Keep on board (OpenApoc
  has this);
- containment present but the new aliens do not fit: "Alien Containment space exceeded" (25.20)
  with Destroy (aliens lost) or Alien Containment (opens the containment screen `0xBD760`, where
  the player can destroy specimens; what the screen does if the player leaves still over
  capacity was not checked);
- otherwise the aliens are added.

OpenApoc: game/state/city/vehicle.cpp:1749-1770 only checks that containment exists, then adds
all aliens. The over-capacity check exists only when closing the containment screen
(game/ui/base/aliencontainmentscreen.cpp ~85-125), so overflow is stored silently until the
player happens to open that screen. Base defence loot (game/state/battle/battle.cpp:3194-3230)
also only checks that the facility exists.

How I know: decompile of `0x91AF0` and `0xBD760`; string 25.20; OpenApoc read.

**Fixed** (commit "Bases: Ask what to do with specimens that overfill the containment").
Checked again: the containment screen clamps the kept specimens to the capacity and, on leaving
with new specimens, asks "Confirm Alien Containment Orders" (Yes stores what is kept, No stays),
so the open point above is settled: the base cannot stay over capacity. Base defence loot goes
through the same routine (called at `0xB2B83`). Rule in [bases-spec.md](../bases-spec.md)
section 1. Test: `tests/test_og_containment_overflow.cpp` (the pop-up itself not seen in play).

### 2.4 Stores usage ignores goods in transit (partial)

Original: stores usage (`0x5EEA0`) sums vehicle equipment x size, agent equipment x size (clips
integer-divided by their capacity), vehicle ammo x size, and also the cargo on supplier vehicles
(vehicle type 14) whose standing order targets this base. So purchases on their way count
against the space, and the buy screen (`0x8ECA0`) cannot overbook. Free space is `0x5F230`
(capacity `0x5F110` minus usage).

OpenApoc: `Base::getCapacityUsed` Stores case (game/state/city/base.cpp:564) counts inventory
only, so two quick purchases before delivery can overfill the stores.

How I know: decompile of `0x5EEA0`. Medium confidence on the exact transit test (type 14 and the
order target field); the inventory part is certain.

**Fixed** (commit "Bases: Count goods in transit against the stores"). Checked again in the
disassembly (`0x5EFD0`-`0x5F009`): a vehicle record in use, of type 14 (Airtrans), with standing
order 0 (go to building) whose target is the base's building; its cargo entries are counted by
kind. Rule in [bases-spec.md](../bases-spec.md) section 4. Test:
`tests/test_og_stores_in_transit.cpp`.

Found on the way (not in the table above): the original divides a clip's rounds by its capacity
with integer division, so a part clip takes no space; OpenApoc rounded up. **Fixed** (commit
"Bases: A part clip takes no stores space"). Test: `tests/test_og_stores_clips.cpp`.

### 2.5 Alien containment sizes (wrong)

Original: size table `0xDEF0D`, indexed by alien id % 15, alive and dead alike:
2 1 5 1 2 1 1 1 1 12 12 20 1 1 20. The one exception is the dead Multiworm, which takes 1
(5 - 4). The table is only read (`0x5F2C7`, `0x731AF`, `0x91CA9`, `0x9F59F`, `0xBE02C`).

OpenApoc: tools/extractors/extract_agent_types.cpp hard-codes the values. Two differ: Multiworm
dead 5 (line ~1170, original 1) and Psimorph live 5 (line ~1182, original 12; dead 12 matches).
All the others match.

How I know: table dump, the readers above, extractor read.

**Fixed** (commit "Extractor: Read alien containment sizes from the original's table"). The
extractor reads the table and gives the dead Multiworm 1; rule in
[bases-spec.md](../bases-spec.md) section 1. Test: `tests/test_og_containment_sizes.cpp`.

### 2.6 Base loss when other bases remain (partial)

Original: `0xB3DE0` gives the building back (owner byte +0xC8 set to 2, the Government; +0xC9
cleared), counts the base off and, if any base remains:
- clears the transfer queue entries that involve the base (table `0xDE2B1`, 99 x 10 bytes);
- cancels manufacturing orders at the base (order table `0x141668`);
- rehomes every X-COM vehicle and every agent whose home is this base to the next base in use,
  round robin (`0xB3F60`).

OpenApoc: `Base::die` (game/state/city/base.cpp:81) refunds or reroutes cargo, kills the agents
and vehicles inside, collapses the building and erases the base. I did not find a rehoming of
craft and agents that are away (their homeBuilding keeps pointing at the lost building), and
the labs of the lost base are not removed from state.research.labs in that function. Not traced
further; marked partial with medium confidence.

Corrected 2026-12-24 (city lane): the table at `0xDE2B1` is the research topic table (+1 base,
+2 lab), not a transfer queue: the routine unassigns the base's research and keeps its progress;
it does not touch transfers. It kills nobody and leaves the building standing. **Fixed** on the
fork: "City: Lose a base as the original does" (doc/city-rules-spec.md 3).

### 2.7 Buying a base (price and checks)

Original (`0x66460` screen, `0x66780` buy, `0x67550` create):
- A building is for sale (+0xB6) when it is Government-owned with function Slums or Warehouse
  (set at `0x14DDB`).
- Price = 2000 x the number of building tiles inside an 8x8 window centred on the building
  (+0xBA, set at `0x66C70`).
- Checks, in order, all titled "No Sale" (37.336): building below 10% intact (`0x70B70`):
  "Unable to buy base as building destroyed." (24.37); not for sale: "The owner does not wish to
  sell this building." (24.5); 16 bases already: "Planning permission refused for this
  building." (24.4); price must be strictly less than the balance (24.3).

OpenApoc (game/ui/city/basebuyscreen.cpp:31): price = min(w,8) x min(h,8) x COST_PER_TILE, the
bounding box rather than the tile count; only check is balance >= price (line 77; message line
158). The site list itself and the layouts match the original exactly
(data/difficulty*_patch/gamestate/buildings.xml vs table `0xE0EE8`, layout = building index %
16).

**Fixed** (commit "City: Buy a base at the original's price and with its refusals"). Checked
again: the price counts columns that hold a tile with the *basement* flag (scenery record
+0x20), not building-part tiles, and it is computed once at new game. Rule in
[bases-spec.md](../bases-spec.md) section 5. Test: `tests/test_og_base_purchase.cpp`.

### 2.8 First base choice

Original (`0x15620`): a random for-sale building whose bounding box is at least 4x4 and whose
layout has at least 20 tiles; then the 13 starting facilities are dropped on random corridor
tiles (list `0xE3504`), and the starting stores are set (`0xE351E`).

OpenApoc (game/state/gamestate.cpp:1013-1040): any building with a base layout. The starting
facilities, vehicles and stores match.

**Fixed** (commit "New game: Start in a site as large as the original requires"). Checked again:
"at least 4x4" is right (x1 - x0 >= 3 with inclusive bounds); the draw walks forward from a
random building to the next site. Rule in [bases-spec.md](../bases-spec.md) section 8. Test:
`tests/test_og_first_base.cpp` (map 1 excludes Warehouse Three only).

### 2.9 Texts (low)

- Destroy refusal: original 37.367/37.368/37.369 ("Can't destroy: Biochemistry lab in use." and
  the QP lab and workshop versions) under "Facility in use" (37.370) (`0x69C80`). OpenApoc:
  "Cannot demolish this facility." (game/ui/base/basescreen.cpp:443).
- Alien Containment button with no aliens: original "Alien Containment is not in use at this
  base." (37.394/37.395), shown whenever the base holds no aliens (`0x67930`). OpenApoc shows
  "Alien Containment does not exist at this base." (basescreen.cpp:135), a text the original
  does not have.
- Original quirk: a Living Quarters still under construction is not counted, so destroying an
  unfinished one can be refused when the finished ones are full. OpenApoc always allows it. Not
  worth copying.

**Fixed** (commit "Bases: Use the original's destroy refusal and containment texts"). Checked
again: the original also has its own refusal texts for living quarters, stores and containment
(37.9, 37.13, 37.29, 37.33), now used too. The containment button opens the screen when the
base holds specimens even with no facility. Rules in [bases-spec.md](../bases-spec.md) sections
1 and 2. Test: `tests/test_og_containment_empty.cpp` (the texts themselves are not tested).

### 2.10 Destroying a lab left its lab behind (OpenApoc bug)

Not an original rule, found by the city lane while reading `Base::destroyFacility`: it cleared
the facility's lab reference before erasing the lab by that reference's id, so the erase removed
nothing and the lab stayed in `state.research.labs` with its list of assigned staff. Upstream has
the same code. **Fixed** (commit "Bases: Destroying a lab removes its lab"): the lab is erased
first and its staff list is cleared, as `Base::die` already did. Test:
`tests/test_og_destroy_lab.cpp`.

## 3. Open questions

1. The order-time check in the workshop screen ("You do not have enough: Storage Space",
   37.254-37.256, near `0xA6ABA`) was seen but not compared with OpenApoc's manufacture
   screen. **Settled:** see 2.2; `0xAAD30` computes the units the base can afford
   and store, and a zero refuses the order.
2. Buy/sell delivery: the original picks the supplier's building nearest the base (factories,
   functions 21-27, first), reuses a parked supplier truck with room, otherwise creates one, and
   refunds with "Industrial action" when it cannot. OpenApoc has its own ferry logic; not
   compared.
   **Settled and fixed** (commit "Purchases: Deliver from the seller's nearest factory in its own
   Airtrans"): confirmed, with the details in [bases-spec.md](../bases-spec.md) section 6. The
   supplier truck is created at once at the supplier building, never fetched. The refunds come
   from the original's fixed vehicle and cargo tables, except a seller with no building, the only
   case OpenApoc can hit.
3. Transfers: limits and messages match; the transport (Transtellar) and travel time were not
   compared.
   **Settled and fixed** (commit "Transfers: Refuse goods as the row is raised and recall
   transferred craft"): the original creates the Transtellar truck at the source base at once
   (OpenApoc does the same with CallExistingFerry off, the default since the options lane), so the
   travel time is the flight from the source base. Two differences fixed: the hostility refusal
   (per row, goods and specimens only) and the recall of a craft that is away. See
   [bases-spec.md](../bases-spec.md) section 6.
4. Base loss (2.6): does OpenApoc rehome craft that are away from a lost base anywhere else (for
   example in Vehicle::die or a mission)? Not found, not proven absent.
5. The second alien count at base +0x258 is always 0 in play; its purpose is unknown.
6. The vehicle equipment screen `0x738F0` was only skimmed (it finds the vehicle's base by its
   current building `+0x10A`); the slot and size rules were not compared beyond the two rules
   already in OpenApoc.
   **Settled and fixed** (commit "Vehicle equipment: Whole engine and weapon slots, no pick-up
   of alien items"): engine and weapon slots take any item of their type that is no larger,
   placed at the slot origin; unresearched alien items cannot be picked up; equipping raises no
   ammunition message. The rest matches. See [bases-spec.md](../bases-spec.md) section 7.
