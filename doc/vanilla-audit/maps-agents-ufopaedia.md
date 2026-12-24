# Battle maps, agents and the Ufopaedia: original vs OpenApoc

Reference build is GOG (UFO2P_GOG / TACP_GOG ELF images). Addresses are virtual addresses in those images.
All checks were read-only.
Who takes part in a battle, map size and deployment are in first-infestation-spec.md and are not repeated here.
Training, healing and the training texts are in screens-and-periodic-steps-spec section 5. Ufopaedia unlock rules are in game-sequence-spec section 11.

## 1. Summary table

| # | Feature | OpenApoc status | Impact | Effort | Confidence |
|---|---|---|---|---|---|
| M2 | Alien dimension building maps add the 59ALIEN1 / 60ALIEN2 filler sectors | missing | high | M | high |
| M6 | Base defence map is cropped to the occupied part of the base, at most 36 chunks | wrong | medium | M | medium |
| A1 | Stamina at hire for X-COM human / hybrid / android | wrong (half) | medium | S | high |
| A2 | Promotion rules at battle end | partial (6 differences) | medium | S | high |
| A3 | Commendation points: a kill adds the victim's value, not 1 (documented but still wrong) | wrong | medium | S | high |
| M3 | Alien dimension: placed 2x2 sectors close the map edges they touch to entry | missing | medium | M | medium |
| M4 | Power Station buildings use the Space Port map | wrong | medium | S | high |
| M1 | Sector placement algorithm (mandatory by size, optional random, gaps allowed) | partial (own algorithm) | low-medium | M | high |
| A1b | Human strength at hire 40..55 | wrong (40..60) | low | S | high |
| A4 | Service record "Improvement" percentage | **Fixed** (agent-screens-spec section 1) | low | S | high |
| A5 | Stat bars (1 px per point, three segments) | correct (close enough) | low | - | medium |
| A6 | Encumbered speed formula | correct | - | - | high |
| A6b | Cannot move when weight > 4 x strength (OpenApoc rule) | **Fixed** (no such rule in the original; agent-screens-spec section 2) | low | S | medium |
| U1 | Ufopaedia entry set | correct (only never-unlocked entries absent) | - | - | high |
| U1b | Bio-Transport Module (V32) visible from the start | **Fixed** (ufopaedia-spec section 4) | low | S | high |
| U2 | Section order and entry order | **Fixed** (ufopaedia-spec sections 1-2) | low | S | high |
| U3a | Vehicle, facility, organisation stat pages | **Fixed** (line heights; ufopaedia-spec section 3) | - | - | high |
| U3b | Vehicle equipment pages: Teleports / Dimension shifts lines | **Fixed** (ufopaedia-spec section 3.2) | low | S | high |
| U3c | Armour pages: Weight and Protection | **Fixed** (ufopaedia-spec section 3.3) | low-medium | S | high |
| U3d | Building pages: "Alien infiltration potential" | **Fixed** (ufopaedia-spec section 3.5) | low-medium | S | high |
| M5 | UFO crash map per UFO type | correct | - | - | high |
| M7 | Map codes 0xE6..0xED turned into units by TACP | settled: base defence only, as OpenApoc; turret weapons fixed | - | - | high |
| - | Lighting, destructible terrain, civilian and staff placement | not checked | - | - | - |
| - | Memorial, auto-equip and templates | checked (agent-screens-spec sections 3-4): no memorial in the original; templates are an OpenApoc extra | - | - | high |
| - | Assign screen: names change colour, no boxes (#1201) | **Fixed** (agent-screens-spec section 5) | low | S | high |
| - | Equipment screen slots and item panel | **Fixed** (agent-screens-spec section 6) | low | S | high |

## 2. Gaps in detail

### M2. Alien dimension building maps lack their filler sectors (high)

Original:
- The map builder (UFO2P `0xB0F70`) loads the building's own sectors and then, for the alien buildings, also loads the sectors of a shared filler map (code at `0xB0FB1`-`0xB0FED`).
  - Incubator, Sleeping chamber, Organ, Maintenance (map numbers 39, 43, 44, 47) add `60ALIEN2` (name at `0xD3F8C`): 15 sectors, all 1x1 except one 1x2, each 0..1 copies.
  - Spawning, Food, Megapod, Farm, Control chamber (40, 41, 42, 45, 46) add `59ALIEN1` (name at `0xD3F98`): 16 sectors, 1x1, each 0..1 copies.
- The alien maps' own sectors are one mandatory 2x2 and two mandatory 1x1 (6 chunks). The size table at `0xDFFBC` gives 3x3x1 for all three sizes, so the fillers supply the remaining 3 chunks.
- I checked from the SDT files that, with the fillers, every alien map has capacity 22 for 9 needed chunks.

OpenApoc:
- The extractor has no reference to 59ALIEN1 or 60ALIEN2 (grepped tools/ and data/ for "59alien", "60alien" and "alien1"/"alien2").
- At 3x3 the map cannot be completed from 6 chunks of sectors, so `BattleMap::createBattle` falls back (warning "Failed to build map {0} at the original's size", `game/state/rules/battle/battlemap.cpp:1613`) to its own size (max_battle_size 3x2x1). The alien missions are therefore played on a smaller 3x2 map made only of the building's own 3 sectors, with none of the filler rooms.

Fix: extract the 59/60 sectors (they use their own tileset, so each alien map needs them added as extra sectors) and add them to the alien maps.

**Fixed** (commit "Extractor: alien dimension maps take their filler sectors"): checked again 2026-12-24 at `0xB0FB1`-`0xB0FED`; the claims hold, with one correction: the filler maps have no tile set of their own (no `BUILDING.DAT` or `MAPUNITS`), so their sectors use the building's tiles. Rule in [battle-maps-spec.md](../battle-maps-spec.md) section 4.

### M6. Base defence map extent (medium, confidence medium)

Original (`0xB4590`, with `0xB48D0` computing the extent):
- From the base's 8x8 grid (base record `0xD942E` + base x 0x15F), it finds the bounding box of the tiles that are in use (byte +0xB of each grid cell non-zero).
- The map is that bounding box, one level high. While the area is more than 36 chunks (0x24), it removes one row or column from the longer side; the origin stays at the top-left of the box, so the far side is cut.
- Each cell's sector comes from +0x16 of the cell. When the cell's +0x56 flag is set (I take this to be "under construction"; not confirmed), facility sectors below 0x22 become sector 0x22 or 0x23 depending on a flag in the facility table at `0xDC015`.

OpenApoc (`BattleMap::generateBase`, `battlemap.cpp:1035-1090`):
- The map is always the full 8x8 (`battlemap.cpp:1060`), with corridor and earth sectors filling empty cells.
- Facilities still being built are skipped and leave the corridor or earth sector in place (`battlemap.cpp:1076`).

Effect: in the original a base defence is fought only over the used part of the base, at most 36 chunks (e.g. 6x6), and a large base is cut on its far side. OpenApoc always plays the whole 8x8 grid. I did not check what sectors 0x22 / 0x23 look like.

**Fixed** (commit "Base defence: the map is the used part of the base"): checked again 2026-12-24. Corrections: the in-use test and the sector are the same byte (base record +0x16 + cell); the map keeps the whole bounding box's size and only the filled cells are cut to 36, so the cut part stays empty; sectors 0x22 / 0x23 (34 / 35) are the 1x1 and 2x2 construction sites, chosen by the facility's size. Rule in [battle-maps-spec.md](../battle-maps-spec.md) section 7.

### A1. Hire stats (stamina medium; strength low)

Original: each stat is base + random(range) from the agent type table at `0xF3ED0` (0x6A bytes per type; human = type 0, android = 14, hybrid = 15), applied in staff creation `0x79350`. Stamina is stored at twice the value shown.

| Type | Original stored stamina | Shown | OpenApoc xml | OpenApoc shown |
|---|---|---|---|---|
| Human | 80..120 | 40..60 | 40..60 | 20..30 |
| Hybrid | 100..140 | 50..70 | 50..70 | 25..35 |
| Android | 120..170 | 60..85 | 60..85 | 30..42 |

OpenApoc:
- `data/common_patch/gamestate/agent_types.xml:462/474` (human), `:707/719`, `:907/917` hold the original's displayed values.
- Agent creation multiplies by 10 (`game/state/shared/agent.cpp:127`), and the display divides by 20 (`game/state/rules/agenttype.h:88`).
- Agent types that come from the extractor (for example the Corporate Hood) carry the raw stored values (minimum 80), which confirms that the hand-filled X-COM values are on the wrong scale.

Result: X-COM agents have half the original's stamina, and the stamina training roll (`agent.cpp:1229`, against stamina / 10) is easier than it should be. Fix: double the six stamina values.

Human strength: original 40..55, OpenApoc 40..60 (`agent_types.xml:464/476`). All other ranges for the three types match, including bravery generated in steps of 10.

**Fixed** (commit "X-COM recruits get the original's stamina and strength"): checked again 2026-12-24 in `0xF3ED0` and `0x79350`; every screen already shows stamina halved through `getDisplayStaminaValue`, as the original's agent screen does, so only the patch changed. Rule in [extracted-data-spec.md](../extracted-data-spec.md) section 1.

### A2. Promotions (medium)

Original (TACP `0xB26F0`, run at battle end):
- Candidates are X-COM agents that are alive and conscious (unconscious units also count when scenario flag `0x1ED32C` is 1; its meaning was not found).
- They are taken from the highest battle kill score down to a score of 5; units scoring below 5 are never promoted. The score is the sum of the victims' unit values (unit +0x42).
- The rank counts are those of the whole X-COM roster, filled by UFO2P at `0xB0E0F`. TACP adds 1 to the new rank's count after each promotion, so later checks in the same battle see the new numbers.
- Rules:
  - Rookie to Squaddie: score > 8.
  - Squaddie to Squad Leader: squaddies / (squad leaders + 1) + rookies > 4.
  - Squad Leader to Sergeant: squad leaders / (sergeants + 1) > 3.
  - Sergeant to Captain and Captain to Colonel: ratio > 2.
  - Colonel to Commander: no commander and more than one colonel.
- Each promotion adds 2 to the unit's value, which is saved back into the agent record (+0x38). Later kills of or by this agent are therefore worth more.
- At most 7 promotions per battle; the names are listed on the end screen.

OpenApoc (`game/state/battle/battle.cpp:3305-3385`):
- No minimum score for the higher ranks, so a squaddie with no kills can be promoted.
- Squaddie to Squad Leader uses (rookies + squaddies) / (squad leaders + 1) > 4.
- Squad Leader to Sergeant uses > 2 instead of > 3 (`battle.cpp:3351`).
- Rank counts are not updated during the loop.
- Unconscious units are not excluded.
- At most 5 promotions (`battle.cpp:3379/3384`).
- No +2 value per rank.

**Fixed**, the +2 value per rank in commit "Battle: Each rank adds 2 to a unit's value" (commit "Battle: Promote agents by the original's rules";
rule in [battle-end-spec.md](../battle-end-spec.md) section 9). Corrections: `0x1ED32C` is the
battle result (1 = won), so unconscious agents qualify after a win; the rank counts also drop by one
for each X-COM soldier killed in the battle (TACP `0x60080`). The commendation points of A3 are not
part of it.

### A3. Commendation points per kill (medium; documented but still wrong)

**Fixed** in the fork ("A kill adds the victim's value to the commendation points"); rule in
[screens-and-periodic-steps-spec.md](../screens-and-periodic-steps-spec.md) section 5. Correction:
the "+2 per rank" comes from promotions (each adds 2 to the unit's value); units made in battle
start at their type's value.

Original: on a kill, TACP `0x6024A`-`0x60269` adds 1 to the killer's kills (+0x3C) and adds the victim's unit value to both the battle score (+0x42) and the commendation points (+0x40). The value is the type table's +0 byte plus 2 per rank: 10 for humans; egg 4, brainsucker 4, multiworm 8, hyperworm 5, chrysalis 3, anthropod 10, skeletoid 14, spitter 8, popper 8, megaspawn 30, psimorph 30, queenspawn 50, micronoid 15. The medal thresholds (200 / 400 / 700 / 1000 / 1500 at UFO2P `0x86D02`) apply to these points.

OpenApoc: `Agent::incrementKillCount` does `victoryPoints++` (`game/state/shared/agent.cpp:1529`), so medals take about ten times as many kills. The battle score that drives promotion (combatRating, `battleunit.cpp:4962`) already uses the victim's score correctly.

### M3. Alien dimension entrances (medium, confidence medium)

Original: in sector placement (`0xB2170`), when the map is in the alien dimension (`0xD5060` non-zero) and the building function is not 9, placing a 2x2 sector clears the entrance bit for each map edge it touches (mask at `0x244570`: bit 0 when at y = 0, bit 1 at x = max, bit 2 at y = max, bit 3 at x = 0). The mask uses the same N=1, E=2, S=4, W=8 meaning OpenApoc uses. The side where the big room sits is then closed to the player's entry.

OpenApoc: the entrance mask comes only from the static `allow_entrance` per map (`battle.cpp:596`, `battlemap.cpp:1300`). Grepped for any per-sector change; none found.

**Fixed** (commit "Alien dimension: a big room closes the map edges it touches"): checked again 2026-12-24 in `0xB2170`. Correction: the building function 9 that is excluded is the Dimension Gate Generator (alien functions count from 0), whose map is a single 2x2 sector. Rule in [battle-maps-spec.md](../battle-maps-spec.md) section 6.

### M4. Building function to map (medium for Power Station)

Original: table at `0xDF8A2` (one u16 per function) gives the map number. OpenApoc (`tools/extractors/extract_buildings.cpp:120-160`) uses function - 1 as the index into `battleMapPaths` (`tools/extractors/extractors.cpp`), with substitutions.

- **Bug:** the substitution labelled "31 Space Ship" is `case 31:`, but index 31 is function 32, Power Station (`battleMapPaths[31]` = 32power). Every Power Station building (1 or 2 per city in CITYMAP1-5.BLD) gets the 08PORT map instead of 32POWER. Function 31 itself would get the placeholder entry, but no city has a function 31 building. Fix: `case 30:`.
- Functions 13, 17 and 29 get 11PARK / 20WATER / 11PARK where the original gives 12SHOPS / 18HYDRO / 28SLUMS. No city building has these functions (counted from the BLD files), so there is no effect in play.
- All functions that exist in the cities (1-12, 14, 15, 18-28, 30, 32, 33, 36) otherwise match, including Sensodrome = 50SENSO and Car Factory = 25FLYER. Alien buildings (39 + function) match. No data patch overrides battle_map (grepped data/ for BATTLEMAP_).

**Fixed** (commit "Extractor: Power Station battles use the Power Station map"): the substitution is on index 30. Checked again 2026-12-24 against `0xDF8A2`: the claims above hold, and no building of the five cities has function 13, 16, 17, 29, 31 or 34, so the other substitutions are left. Rule in [battle-maps-spec.md](../battle-maps-spec.md) section 1.

### M1. Sector placement (low-medium)

Original (`0xB0F70` driving `0xB1820`, `0xB1A00`, `0xB1AE0`, `0xB1C60`):
- Sector records come from the SDT files (size, minimum and maximum copies; up to 55 sectors).
- Mandatory phase: among the sectors that still need copies and fit, it picks one of the largest volume at random and places it.
- Placement: try a random origin first; if that fails, take the first origin that fits scanning x, then y, then z.
- Optional phase: it picks at random among sectors that still have copies; if one cannot be placed, it is removed. This continues until none is left. The map may keep empty chunks.
- Mandatory sectors that do not fit the map size are skipped (for example the 2x2x2 sectors of 02POLICE at the original's one-level sizes).

OpenApoc (`BattleMap::generateMap`, `battlemap.cpp:690` onward) uses its own algorithm. It requires a complete map (`isMapComplete`, `battlemap.cpp:934/1013/1019`), picks uniformly among all locations, and falls back to other sizes when it cannot complete a map. The layouts are statistically different: the original puts large rooms first and allows gaps. The fallback is what turns M2 into a smaller map.

**Fixed** (commit "Battle maps: place sectors by the original's rules"): checked again 2026-12-24 in `0xB0F70`, `0xB1820`, `0xB1A00` and `0xB1AE0`; the claims hold. Two details added: the mandatory phase ends at the first sector that cannot be placed, and the random pick among candidates favours the first one (a `random(n)` off-by-one, not copied). Rule in [battle-maps-spec.md](../battle-maps-spec.md) section 5.

### A4. Service record Improvement (low) - Fixed

**Fixed** 2026-12-24: see [agent-screens-spec.md](../agent-screens-spec.md), section 1. The
original's label is "Days service"; OpenApoc's was "Days In Service".

Original (`0x863F0`, string 29.17 near `0x86CF0`): the service record shows days of service, missions, kills, and "Improvement", which is the sum of current stats x 100 / sum of initial stats - 100, then the medals. OpenApoc's `AgentSheet::displayHistory` (`game/ui/general/agentsheet.cpp`) has no Improvement line, and no form contains such a label.

### U1b. Bio-Transport Module page (low) - Fixed

**Fixed** 2026-12-24: the page no longer needs research ([ufopaedia-spec.md](../ufopaedia-spec.md),
section 4).

Original: entry 151 (V32) starts with its visible flag set (initial table `0x1302C6` + 151 = 1; the BETA build has 0). OpenApoc's PAEDIAENTRY_BIO_TRANSPORT_MODULE requires RESEARCH_BIO-TRANSPORT_MODULE (`data/mods/base` gamestate ufopaedia entries).

Apart from this, the comparison script (`maps-agents-ufopaedia/scripts/paedia_cmp.py`) shows that OpenApoc lacks only the entries the original never unlocks: A-GEN, 21CELL-F, W28-W32, W38, W40, W53, W54 and PPL-GEN.

### U2. Ufopaedia order (low) - Fixed

**Fixed** 2026-12-24: see [ufopaedia-spec.md](../ufopaedia-spec.md), sections 1 and 2.
Correction: entries are shown in the order of their data index, not table order; the two differ
for the buildings (the Sensodrome and Car Factory records are at the end of the table but are
shown 9th and 24th).

Original section order (`0xF6114`): Organisations, Vehicles, Vehicle equipment, Equipment, Facilities, UFOs, Aliens, Alien buildings, Buildings. Entries within a section are in table order (aliens: Brainsucker Pod, Brainsucker, its autopsy, Egg, ...).

OpenApoc goes through its sections in std::map key order, which is alphabetical (`game/ui/ufopaedia/ufopaediacategoryview.cpp`, next/previous section). Its entries in `ufopaedia.xml` are listed alphabetically.

### U3b/c/d. Stat page lines (low) - Fixed

**Fixed** 2026-12-24: see [ufopaedia-spec.md](../ufopaedia-spec.md), section 3. Corrections to
the lines below and to U3a, found when re-reading the pages:

- U3a is not quite correct: the original starts the lines at y 72 (vehicles) or 80 (facilities,
  vehicle equipment, equipment) and at y 66 only on building pages; OpenApoc started every page
  at y 66, and its values ended at x 610 instead of 600.
- Vehicle and agent equipment pages: OpenApoc had a "Storage" line the original does not have.
- Vehicle equipment: the original's label is "Aliens Held" (OpenApoc: "Max Samples"); "Cloaks
  Craft" is a centred line without a value, like the two others. "Ammo capacity" is the maximum
  ammunition divided by a per-shot field that OpenApoc does not extract (2 for the Rendor Plasma
  Gun, 3 for the Plasma Multi-System, 1 for the rest); not fixed, see the spec, section 5.
- The Dimension Shifter page (text "NOT USED!") had no item linked, so it showed no lines.
- Armour: the original shows the set (total weight, then each piece's armour value), not one
  piece.

- Vehicle equipment (`0x8AAF0`): the original adds "Teleports" (37.190) and "Dimension shifts" (37.191) when the item has those abilities. OpenApoc has the flags (`vequipmenttype.h:92-93`) but does not show these lines.
- Armour (`0x8B750`): the original shows Weight and Protection for each armour piece. OpenApoc's equipment page has a not-implemented FIXME for armour (`ufopaediacategoryview.cpp:504`).
- Buildings (the stat code near the 48.8 use): when the building function's infiltration speed (`0xE0D48`) is not 0, the original shows "Alien infiltration potential: " followed by Very low .. Very high (strings 48.9-48.13, chosen by the speed). OpenApoc logs "Building not implemented yet" (`ufopaediacategoryview.cpp:530`). All 30 building entries in OpenApoc have data_type Building, so only the display code is missing.

## 3. Items checked and correct

- Vehicle, facility and organisation Ufopaedia pages (`0x8A420`, `0x8A900`, organisation page with balance, income, relation text, Alien Infiltration / 2): they match.
- UFO crash map per UFO type: the original's table `0xDF904` gives maps 51..58 for UFO types 2..9. OpenApoc's `battleMapPaths[48 + i]` (`tools/extractors/extract_vehicles.cpp:369-374`) gives the same.
- Encumbered speed (`0x87DD0`): speed x (S - W) / (S + W) with S = 16 x strength² and W = weight², minimum 10. OpenApoc's `Agent::updateSpeed` (`agent.cpp:821-840`) uses the same formula in its own speed units.
- Medal thresholds 200 / 400 / 700 / 1000 / 1500.
- Rookie to Squaddie, Sergeant to Captain, Captain to Colonel and Colonel to Commander rules (except the shared differences listed in A2).
- Stat bars (`0x874C0`): 1 pixel per point, starting at x 0x52 and clipped at 0xB8, drawn as initial / current / modified segments. Stamina is shown halved, bravery x10 and accuracy as 100 - stored. OpenApoc's scaled bars are close; low impact.

## 4. Open questions and things I did not get to

- **M7.** TACP `0x24390` scans a map buffer for bytes 0xE6..0xED and creates a unit of type 0x15 for each one, facing (byte - 0xE6). The SMP sector files of many city maps contain these values in their scenery byte (for example 05RESCUE, 08PORT, 10ASTRO, 32POWER). OpenApoc reads them as turrets only in base maps (`tools/extractors/extract_battlescape_map.cpp:610`). I did not settle which buffer TACP scans or what unit type 0x15 is, so whether city maps get turrets or other fixed units is open.
  **Settled 2026-12-24:** the scan runs only in a base defence (scenario type 2, caller `0x107ED`), so in city maps these values are ordinary scenery; unit kind 21 is the turret (agent type record 5), and the value - 0xE6 is the turret kind, not a facing. OpenApoc's base-only reading was right; its turret weapons and armour were not (second audit C2): **Fixed** (commit "Base turrets carry the original's weapons and armour"). Rule in [battle-maps-spec.md](../battle-maps-spec.md) section 3.
- **A6b.** OpenApoc forbids movement when weight > 4 x strength (`overEncumbred`, `battleunit.cpp:1548`). I did not find or rule out this rule in TACP. **Fixed** 2026-12-24: TACP has no such limit; an overloaded unit gets the minimum speed ([agent-screens-spec.md](../agent-screens-spec.md), section 2).
- **Base defence participants** (from the second audit, A1.3b): **Fixed** (commit "Base defence takes the original's defenders"); the person flag +0x21 marks records out of the game (dead, dismissed or unused). Rule in [battle-maps-spec.md](../battle-maps-spec.md) section 2.
- The meaning of scenario flag `0x1ED32C` (lets unconscious units be promoted).
- **M6** detail: what the grid +0x56 flag and sectors 0x22 / 0x23 are (presumably construction-site sectors). **Settled 2026-12-24:** +0x56 marks cells under construction; 34 / 35 are the 1x1 / 2x2 construction sites (battle-maps-spec.md section 7).
- Not checked at all:
  - map lighting and which terrain is destructible;
  - civilian and building staff placement;
  - the equipment screen (slots, weight display, armour) - **Fixed** 2026-12-24: armour slots and the item panel lines now match; no total weight in either game (agent-screens-spec section 6);
  - the assign screen - **Fixed** 2026-12-24: names in the original's selected / not selected / header colours, no boxes (agent-screens-spec section 5, #1201);
  - the memorial - checked 2026-12-24: strings 11.0/11.1 are never used; the original gives a "Unit killed:" city message per agent, as OpenApoc does (agent-screens-spec section 3);
  - auto-equip and equipment templates - checked 2026-12-24: the original has neither; it rearms agents at bases, as OpenApoc does (agent-screens-spec section 4);
  - the recruit screen columns;
  - the friendly-kill penalty;
  - OpenApoc's hard-coded 40spawn spawn locations (`extract_battlescape_map.cpp:249-263`) against the original.

**Ammo capacity** (from the Ufopaedia lane, item record +0x0A): **Fixed** (commit "Ufopaedia: vehicle weapons show the original's ammo capacity"); the word is read only by this page, firing takes one unit per shot. Rule in [extracted-data-spec.md](../extracted-data-spec.md) section 7.
