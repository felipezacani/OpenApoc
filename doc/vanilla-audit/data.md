# Vanilla gap audit: the extracted game data

Area: the tables OpenApoc's extractors (`tools/extractors/`) read from UFO2P.EXE / TACP.EXE, the
patches applied on top (`data/common_patch`, `data/difficultyN_patch`), and the OpenApoc rules that
consume them. Reference build: GOG (= CD v1.0 TACP4/UFO2P4; data addresses equal v1.0's, code
addresses below are GOG). UFO2P data addresses are VAs of the ELF conversion (VA = v1.0 file
offset - 0x616A4); TACP likewise (VA = file offset - 0x4FAA4).



## 1. Summary table

| Feature | OpenApoc status | Impact | Effort | Confidence |
|---|---|---|---|---|
| X-COM recruit stamina and human strength (common_patch agent_types) | wrong | high | S | high |
| Score-based equipment sets: empty rows dropped (aliens and organisation guards) | wrong | medium | S | high |
| Disruptor Multi-Bomb split (count, targeting, fragment speed) | wrong | medium | M | high (count/targeting), high (speed) |
| Personal Disruptor Shield capacity/recharge | wrong | medium | M | medium-low |
| Android damage modifier (common_patch) | wrong | medium | S | medium |
| Airguard Anti-Air Cannon burst 2 (common_patch) | wrong | low-medium | S | medium-high |
| Items lying in fire: item fire resistance (item +0x0E) | missing | low-medium | M | medium-high |
| Projectile trail sprite rows (byte 0 = length) | wrong | low | S | high |
| Base purchase price | wrong | low | S | medium |
| First base: building size rule | wrong | low | S | medium-high |
| Human equipment tier +3 for taken-over organisations | missing | low | S | medium |
| City-side alien equipment tier reduction (0xADE30) | not checked (meaning unknown) | low? | ? | low |
| Vehicle equipment per-slot damage thresholds (vequip +0x10/+0x12) | missing, but dead in the original | none | - | medium |
| Agent type stat ranges (extracted types) | correct | - | - | high |
| Payloads (damage, accuracy, fire delay, speed, range, ttl, damage type, depletion) | correct (spot-checked 6) | - | - | high |
| Damage modifiers table, shield pass-through flags | correct | - | - | high |
| Built-in (non-inventory) alien weapon sets | correct (simplification is exact) | - | - | high |
| Alien score-set tiers (thresholds per difficulty, tactical score) | correct | - | - | high |
| Human score-set tiers (start tech level + week - 1) | correct (apart from takeover +3) | - | - | high |
| Base layouts (16) and building-to-layout mapping | correct | - | - | high |
| Facility types (values, buildable flags, Cells never unlocked) | correct | - | - | high |
| Economy (items, ammo; spot check) | correct | - | - | medium |
| Vehicle weapons (fire delay, accuracy, arcs, ttl) | correct apart from the rows above | - | - | medium |
| Vehicle types | partial check: dump only; armour direction mapping **Fixed** 2026-12-24 (extracted-data-spec.md section 8) | - | - | medium |
| Organisations, raid loot, relations, vehicle park | covered by organisations-spec, not redone | - | - | - |
| Research / manufacture | covered by research-spec, not redone | - | - | - |
| Doodads/explosions, scenery/map parts, minimap colours, crew tables, battle map sizes, building infiltration speeds, alien building score, vehicle equipment layouts | checked 2026-12-24 (see 2. Gaps): doodads and the base minimap **Fixed**; map part aim offset unread; the rest match | - | - | high |

## 2. Gaps

### 2.1 X-COM recruit stamina and strength (high)

**Original.** Person records (agents, including the X-COM applicant pool) are created by GOG
UFO2P `0x79350`: each stat is the agent type's base plus `random(inc)` (`0x5CD00` returns 0..n
inclusive). Recruits use agent types 0 (X-COM Agent), 14 (Android) and 15 (Alien Grey / hybrid)
(organisations-spec section 8). The type table is at `0xF3ED0` (stride 0x6A, 47 records). Values:

| Type | stamina | strength |
|---|---|---|
| X-COM Agent (0) | 80 + 0..40 = 80-120 | 40 + 0..15 = 40-55 |
| Android (14) | 120 + 0..50 = 120-170 | as table |
| Alien Grey (15) | 100 + 0..40 = 100-140 | as table |

OpenApoc keeps stamina on the original's scale (x10 internally: `game/state/shared/agent.cpp`
127-128, 878-879, 1208-1231), so the table values apply directly.

**OpenApoc.** `data/common_patch/gamestate/agent_types.xml` overrides the X-COM human, hybrid and
android types: human stamina 40-60 and strength 40-60, hybrid stamina 50-70, android stamina 60-85.
So recruits have half the original's stamina (they tire twice as fast, carry the same) and human
strength can reach 60 instead of 55. The other stats in the patch match the table (accuracy
inverted, bravery x10 as the extractor does). The extracted, unpatched `AGENTTYPE_ALIEN_GREY` and
`AGENTTYPE_ANDROID` records have the right ranges; only the patch is wrong.

**How I know.** Dumped the table from the ELF and compared with the patch; the reads of
type +0x0A/+0x0B for stamina in `0x79350` and the extractor mapping in
`tools/extractors/extract_agent_types.cpp:1031-1056`.

**Fixed** (commit "X-COM recruits get the original's stamina and strength"); rule in
[extracted-data-spec.md](../extracted-data-spec.md) section 1.

### 2.2 Score-based equipment sets: empty rows dropped (medium)

**Original.** Armed units with an inventory get their loadout from the score-based sets: aliens
from the alien table (TACP `0x2B30E8`, UFO2P copy at `0x13A89C`: 10 rows x 8 tiers), organisation
guards from the human table (TACP `0x2B3548`, UFO2P `0x13ACFC`: 10 rows x 12 tiers). Battle
`0x25370` (units with type +0x44 inventory, chosen at `0x24E09`) and city `0xADE30` (aliens) /
`0xB5430` (humans) each pick **one of the 10 rows at random with `random(9)`, independently for
the weapon, the grenade and the equipment pair**, and give whatever that row holds; a row that is
empty for the tier gives nothing. Counts of empty rows: alien grenades tiers 0-3 = 10, 7, 4, 2;
alien equipment tiers 0-3 all empty, tier 4 = 3 empty; human grenades tiers 0-11 = 7, 6, 5, 5, 4,
3, 3, 3, 2, 2, 1, 1; human equipment tiers 0-7 all empty, tiers 8-11 = 8, 7, 5, 2 empty.

**OpenApoc.** `tools/extractors/extract_agent_equipment.cpp` (around 1060-1116 for human sets, the
same pattern for alien sets) only stores the non-empty rows, and `EquipmentSet::generateEquipmentList`
(`game/state/rules/aequipmenttype.cpp:57-91`) picks uniformly among the stored rows. So as soon as
one row has a grenade or an equipment item, every unit gets one. Examples: alien tier 1 grenades
30% -> 100%; alien tier 4 equipment (cloaking field, teleporter, shield...) 70% -> 100%; human tier
0 grenades 30% -> 100%; human tier 8 equipment 20% -> 100%. Early-game aliens and guards carry far
more grenades than in the original.

**How I know.** Decompiled the three routines; dumped both tables and counted empty rows.
Fix: keep empty rows (or store a per-set "nothing" weight of empty/10).

**Fixed** (commit "Equipment sets keep their empty rows"). Checked again 2026-12-24: the three
`random(9)` picks in `0x25370` and `0xB5430` and the empty-row counts above hold. One human cell
(row 10, tier 4) has a clip count of 0: the original gives the gun with no clip; OpenApoc gave
one clip. **Fixed** (commit "Extractor: an equipment cell with no clips gives none"). Rule in [extracted-data-spec.md](../extracted-data-spec.md) section 4.

The tier choices themselves match: alien tier = number of the 7 difficulty thresholds
(`0x2B305C` / `0x13A810`, identical in both programs) at or below the tactical-missions score
(OpenApoc `agent.cpp:165` uses `totalScore.tacticalMissions`, which already includes the current
week, as the original's week + total sum does); human tier = organisation tech level (record +6) +
week number - 1, clamped 0..11, which OpenApoc reproduces with `tech_level` = start + 1 and +1 per
week (`gamestate.cpp:2258-2272`) and set *i* covering tech level *i*+1.

### 2.3 Disruptor Multi-Bomb split (medium)

**Original.** When a projectile's age passes its weapon's ttl (+0x12) and the weapon has a split
index (+0x1A != -1; only the Multi-Bomb, index 15 -> 24) (`0x54990`, around `0x563BC`),
`0x5C1B0` creates **up to 6** fragments of weapon record 24, each guided at a **different hostile
vehicle** (`0x92270`) within **2 x the fragment's range** (record 24 range 400 -> 800); with no
target in reach no fragment is made. Fragment data from record 24: speed 22, image 12, damage 65,
raw accuracy 90, fire delay 90, tail 20, guided, turn rate 28, range 400, ttl 2400, fire sound 32,
explosion 7.

**OpenApoc.** The extractor replaces the split with 4 copies of a hard-coded
`VEQUIPMENTTYPE_DISRUPTOR_MULTI-BOMB_FRAGMENT` (`tools/extractors/extract_vehicle_equipment.cpp:276-283`),
defined in `data/common_patch/gamestate/vehicle_equipment.xml:114-` with speed 12 (should be 22).
`game/state/city/city.cpp:185-225` spawns them in random directions, all tracking the original
target. So: fixed 4 instead of 0-6, no spread over targets, slower fragments.

**How I know.** Decompile of `0x5C1B0`, its caller, and the dump of the weapon table `0x129B3C`.

**Fixed** (city lane): "City: The Multi-Bomb splits at up to six hostile craft"
(doc/city-rules-spec.md 7). Correction: the reach is **one** fragment range (400 units, 12.5
tiles), not two: the routine compares its distance estimate (`0x38A50`, about twice the straight
distance) with 2 x range. The fire sound 32 is no sound in the extractor's table, and the split
itself plays none.

### 2.4 Personal Disruptor Shield (medium, medium-low confidence)

**Fixed** in the fork ("The disruptor shield follows the original"); rule in
[damage-spec.md](../damage-spec.md), "Shield". **Correction:** record 25 (rounds 120, recharge 40)
is the teleporter's (item kind 9); the shield's record is 24 (kind 8) with rounds 0 and recharge 0,
so the item recharge never changes a shield. The shield's only recharge is the unit's +1 point a
second; the re-sum runs on inventory changes and when an item is destroyed, and a charge never
exceeds 100.

**Original.** General item record 25 (TACP `0x2B2E70`, stride 41) has rounds 120, recharge 40.
At battle start shield items are set to 100 (`0x12E50`, `0x57664`); the unit's shield value is the
sum of its usable shield items' charge, each capped at 100 (`0x576B0`, run on inventory changes);
the recharge routine `0x5A7E0` adds 40 (up to 120) every 144 ticks (4 s) in real time (caller
`0x659C5`) and on turn end in turn-based (`0xB6E50` / `0xB7088`); hits drain the items (`0x64660`)
and destroy depleted ones; a hit at or above the shield value destroys all shield items
(`0x645C0`).

**OpenApoc.** `extract_agent_equipment.cpp` (around line 687) hard-codes max_ammo 100, recharge 1,
rechargeTB 12; `game/state/shared/aequipment.cpp:413-433` recharges `recharge` per 4 s, so the
shield recovers 1 point per 4 s in real time instead of 40 (40x slower). Shield hits
`battleunit.cpp:1747-1762`, end-of-battle full recharge `battle.cpp:3060-3077`.

**How I know.** Decompiles of the routines above. Not settled: exactly when the unit's shield value
is re-summed from the items in real time (so the visible effect of the +40 per 4 s), and whether
the 120 cap or the 100 per-item cap governs what the unit gets.

### 2.5 Android damage modifier (medium, medium confidence)

**Original.** The agent type table gives Android (14) and Alien Grey (15) damage modifier 0
(Human). X-COM agents go into battle through the unit file: UFO2P `0xAD6D0` copies the type's
+0x58 into unit.dat +0x6F (`0xAD8F1`), TACP `0x14F60` copies it into unit +0x2BB, which the damage
routine `0x5FEA0` uses. The modifier rows 1 (Mutant) and 2 (Android) of the table at TACP
`0x2B1BB8` are used by no agent type.

**OpenApoc.** `data/common_patch/gamestate/agent_types.xml` sets the hybrid to MUTANT (same numbers
as Human, so no effect) and the android to ANDROID: immune to smoke, stun gas, psionic blast and
anti-alien gas, 20% stun damage, 60% fire. In the original androids take full damage from these.

**How I know.** Table dumps and the copy chain above. Confidence medium because I did not find a
special case for androids elsewhere in TACP (several compares with the type index checked, none
relevant), but did not search exhaustively.

**Fixed** (commit "X-COM androids take damage by the human row"). Checked again 2026-12-24: the
battle unit's row is written only from the unit file (`0x155B9`), cleared at unit creation
(`0x1F7D4`) and set from the type for units made in battle (`0x202BC`), so no android case
exists in the damage path. Rule in [extracted-data-spec.md](../extracted-data-spec.md) section 5.

### 2.6 Airguard Anti-Air Cannon burst 2 (low-medium)

**Original.** The vehicle fire routine `0x59E20` creates one projectile per shot (one call to
`0x543D0`; no weapon-specific case in `0x543D0`..`0x54990`), uses one round and sets the reload
(fire delay / 2 + random). No burst field exists in the weapon record (`0x129B3C`, 34 bytes; the
field after fire sound, +0x1E, is never read).

**OpenApoc.** `data/common_patch/gamestate/vehicle_equipment.xml:11-16` gives the Airguard
`burst 2` (upstream commit 2ceb8580), used by `game/state/city/vequipment.cpp:82`: two shots per
fire, doubling its damage rate.

**How I know.** Read the fire path; medium-high confidence (I did not check whether the projectile
routine is called again from somewhere else for this weapon).

**Fixed** (commit "Airguard Anti-Air Cannon fires one projectile per shot"). Checked again
2026-12-24: the other three callers of `0x543D0` make one projectile each, so the claim holds.
Rule in [extracted-data-spec.md](../extracted-data-spec.md) section 2.

### 2.7 Items lying in fire (low-medium)

**Original.** Item type field +0x0E (TACP item table `0x2B2852`, 87 records of 18 bytes; the extractor's
`unknown01`: weapons 50, Megapol armour 0, Marsec 50, X-COM 100) is a fire resistance in percent.
Every 36 fire ticks (`0x7AAD0` -> `0x7B4B0` -> `0x7B410`) items lying on burning tiles lose about
(fire + 19) / 20 x (100 - resistance) / 100 points of their armour value and are destroyed at 0.

**OpenApoc.** `BattleItem::applyDamage` (`game/state/battle/battleitem.cpp:89-119`, 103-114) only
damages armour pieces through the damage modifier; `AEquipmentType` has no such field, so the
extracted value is dropped.

**How I know.** Decompile of `0x7B410` and its callers. A related routine `0x222A0` (damage that
spreads over worn armour, then carried items by size, alien built-ins excluded) was seen but not
analysed.

*Correction:* the loss is d - d x resistance / 100 with d = (fire intensity + 19) / 20, in whole
numbers, and the check runs every 36 ticks of the hazard scan, in both modes. The Personal
Disruptor Shield has 200, which would heal it; OpenApoc never adds points.

**Fixed** (commits "Extract the item fire resistance" and "Battle: explosions, fire, smoke and gas
follow the original's models"; rule in
[explosions-and-hazards-spec.md](../explosions-and-hazards-spec.md) section 5).

### 2.8 Projectile trail sprite rows (low)

**Original.** In each projectile-sprite row (battle `0x1B29BA`, city `0x12A100`) byte 0 is the
trail length, the sprites follow from byte 1 (battle `0x5C7D2` stores row+0 as the length, drawing
`0x5EEF2` reads row+1+i; city drawing `0x572B7` reads from `0x12A101`, with the length from weapon
+0x0A).

**OpenApoc.** `extract_agent_equipment.cpp` (around 1013-1030) and
`extract_vehicle_equipment.cpp` (around 262) treat byte 0 as the first sprite: the head is drawn
with the sprite whose number equals the length, the battle tail is one too long, the city one drops
its last sprite. Cosmetic.

**Fixed** (commit "Extractor: projectile trail rows start with their length"). Checked again
2026-12-24: the trail grows to the row's length (`0x5D693`), so the battle length is byte 0 and the
sprites after it are never drawn. Rule in [extracted-data-spec.md](../extracted-data-spec.md)
section 3.

### 2.9 Base purchase price (low)

**Original.** The buy-base screen (`0x66780`; the counting loop at `0x66D46`..`0x66E6C`) fills the
building's price byte (+0xBA, x 2000 credits) by counting, within an 8 x 8 window over the
building, the map columns that hold at least one tile with the basement flag (`0x153088` is +0x20 of the
0x34-byte scenery record at `0x153068`, the basement byte; first read here as a building-part
type) inside the building's bounds. The `.BLD` files store 0.

**OpenApoc.** `game/ui/city/basebuyscreen.cpp:31` charges min(w, 8) x min(h, 8) x 2000 from the
bounding box, so non-rectangular buildings cost more than in the original. The extractor's
`purchasePrice` (0 from the file) is unused.

**Fixed** with bases 2.7 (commit "City: Buy a base at the original's price and with its
refusals"); see [bases-spec.md](../bases-spec.md) section 5.

### 2.10 First base: building size rule (low)

**Original.** The new-game base placement (`0x15620`) picks a random purchasable building
(government-owned, function 28 or 30, flag set at `0x14D86`..`0x14DDB`) and retries while its
layout (`0xE0EE8`, layout = building index mod 16) has fewer than 20 cells or x1 - x0 < 3 or
y1 - y0 < 3. The bounds are inclusive, so that is a building less than 4 tiles wide in either
direction.

**OpenApoc.** `game/state/gamestate.cpp:1018-1035` picks uniformly among all buildings with a base
layout. The difficulty patches assign layouts exactly as the original (checked all five maps), but
this lets the first base start in buildings the original excludes: Warehouse Three on map 1;
Warehouses Two, Six and Nine on map 2; Warehouses Eight and Ten on map 5. Not covered by the
first-infestation or game-sequence specs.

**Fixed** with bases 2.8 (commit "New game: Start in a site as large as the original requires");
see [bases-spec.md](../bases-spec.md) section 8.

### 2.11 Human equipment tier for taken-over organisations (low)

`0xB5430` adds 3 to the tier when the organisation is taken over by the aliens (record +0x11).
OpenApoc (`agent.cpp:170-174`) uses `tech_level` only.

**Fixed** (commit "Taken-over organisations arm their people three tiers higher"); checked again
2026-12-24 in `0xB5430`. Rule in [extracted-data-spec.md](../extracted-data-spec.md) section 6.

### 2.12 Vehicle equipment per-slot damage (no impact)

Vehicle equipment +0x10 (destroy threshold, e.g. 100/200) and +0x12 (stop-working threshold, 60
weapons / 75 engines) are compared with a per-slot damage array at vehicle +0x214 (`0x4E0C0`,
`0x5EB20`, `0x353FF`, `0x56631`, `0x59C9D`, `0x5BC62`, `0x5E9C2`), but no instruction ever adds to
it (only zeroing at `0x5DA14`, `0x5ED5A`), so the feature is dead in the original. OpenApoc lacks
it; nothing to do. Field +0x0A (engines 160..100) is never read.

## 3. Fields marked unknown that the original reads (no OpenApoc consequence found)

- Agent type: +0x08, +0x18, +0x1C, +0x1E, the unknown5 bytes, +0x56/+0x57, +0x6C are copied into
  the person record by `0x79350` (one byte range 17..30 looks like age; +0x56/+0x57 feed the home
  building choice); TACP unit creation `0x1F9E0` copies +0x45 (unit kind), +0x52, +0x42..0x44,
  +0x18, +0x2E into the unit. Meanings not determined.
- Armour record bytes +1 (rounds; 5 for X-COM disruptor armour) and +2 (recharge 0) are read by the
  recharge routines, without effect since recharge is 0; +6 unread.
- Payload +0x0A is overwritten by the sprite-row length; +0x14, +0x16, +0x1A unread.
- Item +0x0F (Power Sword 5210, Dimension Missile 6500...) not read at a fixed displacement.
- Vehicle type +0x41 = UFO animation frame count (`0x122B3`, `0x380E7`), cosmetic.
- Facility +0x0D = buildable flag set by research (`0xAB86E`..); +0x0C, +0x0E, +0x0F unread.
- Damage type flags `0x1B25FC`: flag 1 = passes the shield; smoke, anti-alien gas, incendiary, stun
  gas, psionic and toxins A/B/C pass. Matches OpenApoc `ignore_shield` (answers damage-spec open
  question 4).

## 4. Open questions and not done

- `0xADE30` (city, aliens) lowers the tier by (a/10 - b) when b < a/10, with a and b counts from a
  per-city table at `0x143A80` (stride 0x2D4, 40 entries of 14 bytes: a = used entries, b = entries
  equal to 5). Meaning of that table not identified; OpenApoc has nothing like it.
- TACP `0x6D56D` calls the built-in set routine `0x250E0` for a unit created mid-battle; which units
  (and whether inventory types 4-13 and 39-40, which have built-in sets 8-19, ever use them) not
  checked.
- Shield re-sum timing (2.4): settled 2026-12-24, see 2.4.
- Vehicle type armour direction mapping (`0x57A80`, cases 0..5) vs the extractor's
  rear/top/right/left/bottom/front order not verified.
  **Checked 2026-12-24 and fixed** (commit "Extractor: vehicle armour by the original's side
  order"): the order is front, rear, right, left, top, bottom ([extracted-data-spec.md](../extracted-data-spec.md)
  section 8). The side a hit meets is now also picked as in the original, from the hit voxel
  rather than the projectile's direction: **Fixed** (commit "Vehicles: the armour side comes from
  the hit voxel").
- Doodads/explosions: **checked 2026-12-24 and fixed** (commit "Extractor: doodads take the
  original's frames and timing"): both programs have a doodad frame table and show a frame every
  2 ticks; OpenApoc's hand-typed ranges ran most doodads twice as fast and cut some short
  ([extracted-data-spec.md](../extracted-data-spec.md) section 9).
- Minimap colours: **checked 2026-12-24**: the table, its layer rule and the marker colours
  match; the base markers filled the whole building rectangle, **fixed** (commit "Base minimap:
  mark only the cells of a base's building", [extracted-data-spec.md](../extracted-data-spec.md)
  section 10).
- Scenery tile types and map parts: **spot-checked 2026-12-24**: the field layouts match, except
  that the map part bytes +0x37..+0x39 (`unused01`) are the aim offset used when a unit fires
  at a map cell; **Fixed** by commit 722ae130 (`aimOffset`, the same field)
  ([extracted-data-spec.md](../extracted-data-spec.md) section 11).
- Crew tables, battle map sizes, building infiltration speeds, alien building score: **checked
  2026-12-24**, every row matches. Vehicle equipment layouts (`0x12A31C`): **checked**, the
  struct matches (its +5 flag is used only by the equip screen's hit test, which OpenApoc does by
  item bounds).
- Not checked at all: the vehicle_ammo patch beyond a value spot check, economy beyond a spot
  check. (The other tables first listed here were checked 2026-12-24, above.)
- Organisations, research and the vehicle AI tables are covered by their specs and were not redone.
- Per the brief's doc rule, the findings above should go into the fork's doc/ (not done here: read
  only).
- Found in play checks, 2026-12-24:
  - Skirmish: OK on the equip screen never started the battle. Stage commands queued while
    another one ran (Skirmish::resume queues REPLACEALL to the briefing when the equip screen
    pops) were dropped since upstream commit 240bb71f iterated a copy of the queue. **Fixed**
    (commit "Framework: carry out stage commands queued while commands run",
    [stage-commands-spec.md](../stage-commands-spec.md)); it predates the vanilla lanes and is
    in upstream master too.
  - Crash quitting the game during an alien-dimension battle (`Battle::exitBattle` →
    `Building::collapse` → `Scenery::findSupport`, `map::at`): **not a game bug**. It came
    only from a test hook that kept the GameState in a static, so it was destroyed after
    scenery.cpp's static direction tables at exit. Quitting from the same battle without the
    hook exits cleanly; no change.
  - Battle AI item layer stalling on a full spare clip for a full gun: **Fixed** (commit "Battle
    AI: a spare clip that adds nothing is no item option", [battle-ai-spec.md](../battle-ai-spec.md)
    section 8); the original's value has the same blind spot, an original bug not copied.
  - Human equipment cell with a clip count of 0: **Fixed** (commit "Extractor: an equipment cell
    with no clips gives none"), above in 2.
