# Vanilla gap audit, second pass (milestone 12): what the first audit did not reach

Done 2026-12-24 on fork master `b50498bc` against the original's final (GOG) release: TACP_GOG for
the battle, UFO2P_GOG for the city. Same method and format as the first audit
(vanilla-audit/*.md); items already there or in the specs are not repeated. Three areas:

1. Battle: lighting, which map parts can be destroyed and how strong they are, civilians and base
   staff, units falling, time units for doors, lifts, jumps and flying, flyers leaving at the edge.
2. The special items in use: motion scanner, multi-tracker, cloaking field, Stun Grapple, Toxigun,
   Dimension Destabiliser, Vortex Mine, Popper and Boomeroid triggers, Megaspawn, teleporter.
3. The tracker claims left open by known-issues.md: alien dimension reinforcements, base turrets
   (#750), vehicle numbers (#1404), the bombing raid after the first alien dimension visit
   (#263.27), the weekly UFO preview "mushrooms" (#264.13), auto-routing through a gate (#761),
   UFO repair between alien dimension visits (#1317).

Corrections to earlier documents found on the way:
- vanilla-audit/battle-effects.md row 25 calls the Multiworm's hyperworms correct; they are not
  released on a non-violent death in OpenApoc (I4).
- known-issues.md rows 3 and 20, vanilla-gaps.md "From the issue tracker": UFO production stops on
  the Control Chamber win, not the Organic Factory (C9); unit fall damage exists in the original
  (A1.4).
- known-issues.md rows 16 and 17: the "mushrooms" and the bombing raid after the first visit are
  not in the live GOG program (C5, C6).

## 1. Feature table

| # | Feature | OpenApoc status | Impact | Effort | Confidence |
|---|---|---|---|---|---|
| A1.1 | Battle lighting, day/night, light sources, flares | correct (neither game has any) | - | - | medium-high |
| A1.2a | Map parts with constitution 255 are indestructible | missing | low | S | high |
| A1.2b | A part is damaged at damage >= constitution (OpenApoc >) | wrong | low | S | high |
| A1.2c | Leftover damage also breaks the damaged stage in the same hit | missing | medium-low | S | high |
| A1.2d | Terrain damage percentages per damage type | correct except anti-alien gas (100 vs patched 0; no practical effect) | - | - | high |
| A1.2e | Explosion damage to map parts (kinds 2 and 4 only, always as explosive, kind 2 at half) | wrong (OpenApoc uses the explosion's damage type); for milestone 10 | medium | M | medium |
| A1.3a | Civilian count, placement, behaviour | covered by first-infestation-spec 7 and battle-ai-spec 9 | - | - | - |
| A1.3b | Base defence: who of the base takes part (36 minus 4 per turret facility cell, max 12; types cut in proportion) | wrong (soldiers first, staff fill up, turrets take no places) | medium | S | medium-high |
| A1.4a | Unit fall damage: max(1, (height - 40) / 2), Falling Object, through armour; not for type 2 | missing | medium | S | high |
| A1.4b | Falling debris on a unit: speed x part weight x 4 x 80..120% | wrong (flat 50 on the helmet) | low | S | medium |
| A1.4c | Units fall when the floor under them is destroyed | correct | - | - | high |
| A1.5a | Walking / running / crawling TU per step, straight, diagonal, up and down | correct | - | - | high |
| A1.5b | Gravity lift: 2 TU a level in every mode | wrong (4 walking, 6 prone) | low | S | medium-high |
| A1.5c | Doors: no extra TU | correct | - | - | medium |
| A1.5d | Flying: same charge as walking | correct | - | - | medium |
| A1.5e | Jump cost (original has no jump term; OpenApoc 16 / 24) | not checked (maybe 8 / 12 in the original) | low | S | low |
| A1.6 | Flyers leave within 1 tile of an exit on the far edges | missing | low | S | medium-high |
| I1 | Recharging weapons in turn-based play (Disruptor Gun, Devastator, Stun Grapple, Power Sword) | wrong (full refill each turn; original about +11 a turn) | medium | S | medium |
| I2 | Popper blows itself up: weighs its own blast, allies count against, chance v/(v+1000) | wrong (nearest non-flying enemy within ~2 tiles, always) | medium | M | high |
| I3 | Popper killed: explodes only for incendiary, explosive, AP, falling object | partial (any violent type, bleeding too) | low | S | high |
| I4 | Multiworm killed: four hyperworms on every death | wrong (only on a violent death) | medium | S | high |
| I5 | Boomeroid: chases moving units on its own level, nearest within ~15 tiles, hops up to 4 | partial | low | S | medium |
| I6 | Proximity trigger: same level only, fuse of ~0.5 s | partial (3-D, instant) | low | S | medium |
| I7 | Motion scanner, real time (41x41 snapshot grid, large units whole, map parts) | partial | low | M | medium |
| I8 | Motion scanner, turn-based (tiles moved / 2, cap 14) | partial | low | S | medium |
| I9 | Motion scanner activation: 10% of max TU in turn-based play, at least 1 | correct (no minimum of 1) | - | - | high |
| I10 | Cloaking field: cloaked at once while held; no decloak on firing | partial (2 s warm-up) | low | S | high |
| I11 | Stun Grapple data | correct | - | - | high |
| I12 | Toxigun A/B/C clips | correct | - | - | high |
| I13 | Vortex Mine (plain timed explosive) | correct | - | - | medium |
| I14 | Megaspawn spawning (spawns nothing in either) | correct | - | - | high |
| I15 | Megaspawn weapons | correct | - | - | high |
| I16 | Dimension Destabiliser (drains devices, no body damage) | wrong but never researchable | none | S | high |
| I17 | Tracker Gun, Multi-Tracker ("NOT USED") | do nothing in OpenApoc; unused in the original | none | M | high |
| I18 | Teleporter | as documented (beta rule); a debug free-teleporter cheat remains (`battleview.cpp:2907`) | low | S | high |
| C1 | Alien dimension reinforcements | wrong (4 at once instead of 1, fixed kinds instead of the battle's own, every pad tile, turn-based clock) | high | S | high (RT), medium (TB) |
| C2 | Base turrets (#750): plasma turret with a Megapol Plasma Gun and pods, disruptor turret with the Disruptor Gun | wrong (made-up laser, Devastator numbers) | medium | S | high |
| C3 | Vehicle numbers (#1404): X-COM per type, everyone else one global serial | wrong | low | S | high |
| C4 | Name "UFO n" for a UFO of unknown type | partial | low | S | medium |
| C5 | Bombing raid the day after the first alien dimension visit (#263.27) | correct (not in the original) | - | - | medium |
| C6 | Weekly UFO preview "mushrooms" (#264.13) | correct (dead code in the original) | - | - | low |
| C7 | Auto-routing of craft through a gate (#761) | missing | medium | S | high |
| C8 | UFOs in the alien dimension re-made at full strength on each visit (#1317) | partial | low-medium | S | high |
| C9 | UFO production stops for good after the Control Chamber win | missing | high | S | high |
| C10 | A UFO returning to the alien dimension goes back into the stock | correct | - | - | high |

## 2. Gaps ranked by impact

| Rank | Gap | OpenApoc files | Effort | Confidence |
|---|---|---|---|---|
| 1 | C9 UFO production never stops (original: stops at the Control Chamber win) | `game/state/gamestate.cpp:2110`, `:2239`; `game/state/battle/battle.cpp:3976` | S | high |
| 2 | C1 Reinforcements 4x in real time, wrong kinds and pads, turn-based clock | `game/state/battle/battle.cpp:2244`..`2272`, `:2605`..`2655`; `data/common_patch/gamestate/organisations.xml:6`; `tools/extractors/extractors.cpp:95`, `extract_battlescape_map_parts.cpp:290` | S | high / medium |
| 3 | I1 Recharging weapons full again every turn in turn-based play | `game/state/shared/aequipment.cpp:414`; `tools/extractors/extract_agent_equipment.cpp:624`; `game/state/battle/battleunit.cpp:2118` | S | medium |
| 4 | C7 Craft do not route to the next alien building (or home) after a gate | `game/state/city/vehiclemission.cpp:1259`..`1283` | S | high |
| 5 | A1.4 No unit fall damage; debris a flat 50 | `game/state/battle/battleunit.cpp:2982`; `game/state/battle/battlemappart.cpp:1233`, `battlemappart.h:13` | S | high / medium |
| 6 | C2 Base turrets: made-up laser and Devastator-numbered disruptor | `tools/extractors/extract_battlescape_map.cpp:610`..`630`; `data/common_patch/gamestate/agent_equipment.xml:83`..`210` | S | high |
| 7 | I4 Multiworm releases no hyperworms on a non-violent death | `game/state/battle/battleunit.cpp:4855`..`4873` | S | high |
| 8 | I2 Popper suicide rule | `game/state/battle/ai/unitaivanilla.cpp:81`..`128`; `battleunit.cpp:4442` | M | high |
| 9 | A1.3b Base defence participants and turret places | `game/state/rules/battle/battlemap.cpp:296`..`345` | S | medium-high |
| 10 | A1.2 Map part damage: 255, >=, two stages in one hit; explosion kinds (milestone 10) | `game/state/battle/battlemappart.cpp:183`..`217`; `game/state/battle/battleexplosion.cpp:123` | S / M | high / medium |
| 11 | C8 Alien fleet kept damaged between visits | `game/state/city/city.cpp:690`..`724`; gate code in `vehiclemission.cpp` | S | high |
| 12 | Small ones: I3, I5, I6, I7, I8, I10, C3, C4, A1.5b, A1.6, A1.5e | see each section | S | mixed |

## 3. Gaps in detail

### Area 1: battle map, people and movement (TACP_GOG unless marked)

Map part records: four tables of 256 x 86 bytes, ground `0xF46D0`, left wall `0xF9CD0`, right wall
`0xFF2D0`, feature `0x1048D0`, loaded from the scenario's map files (`0x14927`..`0x1496D`); same
layout as OpenApoc's `BattleMapPartEntry` (+0x00 constitution, +0x02 explosion power, +0x3A the
byte OpenApoc calls `size`, +0x3C damaged part, +0x44 door, +0x47 floor, +0x48 gravity lift,
+0x4F movement cost, +0x55 independent structure). The map holds 4 bytes per cell (ground, left,
right, feature) at `0xE4D60`.

#### A1.1 Lighting (none in either; correct)

The original's battle has no light levels, day/night or light sources: the map part record has no
light field (every byte of the 86 is accounted for in the extractor), there is no flare item, no
light, shade or darkness string in TACP or the Ufopaedia, and the battle draws with one palette.
Each map folder has a `MAPUNITS/PALETTE.PAL` and TACP builds that path at `0x12008`, but every map's
palette equals `TACDATA/TACTICAL.PAL` (6-bit vs 8-bit scale) apart from colour 0 and colours
240-244 (35TUBES's file is in another format). OpenApoc draws battles with `tactical.pal` and its
own colour pulsing (`battletileview.cpp:103`, `:1596`). Vision is not affected by light in either;
vision range itself is battle-core 2.12. Confidence: medium-high (a negative result).

#### A1.2 Map part damage (wrong in three details)

Original: a shot's damage is P / 2 + random(P) (`0x62740`, P from the projectile record `0x2B1EF8`),
then `0x62B80` scales it by a per-damage-type terrain percentage (`0x2B1E88`) and, per part:
- a part with constitution **255 is never damaged**;
- the part is damaged when its constitution is **at or below** the damage (`<=`);
- it turns into its damaged part (+0x3C) through `0x627C0` (which also starts its explosion, the
  collapse work list `0x86B50` when the part is not an independent structure, units falling
  `0x62F50` when a floor goes, and the alien-building objective checks `0x257C0`/`0x258F0`);
- when the damage left over (damage - old constitution) is at or above the **damaged part's**
  constitution, the damaged part is damaged too, in the same hit (one extra step at most).

OpenApoc (`battlemappart.cpp:183`..`217`): damage must be **above** the constitution (`:210`), 255
gets no special case, and one hit only ever moves a part one step. The terrain percentages match
OpenApoc's `DAMAGEMODIFIER_TERRAIN_1_` row (toxins 25, smoke/stun/psi/brainsucker/destabiliser 0,
the rest 100) except anti-alien gas: 100 in the table, 0 in `common_patch/gamestate/damage_types.xml`
(an upstream patch from 2017, reason not given; it matters little because gas reaches terrain
through explosions, see below).

How much it matters: 699 of the original's map part types have constitution 255 (spread over most
maps; most in 28SLUMS, 20WATER, 40SPAWN, 19SEWAGE, 57UFO7, 18HYDRO). OpenApoc's strongest normal shot is 150 x 1.5 = 225, so today only
the Queenspawn's tentacles (255) and the debug cannon can break them; the "two steps in one hit"
rule is what a player sees most (heavy weapons punch through walls that have a damaged stage).

Explosions (for milestone 10): of the seven explosion kinds (`0x7C9C0`, jump table `0x7C99C`), kind
2 damages map parts with half the cell value and kind 4 with the full cell value, both always as
damage type 4 (explosive, 100%); the others only place hazards. The cell grid is bytes and the
power is capped at 255 (`0x7C600`). OpenApoc damages parts with the explosion's own damage type
(`battleexplosion.cpp:123`). Which items use kinds 2 and 4 was not traced.

Confidence: high (the routine is short and clear).

#### A1.3 Civilians and building staff

Civilian count, placement and behaviour are already covered (first-infestation-spec 7, battle-ai-
spec 9, README "Battle set-up" and "Battle AI"); not repeated. New:

**Base defence participants (UFO2P `0xAD240`, from `0xACDC0` for battle kind 5).** The original
counts the base's people by type (+0x23: 0 agents, 1..3 the three staff types), those in the base
building and agents in craft parked there, then gives the X-COM side 36 minus R places, where R is
4 for each finished base facility cell of kind 23 or 24 (`0xB5020`), at most 12. Kinds 23 and 24 are
the two turret facilities: base sectors 23 and 24 each hold four turret map codes, which become
battle units on X-COM's side (C2 below), so the places are reserved for the turrets. If more people than places, **each type is cut
in proportion**. Staff in a craft do not take part; people with +0x21 set (meaning not identified)
are skipped. OpenApoc (`battlemap.cpp:296`..`345`): agents in craft at the base, then soldiers in the
base, then staff until 36, so staff are the ones left out, turrets take no places, and staff out of
the base (home base check only) are added too. Impact: medium in a big base (the original fights
with a mix of agents and staff, fewer people). Confidence: medium-high.

#### A1.4 Units falling (missing damage)

Original:
- A floor that is destroyed under a unit makes it fall (`0x62F50`, unless it is flying).
- **Fall damage** (`0x84C30`, at `0x85660`..`0x856C8`): when a falling unit lands, unless its type
  is 2 (most likely the Brainsucker, second in the species order of `AgentType::getAlienSpeciesOrder`), and the height fallen d (40 units a level) is over 41: damage max(1, (d - 40) / 2) of type
  17 "Falling Object" on body part 1 through the normal damage routine (`0x5F240`: armour,
  shields). A one-level fall does nothing; two levels about 20, three about 40.
- **Falling debris** (`0x84400`, `0x84636`..`0x8472E`): a falling part hits a unit for
  max(1, speed) x the part's +0x3A byte (1..10 in the map data) x 4 x (80 + random(40)) / 100, type
  17, body part 1 (part 4 when the unit's +0x21C is 2); it also damages the ground and feature it
  lands on as explosive damage (`0x8480D`, `0x84833`) and sets off parts with an explosion.

OpenApoc: no fall damage at all (`battleunit.cpp:2982` FIXME); debris does a flat 50 on the helmet
(`battlemappart.h:13`, `battlemappart.cpp:1233`). A unit falling onto another unit is stunned for
1.5x its health in OpenApoc (`battleunit.cpp:3021`); not checked in the original. Units start
falling when their floor goes in both. Confidence: high for the fall rule (clear branch), medium for
the debris formula's speed unit and for which body parts 1 and 4 are (not mapped, damage-spec Q2).

**Fixed** on the fork (units lane, "Battle: Units take fall damage as in the original"): the fall
rule; damage to the legs as the unit's body part 1. Falling debris is not changed. Rule in
[battle-rules-spec.md](../battle-rules-spec.md) section 8.

#### A1.5 Time units for movement, doors, lifts, jumps, flying

Original turn-based charge per step (`0x45ED0`, `0x46F15`..`0x47009`): tile cost (`0x49B80`: the
feature's movement cost if above 0, else the ground's; below 1 counts as 4) x a direction factor
(`0x49B00`: 2 x the largest of |dx|, |dy|, |dz| + the other two) x a mode factor / 4: crawl x3 (x
speed when stamina < 5), walk x2, run x1 (x2 when stamina < 20).
- Walking: 4 straight, 6 diagonal, 4 straight up or down, 6 and 8 for the diagonal climbs. OpenApoc's
  modifiers (`battleunitmission.cpp:1030`..`1056`: 1, 1.5, 1, 1.5, 2 x 4) give the same. Correct.
- **Gravity lift:** when the step changes level and the unit's tile has a lift (`0x4C530`, ground or
  feature +0x48), the mode factor is skipped: tile cost x 2 / 4 = **2 TU a level** (lift tiles have
  movement cost 4), in every mode. OpenApoc charges a lift step as a normal vertical step: 4 walking,
  2 running, 6 prone (`battleunitmission.cpp:2346`..`2355`). Low impact. Confidence: medium-high.
- Doors: no door term in the charge in either game; both open doors on the way (OpenApoc waits for
  the door, `battleunitmission.cpp:2338`). Correct. Confidence: medium.
- Flying: same charge as walking in both. Correct. Confidence: medium.
- **Jumping:** OpenApoc charges a two-tile jump 2 x 4 x 2 = 16 (24 diagonal, `:1030`). The original has
  no jump term; if a jump is charged as one step of two tiles, the direction factor gives 4 (6
  diagonal), i.e. 8 TU walking (12 diagonal), half of OpenApoc's. Whether the original's jump is one
  step was not checked. Confidence: low.
- Turning (`0x47204`, 1 TU per 45 degrees) and stance (`0x52740`, `0x53E20`, 10%) are battle-core.

Settled 2026-12-24 (units lane): the direction factor is 2a + b + c as stated; a jump is charged
like one step whether the path holds it as one node or two, 8 TU (12 diagonal) walking. Lift and
jump **Fixed** on the fork ("Battle: Gravity lifts, jumps and flyers leaving the map as in the
original"); [battle-rules-spec.md](../battle-rules-spec.md) section 10.

#### A1.6 Leaving the map (flyers)

Original (`0x22670`): a unit leaves when its destination tile is an exit (one of the last 4 ground
parts) and it has reached it, or, for a unit with the flying flag (+0x2BC bit 2), when it is on the
destination's level, the destination is on the far x or far y edge, and it is within 1 tile of it in
x and y. OpenApoc (`battleunitmission.cpp:1607`): only on the exit tile itself, at the end of a move
order that allows running away. The exit tiles are the same (last 4 ground parts,
`extract_battlescape_map_parts.cpp:31`). Low impact (flyers that cannot settle on the edge tile).
Confidence: medium-high.

**Fixed** on the fork (`BattleUnitMission::flyerAtEdgeExit`, same commit as A1.5).

### Area 2: special items in use (TACP_GOG)

Item tables (same layout as the extractor's `tools/extractors/common/aequipment.h`): equipment
`0x2B2852` (87 x 18 bytes), weapons `0x2B2612` (16 bytes), general items `0x2B2E70` (12 bytes, kind
at +0x0A), payloads `0x2B1EF4` (38 bytes, damage type at +0x20, trigger at +0x22). Item instances
`0xEA2BE` (750 x 0x30; +2 type, +3 owner unit, +0x0A rounds, +0x0C loaded payload, +0x0E
condition). Battle units `0x109ED0` (+0x32 / +0x34 the two hand items, +0x2B0..+0x2B6 the "in use"
slot of each hand). Ufopaedia: Tracker Gun, Tracker Gun Clip and Multi-Tracker read "NOT USED".

#### I1 Recharging weapons in turn-based play (medium)

**Original.** The recharge routine `0x5A7E0` walks every item: a weapon whose loaded payload is one
of its built-in kinds gains that kind's recharge value (weapon record +6..+8, e.g. +1 for the
Disruptor Gun, Devastator Cannon, Stun Grapple, Power Sword, Destabiliser), up to its rounds;
general items gain theirs (teleporter +40 up to 120). In real time it runs every 144 ticks (4 s,
caller `0x659C5`). In turn-based play it runs from the turn change `0xB6E50`, which advances the
battle clock 400 ticks (hazards `0x874F0`, `0x7AAD0`, reinforcements `0x24640` each tick) and calls
the recharge whenever the clock passes a whole second (`0xB7088`): about 11 times, so a Disruptor
Gun (28 rounds) gets back about 11 rounds a turn and a Stun Grapple (5) is full again.

**OpenApoc.** `AEquipment::updateInner` (`game/state/shared/aequipment.cpp:414-433`) adds
`rechargeTB` per turn-based update, and the extractor sets `rechargeTB = max_ammo` for recharging
weapons (`tools/extractors/extract_agent_equipment.cpp:624-628`); `BattleUnit::updateTB`
(`battleunit.cpp:2118-2129`) runs once at the start of each of the owner's turns
(`battle.cpp:2278`). So every recharging weapon is full again every turn: a Disruptor Gun never runs
dry in turn-based play. Real time matches (TICKS_PER_RECHARGE = 4 s, `aequipment.h:13`).

**How I know.** Decompile of `0x5A7E0`; disassembly of `0xB6F76`..`0xB7099` and `0x659A6`. Not
settled: whether `0xB6E50` runs once per full round or once per side's turn (called twice from the
main loop, `0x109E6`, `0x109F5`), so +11 per round or per side. Either way far from a full refill.

Settled 2026-12-24 (units lane): `0xB6E50` runs once per full round, so +11 a round. **Fixed** on
the fork ("Battle: Recharging weapons regain 11 a round in turn-based play"; the Disruptor Shield
keeps its own rule); [battle-rules-spec.md](../battle-rules-spec.md) section 9.

#### I2 Popper's live explosion (medium)

**Fixed** in the fork ("Multiworms, Poppers and proximity items follow the original"): `BattleAIOriginal::popperStep`; rule in [alien-specials-spec.md](../alien-specials-spec.md) section 3. **Correction:** the time step is the Popper count x game speed x 0.5 (`0xE29F5`), and the chance is applied as 1 - (1 - v / (v + 1000)) ^ step against `random(999)`. A Popper under the player's control is left out by the original too (`0x6C750` takes only Poppers whose controlling side is the AI's); the player's use of the bomb is the blast without the death's morale effects (fork commit "A Popper under the player's control follows the original").

**Original.** `0x6C750` (every tick, through `0x6AF70`) takes one popper per call, cycling: alive,
conscious, and in turn-based play only on its side's turn. For every live, conscious unit that the
popper's side currently sees, hostile to it (relation at or below the hostility threshold,
`0x21B30`), within a squared tile distance below 5 (two tiles straight, one diagonal plus one), it
evaluates its own blast at its position (`0x7D910` with the Popper's Bomb payload, the popper
itself left out): the sum over units in reach of minus relation x damage, so allies in the blast
count against it. If that value v is positive, it explodes with a chance of v / (v + 1000) scaled by
the time step (popper count x game speed). In turn-based play `0xBD3E0` / `0xC1470` makes it
explode when v > 0 (`0xBE931`). A mind-controlled popper's bomb can be set off from its hand
(`0x58D60` from the hand click `0x3C600`).

**OpenApoc.** `UnitAIVanilla::getSuicideDecision` (`game/state/battle/ai/unitaivanilla.cpp:81-128`)
picks the nearest visible enemy that is not flying (`:98`) and suicides when it is within 8 of
`getDistanceStatic` (about 2 tiles, `:122`); `BattleUnit::executeAIDecision` dies at once
(`battleunit.cpp:4442-4444`). No blast weighing, so poppers blow up next to their own allies,
ignore flying targets, and never hesitate.

**How I know.** Decompiles of `0x6C750`, `0x7D910`, `0x21B30`, `0xC1470`, `0xBD3E0`, `0x6CAE0`.

#### I3 Popper killed by damage (low)

**Fixed** in the fork ("Multiworms, Poppers and proximity items follow the original"); [alien-specials-spec.md](../alien-specials-spec.md) section 2. **Settled:** bleeding blows a Popper up: the flag rests at "explode" (the death routine sets it back after a death that does not explode), and only a killing hit by another type clears it.

**Original.** In the damage routine `0x5F240`, a hit that kills a popper (kind 9) sets a flag
(`0x292DF4`) only when the damage type is 2 incendiary, 4 explosive, 7 armour piercing or 17
falling object (`0x5F636`..`0x5F65F`); the death routine `0x60080` then sets off the Popper's Bomb
payload (payload 43) at its position (`0x60454`..`0x60497`), otherwise it just dies. This matches the
Ufopaedia ("armor piercing, incendiary or explosive").

**OpenApoc.** `BattleUnit::die` blows the bomb up on any "violent" death (`battleunit.cpp:4855-4870`);
violent is every damage type not marked `non_violent`, which the extractor sets only for alien gas,
laser, plasma, toxins and disruptor (`tools/extractors/extract_agent_equipment.cpp:314`, `:333-340`).
So stun-class hits, psionic blast, entropy, brainsucker, smoke, stun gas and the destabiliser type
also detonate a dying popper, and so does bleeding to death (`battleunit.cpp:2344`, default
`violently = true`).

**How I know.** Disassembly of `0x5F636` and `0x60454`; OpenApoc data parsed from the
base_gamestate. Bleeding in the original reads the flag left by the last killing hit: not settled.

#### I4 Multiworm death: hyperworms on every death (medium, new)

**Fixed** in the fork ("Multiworms, Poppers and proximity items follow the original"); [alien-specials-spec.md](../alien-specials-spec.md) section 1; battle-effects.md row 25 corrected.

**Original.** The death routine `0x60080` calls the hyperworm spawn `0x6D210` for every multiworm
(kind 3) that dies (`0x603FB`..`0x60407`), whatever killed it. `0x60080` is the death routine (its
callers are the damage routine `0x5F685`, bleeding `0x127F0`, `0x22210`, `0x6C090` and debug kills),
not the stun one.

**OpenApoc.** `useSpawner` runs only inside `if (violently)` (`battleunit.cpp:4855-4873`), so a
multiworm killed by a laser, plasma, disruptor, toxin or alien gas releases no hyperworms. The first
audit (effects table row 25) called this correct; only the placement was compared.

**How I know.** Disassembly of `0x603FB`; caller list of `0x60080`.

#### I5 Boomeroid (low)

**Fixed** in the fork ("Multiworms, Poppers and proximity items follow the original", then "A Boomeroid chases the nearest unit that moved": it remembers the nearest moving unit and hops on its next update); [alien-specials-spec.md](../alien-specials-spec.md) section 4. **Correction:** after a hop the boomeroid does not wait 30 ticks: the remembered distance is set back to 30 (15 tiles).

**Original.** On every unit step (`0x58830`, called from the movement routine `0x46348` and its
turn-based twin `0xBED22`) each lying, armed proximity item on the moving unit's level is checked:
outside its range, a boomeroid remembers the nearest such moving unit (distance in `0x1F1F0` units,
2 per tile; the start value 30 = 15 tiles is set when primed, `0x58CA0`). The per-tick event loop
`0x581C0` throws the boomeroid at that unit, the vector halved until it is under 5 tiles in x and y
(so at most 4 tiles a hop), through the throw routine `0x7E4E0`, then waits 30 ticks. So it only
chases units that move, and only on its own level. Neither checks "organic".

**OpenApoc.** `BattleUnit::triggerProximity` (`battleunit.cpp:3860-3887`) makes a primed boomeroid
hop towards any unit within BOOMEROID_RANGE (14 tiles, `battleitem.h:9`), any level, when that unit
calls it (on movement, `battleunit.cpp:2953`, `3107`, `3125`); `BattleItem::hopTo`
(`battleitem.cpp:48-86`) picks a random 1..4-tile hop.

**How I know.** Decompiles of `0x58830`, `0x581C0`, `0x58CA0`, `0x1F1F0`. Medium: the 30 start
value is read from the command record and its copy into the event slot was not traced.

#### I6 Proximity trigger fuse and level (low)

**Fixed** in the fork ("Multiworms, Poppers and proximity items follow the original"; turn-based play in "Proximity fuses run in game ticks in turn-based play too": the original's event loop runs while units act); [alien-specials-spec.md](../alien-specials-spec.md) section 4.

**Original.** When a moving unit is within range of an armed proximity item on its level, `0x58830`
clears the range and sets the event's timer to (damage / falloff, rounded down to even) + 10 ticks:
18 ticks (0.5 s) for the Proximity Mine, 16 for the Boomeroid; `0x581C0` then explodes it.

**OpenApoc.** `triggerProximity` explodes the item at once (`i->die`, `battleunit.cpp:3870-3878`)
with a 3-D distance, so mines can go off for a unit a level above or below.

**How I know.** Decompiles of `0x58830`, `0x58B30`, `0x581C0`.

#### I7 / I8 Motion scanner display (low)

**Original.** Only the selected unit's scanner is shown, while that unit is conscious and has a
scanner "in use" in a hand (`0xA10A0`). Real time (`0xA1150`, per tick from `0x1173F`, a six-step
cycle per game speed step): a snapshot of a 41 x 41 grid around the holder (20 tiles each way)
adds 10 per tile of every unit's whole footprint, any level, plus per-type values of the map parts
on the holder's level (`0xA0C60`); the difference to the previous snapshot is added to the display
grid, capped at 14, and every cell fades by 1 each step (`0xA0FF0`). So moving units, large units
in full, and changing map parts (such as doors) show. Turn-based (`0xA1280`): every unit within 20
tiles adds half the tiles it moved since its turn began (+0x61, counted in the movement routine
`0x47110`, reset at turn start `0x88ECD`), cell cap 14.

**OpenApoc.** Real time: `BattleScanner` (`game/state/battle/battlescanner.cpp:37-125`, 38 x 39 grid
`battlescanner.h:9-10`) lights the tile a unit enters for half a turn (`notifyMovement`,
`battleunit.cpp:272`), one tile for large units (FIXME at `battlescanner.cpp:116`), and relights
every unit when the holder moves; no map parts. Turn-based: `BattleView::drawMotionScanner(Vec2)`
(`game/ui/tileview/battleview.cpp:4543-4600`) shows 5 + 2/3 x tiles moved of the fastest unit per
cell.

**How I know.** Decompiles of `0xA1050`, `0xA10A0`, `0xA1150`, `0xA0C60`, `0xA0FF0`, `0xA0F50`,
`0xA1280`. The map-part tables (`0xF470A`, `0xF9D0A`, `0xFF30A`, `0x10490A`, stride 0x56) were not
identified field by field.

Activation (`0x3EAAD`..`0x3EDBE`, command handler `0x3DD80`): a hand item is switched on only if it
passes `0x23BB0` and is not the cloaking field (`0x420E0`); only the motion scanner costs TUs,
10% of max TU in turn-based play (`0xBADA0`, at least 1), with the "TU cost to activate" message.
In turn-based play switching one hand on switches the other hand's item off (`0xA9790` gate).
OpenApoc's 10% (`battleunit.cpp:1367`, `5288-5296`) matches, minus the minimum of 1.

**Fixed** on the fork ("Battle: Cloaking at once and the original's motion scanner"): the
real-time snapshot cycle, the turn-based grid (without the original's off-by-one centre) and the
minimum of 1; [battle-rules-spec.md](../battle-rules-spec.md) section 11. The turn-based
switch-off of the other hand (`0xA9790`: a loaded weapon in use stops) is **Fixed** too ("Battle:
Switching an item on stops the other hand's gun in turn-based play").

#### I10 Cloaking field (low)

**Original.** `0x75FA0`: a unit is cloaked whenever either hand holds a Personal Cloaking Field
(general item 26) that passes `0x23BB0`. It cannot be switched on or off (`0x420E0`), there is no
delay, and firing does not uncloak it (no other reader). Effects: the sight ray budget starts at
600 of 1200 (`0x739B5`) and the aiming error rises (`0x63ECB`); a wrapper (`0x1DED0`) is also read
by nine routines in `0xAA940`..`0xAD3A0` (probably the unit panels; not read).

**OpenApoc.** `BattleUnit::updateCloak` (`battleunit.cpp:2140-2153`) needs 2 s in hand
(CLOAK_TICKS_REQUIRED_UNIT, `battleunit.h:66`) before `isCloaked` (`:1522`); the comment at `:2030`
speaks of decloaking after firing but nothing resets it on firing. Sight is halved (`:626`).
Difference: only the 2-second warm-up (and units at battle start are cloaked at once,
`battle.cpp:1668`).

**Fixed** on the fork (no warm-up; same commit as I7 / I8).

**How I know.** Decompile of `0x75FA0` and its three callers.

#### I16 Dimension Destabiliser (unreachable)

**Original.** Item 37 is a weapon with one built-in payload (34: power 55, 28 rounds, recharge 1,
range 1000, disruptor-beam damage type). The projectile hit routine `0x5F130` handles payload 34
apart (`0x57870`): the power is taken off the condition (+0x0E) of the target's devices, first a
Disruptor Shield, else a teleporter, cloaking field or dimension force field (`0x57780`), each
destroyed at 0, until the power is used up; the unit itself takes no damage.

**OpenApoc.** The extracted weapon has no payload (`AEQUIPMENTTYPE_DIMENSION_DESTABILISER` in the
base_gamestate `agent_equipment.xml`), and the Energy Pod lists it as its weapon (same file, Energy
Pod `weapon_types`), so it could only fire Energy Pod rounds. Its research is hidden
(`data/common_patch/gamestate/research.xml:550`) and skirmish excludes it (`skirmish.cpp:520`).
Matters only if it is ever made available.

#### I17 Tracker Gun and Multi-Tracker (unreachable)

**Original.** Payload 30 (the Tracker Dart, 0 damage) sets the victim's +0xA8 to the shooter's
organisation (`0x5F130`); the Multi-Tracker (general kind 4, `0xA1530`, `0xA1580`, drawn by
`0xA1340`) shows every unit marked by the holder's side within 40 tiles, coloured by level
difference. Both are "NOT USED" and never unlocked.

**OpenApoc.** The dart does nothing and `MultiTracker` is in "items that do nothing"
(`battleunit.cpp:5277`, `battleview.cpp:2777`).

#### I18 Teleporter (documented)

Still as documented: OpenApoc charges by distance as the beta does (`battleunitmission.cpp:1817`;
the release needs a full charge, `0xABB00`, and empties it, `0xABC5C`). Side finding:
`BattleView` hands out a free teleporter when the hand holds none (`battleview.cpp:2906-2915`,
"FIXME: REMOVE TEMPORARY CHEAT"); reachable only if the teleport selection outlives the item.

The cheat is **Fixed** on the fork ("Battle: Not enough TU messages, and psi attempts cost 10% of
the TUs"): it needs the debug hotkey mode.

### Area 3: claims from the issue tracker (UFO2P and TACP, GOG)

#### C1 Alien dimension reinforcements (high)

**Original.** `0x24640` runs every real-time tick of a battle at an alien building (only when the
building owner `0x1ED2F4` is 1, the battle kind `0x1ED2CC` is 1 and the battle is not turn-based,
caller `0x6AFA8`), and in turn-based play 400 times at the end of every full round, together with
the other between-turn timers (loop at `0xB6F80`, caller `0xB708E`, game speed forced to 1). The
countdown at `0x27AD10` drops by the game-speed step; when it runs out:

1. A spawn point is looked for (`0x247B0`): a random tile of the map is picked and the map is
   scanned from there to its end, then from its start back to the picked tile, for a 2x2 patch of
   ground tiles 208, 209 (x+1), 210 (y+1), 211 (x+1, y+1). The pattern comes from the table
   `0x281F7E` + building function x 4, which holds 208-211 for all ten functions. The unit goes to
   the patch's first tile. The alien maps hold 8 to 16 such pads each (counted in the CD's
   `39INCUB`..`48GATE` sector files); tiles 212-215 never occur.
2. The kind is picked (`0x24A20`): the distinct battle-unit kinds 6..9 (Anthropod, Skeletoid,
   Spitter, Popper; kind = the agent type's battle number at `0x2B0054` +0x68) of every unit in the
   battle, alive, dead or removed (old kind at +0x02), one chosen at random. No such unit: nothing
   spawns.
3. If the 60 unit slots are full, the dead alien (kinds 1-11, health 0) with the lowest kind number
   is cleared to make room (`0x246F0`); its body disappears.
4. **One** unit is made for the aliens' side (`0x1F9E0`, side 1, the organisation slot whose
   value in `0x1B9050` is 1) and set up at the spot (`0x24B30`, built-in equipment).
5. The countdown restarts from the scenario's interval (`0x1ED344`, scenario block +0xB0, the same
   per-function seconds as OpenApoc's table: 20, 18, 35, 10, 40, 20, 12, 10, 30, 5).

**OpenApoc** (`game/state/battle/battle.cpp:2605-2655`, FIXME at `:2642`): spawns **4** units at
once, kinds from `ORG_ALIEN`'s fixed `guard_types_reinforcements` list (Anthropod, Spitter,
Skeletoid; `data/common_patch/gamestate/organisations.xml:6-10`; never a Popper, and kinds the
battle never had can appear), each on a random free tile among all ground parts 208-215 of the map
(`tools/extractors/extractors.cpp:95-106`, `extract_battlescape_map_parts.cpp:290-297`), so a
2x2 pad counts four times. It stops at 36 live aliens instead of clearing a corpse. Real time:
`battle.cpp:2244-2256`, same interval. Turn-based: `battle.cpp:2264-2272` takes off
`TICKS_PER_TURN` = 4 seconds (`battle.h:34`) once a round, at the aliens' turn start; the
original runs 400 ticks (about 11 seconds) a round.

**Effect:** in real time four times the original's reinforcements (the Dimension Gate Generator,
every 5 s, gives 48 aliens a minute instead of 12). In turn-based play about 1.4 times the
original's count with the original's clock.

**How I know:** disassembly of `0x24640`, `0x246F0`, `0x247B0`, `0x24A20` and their two callers;
table `0x281F7E` read from the ELF; agent-type battle numbers read at `0x2B00BC` (stride 0x6A,
types 39-42 give kinds 6-9); pad counts from the map files. The turn-based count rests on reading
`0xB6E50` as the end-of-round step (medium).

#### C2 X-COM base turrets (#750) (medium)

**Original.** `0x24390` turns every scenery code 0xE6..0xED of the map into a battle unit of kind
21 (an immobile kind, treated like eggs and chrysalises in `0x2320E`, `0x4A6E6`, `0xB1548`) for
X-COM's side, with +0xEE = code - 0xE6 as the turret kind. Kind 2 is given item 16 (Megapol Plasma
Gun) and two of item 17 (Megapol Plasma Pod) (`0x245A3`..`0x245CE`, `0x59B80`); kind 4 is given
item 41 (Disruptor Gun) (`0x245DD`). In the base map only sector 23 holds code 232 (kind 2, four
tiles) and sector 24 code 234 (kind 4, four tiles) (`37SEC23.SMP`, `37SEC24.SMP`). So the two
turret facilities are a plasma turret with real plasma ammunition (which can run out) and a
disruptor turret with the hand-held Disruptor Gun.

**OpenApoc** (`tools/extractors/extract_battlescape_map.cpp:610-630`): sector 23 makes
`AGENTTYPE_X-COM_BASE_TURRET_LASER`, whose built-in weapon is a made-up laser
(`data/common_patch/gamestate/agent_equipment.xml:83-148`: damage 26, accuracy 95, 30 shots that
recharge, laser damage). Sector 24 makes the disruptor turret, whose weapon (`:149-210`) has the
Devastator Cannon's damage 70, accuracy 75 and range 1000, with a fire delay of 40 (the Devastator
has 160); the Disruptor Gun has damage 42, accuracy 30, range 800, fire delay 128.

**Not checked:** what slots 0 and 2 of `0x59B80` mean (gun in hand, pods carried or loaded); which
agent-type record kind 21 takes its stats from (the record whose +0x68 is 21 is the sixth one,
which OpenApoc's extractor names Corporate Boss); whether turret items are recovered after the
battle.

#### C3 Vehicle numbers (#1404) (low)

**Original.** Vehicle creation `0x5D210` (wrapper `0x5D1B0`) takes the owner as its third
argument. Every vehicle gets the next value of one global serial counter (`0xD4D3E`) in record
+0x00. The name (record +0x06) is the type name, a space and a number: for X-COM (owner 0) the
number is X-COM's own per-type counter (`0x13F440` + type x 4, incremented first); for any other
owner it is the global serial. The original save on disk shows it: X-COM's "Valkyrie Interceptor
1", "Stormdog 1", "Phoenix Hovercar 1/2", "Wolfhound APC 1", then "Police Hovercar 5", "Police Car
8", "Civilian Car 17", "Autotaxi 18", "Space Liner 30" and so on, one sequence across all types.

**OpenApoc** (`game/state/city/city.cpp:841`, also `game/ui/skirmish/skirmish.cpp:118`): one
counter per vehicle type (`vehicletype.h:309`), shared by all owners, so X-COM's new craft get high
numbers once organisations have bought the same type, and organisation vehicles count per type.

#### C4 Name of a UFO of an unknown type (low)

**Original.** In `0x5D210`, a UFO type (0..9) whose record at `0xDE2B8` + (type + 78) x 10 is not
set when the UFO is made is named string 37/398 "UFO" plus its number; type 33 is named
"Overspawn" (32/14) plus its number. The name is fixed in the record.

**OpenApoc** (`game/ui/tileview/cityview.cpp:3048-3054`): the hostile panel shows "UFO" (no
number) while the type's Ufopaedia entry is locked, and the type name once it is unlocked, also
for UFOs made before. Other screens show the type name. Medium confidence on what the record bit
means (the research or Ufopaedia "known" flag).

#### C5 Bombing raid after the first visit to the alien dimension (#263.27): not in the original

When an X-COM craft enters a gate towards the alien dimension (`0x3AC90`), the only extra effect
is to set the record byte `0xDE2BA` (The Alien Dimension topic, research-spec.md) if no alien
building has been destroyed yet (`0xE0C9E`); the city switch `0x6E080` sets the same byte. The
incursion planner (`0x6CFB4`..`0x6D3F0`) reads only the week, the stock, the base-known flags,
`0xE0CC0` and the Control Chamber flag `0xF3C78`. The routine `0x70C40`, which sets `0xF3C78` and
cuts the incursion timer to 10 ticks (an immediate all-out attack), has no caller and no pointer to
it anywhere in the program. So no raid follows the first visit in the GOG build; the scripted big
raid is the Control Chamber's (organisations-spec 10.1, already on the fork). Possibly the
roadmap item remembers an earlier build in which `0x70C40` was called; not checked in the beta.

#### C6 Weekly UFO preview "mushrooms" (#264.13): not in the live original

Each city has a list of 40 records of 14 bytes at `0x143A80` + city x 0x2D4. New game (`0x6CF04`)
clears them and seeds the alien dimension's list with three records of kinds 3, 5, 5. A step
routine `0x6E8A0` would grow it: every 40 steps a kind-3 record produces a new record whose kind
`0x6E670` picks by ratios (first 7, then 1, then 8, 0, 5, 6, 2, 9, else 4). `0x6E8A0` has no caller
and no pointer, so the list never changes. Its only live readers are a debug week-by-week stock
display (`0xBA4C0`) and the battle set-up's equipment-tier step `0xADE30`, which lowers the tier
when one kind is under a tenth of the total (static, so always the same correction). Nothing
visible in the alien city was found to show next week's UFOs; the stock (`0x143D40`) is shown only
as the UFOs the city program creates on entry (C8). Low confidence: the "mushrooms" may be city
tiles whose animation was not looked at.

#### C7 Auto-routing through a gate (#761) (medium)

**Original.** When an X-COM craft comes out of a gate (`0x6EEF0`, called from the launcher at
`0x6D744` / `0x6D807`), it is placed at the gate, its standing order is cleared, and:

- In the alien dimension: the buildings are tried in order (`ALBUILD.BLD` order) with `0x4A1E0`
  ("can be raided": its topic 88 + function complete and not yet won); the first one found becomes
  the craft's standing order (order kind 0 = building, `+0xCF`/`+0xD0`), so the craft flies to the
  next alien building of the campaign. If none qualifies, it is ordered to a random spot within
  about 5 tiles of where it came out (order kind 2).
- In the human city: `0x51250`, which orders the craft back to its home base.

**OpenApoc** (`game/state/city/vehiclemission.cpp:1259-1283`): the player's craft gets only the
`ArriveFromDimensionGate` delay mission; afterwards its mission list is empty and it hovers where it
came out, in both cities.

#### C8 UFOs in the alien dimension between visits (#1317) (low-medium)

**Original.** Each city keeps a count of UFOs per type (`0x143A6C` + city x 0x2D4 + type x 2; the
alien dimension's row is the stock `0x143D40`). A UFO that passes a gate is removed as a vehicle and
counted in its destination city (`0x3ADA1`, `0x3C882`), so a damaged UFO going home is restored.
When the view leaves the alien dimension, every alien vehicle there is deleted (`0x70710`). On the
next entry (`0x6E080`, after `0x6EE50`), for each type the count minus the UFOs already there are
made anew (`0x6DE50`: a fresh vehicle at full strength, behaviour profile 6, placed by `0x60140`).
A UFO destroyed in the alien dimension lowers the count (`0x580B2`). So every visit meets an
undamaged alien fleet in new positions.

**OpenApoc:** a UFO crossing a gate gets its default equipment and full health and shield
(`vehiclemission.cpp:1285-1289`, `vehicle.cpp:3723-3744`), as in the original. But the alien
fleet is made of persistent vehicles: a UFO damaged during one visit is still damaged, in the same
place, on the next, and nothing repairs alien craft (`city.cpp:690-724` repairs X-COM craft only).

#### C9 Side finding: UFO production stops after the Control Chamber (high)

**Original.** The weekly UFO production `0x6EDD0` does nothing while the byte `0xDE62A` is set.
The only write of that byte is in `0xB52A0` (called from the after-battle step `0xB40AD`), case 7 of
its jump table `0xB5270`: winning the Control Chamber (function 7). It is the same byte
`0x4A1E0` tests as "the Control Chamber has been won". So from the Control Chamber on, the aliens
build no more UFOs; what is left in the stock still comes, and the same win brings the all-out
attack (organisations-spec 10.1).

**OpenApoc** (`game/state/gamestate.cpp:2110-2180`, called weekly at `:2239`): UFO growth never
stops. Upstream's fix (#1730 / #1786, not on the fork) stops it when the Organic Factory is
destroyed, which is not the original's rule; the fork should stop it on the Control Chamber win,
next to `alienAllOutAttack` (`battle.cpp:3976`).

**How I know:** one reader and one writer of `0xDE62A` in the whole program (disassembly), the jump
table read from the ELF, and the case order matching `0x4A1E0`'s function cases.

#### C10 Side finding: a returning UFO goes back into the stock (correct)

Answers first-infestation-spec's open question "Whether a UFO that returns to the alien dimension
goes back into the stock": yes (C8, `0x3ADA1`). OpenApoc's stock is the physical alien fleet, so it
behaves the same.

## 4. Open questions and things not done

**Area 1**

- A1.5e: whether the original charges a jump as one two-tile step (8 / 12 TU walking) or not at
  all; where its jump (animation state 22) is started was not looked for.
- A1.5c: the step charge has no door term; whether opening a door costs TUs somewhere else was not
  traced (the door flag +0x44 is read by drawing code and one routine not read, `0x17630`).
- A1.4: whether a unit falling onto another unit is stunned in the original as in OpenApoc
  (`battleunit.cpp:3021`). **Settled:** parts 1 and 4 are the body and the head (the original's
  numbering is legs, body, left arm, right arm, head), and the debris speed is round(0.242 x the
  ticks fallen) (doc/explosions-and-hazards-spec.md 4.4 and 6.3).
- A1.3b: the meaning of the person flag +0x21 that keeps someone out of a base defence; which spawn
  blocks the original gives the staff.
- A1.2e: which items use explosion kinds 2 and 4 (payload fields +0x14 / +0x16 probably, see I
  below); belongs to the milestone 10 explosion spec.
- Collapse support (`0x864A0`, `0x86830`, `0x86A50`, `0x86A90`) and the collapse work list (`0x86B50`, at most 255 entries) are still
  not compared (first audit, battle-effects row 29).
- Shared by I1 and C1: whether the turn change `0xB6E50` (400 ticks) runs once per full round or once
  per side's turn (called twice from the main loop, `0x109E6`, `0x109F5`).

**Area 2**

- I1: whether the turn change `0xB6E50` runs once per round or per side (decides +11 per round or
  per side's turn), and the extra real-time call condition at `0x659BC` (game speed 4).
- `0x23BB0` (item usable): with scenario flag `0x1ED2C8` set, side 0 cannot use items flagged in
  `0x27A809`; likely items X-COM has not researched. Not compared with OpenApoc's `canBeUsed`.
- Payload fields +0x14 / +0x16 (grenades 2, Vortex Mine 1, missiles 4): probably the explosion kind
  of `0x3009A0`; not mapped, so the Vortex Mine's blast shape is not compared beyond its numbers.
- Popper bleeding to death: which damage-type flag the original uses then.
- ForceWeb (payload 33) goes to the stun routine like the Stun Grapple; unused, not compared.
- Motion scanner map-part values (`0xF470A` etc.): this is map part byte +0x3A, which OpenApoc's
  extractor calls `size` (values 1..10; the falling debris formula of A1.4b uses it as a weight);
  what it means for the scanner was not settled.
- The stun routine `0x5FEA0` itself was not re-read (first audit, effects 2.12).

**Area 3**

- Turret details (C2): slot meaning in `0x59B80`, the turret's stat record, loot.
- Reinforcement placement: whether `0x24B30` moves the unit if the pad's tile is taken, and whether
  a destroyed pad tile still matches the pattern.
- `0xB6E50` read as "end of a full turn-based round"; the exact count of rounds per call not proven.
- The record bit at `0xDE2B8` + (type + 78) x 10 used for UFO names (research or Ufopaedia flag).
- The beta's `0x70C40` twin: whether a pre-release build called it (could be the source of #263.27).
- City tiles of the alien dimension and their animations ("mushrooms") not looked at.
- `0xADE30`: which record kind it counts and how much its tier correction changes.
