# What OpenApoc still lacks to play like the original

An audit of the whole game, done 2026-12-24 on fork master `400d4878` against the original's
final (GOG) release. It covers the areas the other specs in this folder do not: bases, the city
world and vehicles outside their AI, the battle's core rules, battle effects and how a battle ends,
battle maps, agents and the Ufopaedia, and the extracted data tables. A cross-check of the
project's own issue tracker and code comments was done as well. The full findings, with addresses
and file:line for every item, are in [vanilla-audit/](vanilla-audit/):

| File | Area |
|---|---|
| [bases.md](vanilla-audit/bases.md) | Bases, facilities, stores, manufacturing, containment, buying bases |
| [city.md](vanilla-audit/city.md) | Vehicle equipment, fuel, city damage and collapse, people and taxis, gates, city screens |
| [battle-core.md](vanilla-audit/battle-core.md) | Time units, stamina, movement, accuracy, fire rates, reserves, reactions, vision |
| [battle-effects.md](vanilla-audit/battle-effects.md) | Morale, psionics, wounds, special items, explosions, fire, battle end and recovery |
| [maps-agents-ufopaedia.md](vanilla-audit/maps-agents-ufopaedia.md) | Battle map building, agent stats, ranks and medals, Ufopaedia |
| [data.md](vanilla-audit/data.md) | The extracted tables and the patches applied on top of them |
| [known-issues.md](vanilla-audit/known-issues.md) | Upstream issues and PRs, FIXMEs, option defaults, cross-checked against the fork |

**How sure:** every item carries the auditor's confidence. "Checked" means the item was checked a
second time: in the code, in the original, or found by two auditors independently. Items not
checked are still worth a look before they are fixed; a few audit claims were already corrected
(the promotion cap is 7, not 6). Things the audit could not reach are listed at the end.

## The gaps that matter most

Ranked by how much a player would notice. Effort: S (hours), M (a day or two), L (more). The
Status column gives the fork commit that settled each gap (fork master, 2026-12-24); the specs
named in [README.md](README.md) give the rules as built.

| # | Gap | Area | Effort | Confidence | Checked | Status |
|---|---|---|---|---|---|---|
| 1 | Fuel burns 10 to 40 times too fast: the original burns the craft's weight / 50 every 5 minutes from a tank of 1000 x capacity (a Hawk flies about 12 hours, OpenApoc's 37-74 minutes) | city | S | high | yes, `0x62780`, divisor 50 | fixed `c15f6823` |
| 2 | Every owner burns fuel; in the original only X-COM does, so OpenApoc's police and taxis die silently (fixed upstream in #1782, not on the fork) | city | S | high | code | fixed `88dc7bd3` |
| 3 | The aiming penalty for injury divides the health lost by the current health, not the maximum: at a quarter health 3.0 instead of 0.75 | battle | S | high | code | fixed `8fdcea4a` |
| 4 | Real-time fire rate twice the original's in every mode (snap F, auto F/2, aimed 2F in the original) | battle | S | medium | no | fixed `5e276255` |
| 5 | Morale: wounds cost a tenth of the original's loss; a squad death costs nothing (integer division); the break check, state choice and recovery follow other rules (break only at 30 or less, chance (31 - morale)/31) | battle | M | high | the division, in code | fixed `3aef6c43`, `e3b386d8`, `9cc3a970` |
| 6 | Unconscious agents come home after a lost or aborted battle; in the original they die. Abort kills everyone unconscious, in contact or seen by an enemy, with no exit-distance rule | battle | S | high | no | fixed `0265423c`, `10964ab2` |
| 7 | Alien building battles end when the aliens are dead; the original needs the building's objective (and a disabled building wins even with X-COM down). Upstream PRs #1756, #1781 | battle | M | high | no | fixed `520e3018` |
| 8 | Behaviour buttons (safe / cautious / aggressive) are stored but never used for the player's units; in the original they decide turn-based reactions | battle | M | medium | no | fixed `6aedef21` |
| 9 | Alien dimension maps lack their filler sectors (`59ALIEN1`, `60ALIEN2` are never extracted), so the map falls back to 3x2 with only the building's own sectors | maps | M | high | no | fixed `49e425dc` |
| 10 | X-COM recruits have half the original's stamina (the common patch stores the on-screen value; the original stores double) | data | S | high | two auditors | fixed `1761bafc` |
| 11 | Score-based equipment sets: OpenApoc drops the empty rows, so early aliens and guards nearly always carry grenades and equipment (30% becomes 100%) | data | S | high | no | fixed `d7a8a08a` |
| 12 | A base is lost when its building falls below 10% intact in the original; OpenApoc waits until nothing is left. The same 10% rule refuses Investigate and Raid | city | S | high | no | fixed `e9456b74`, `b2c8a4fb` |
| 13 | "Damage to city" score: every destroyed tile from any cause, roads included, costs X-COM score, so organisation wars lower funding; the original counts X-COM and alien hits on buildings | city | S | medium | two auditors | fixed `a87c7e16` |
| 14 | Psi panic also stuns (missing `break`) | battle | S | high | code | fixed `6e5f880f` |
| 15 | Promotions: no minimum score of 5, two ratios wrong, counts not updated in the loop, unconscious units not excluded, cap 5 instead of 7, no +2 unit value | battle | S | high | cap, in the original | fixed `da6fde10`, `3ee72bd6` |
| 16 | A kill adds 1 commendation point; the original adds the victim's value (10 a human, 3-50 an alien), so medals take about ten times the kills | agents | S | high | no | fixed `cab94907` |
| 17 | Power Station battles load the Space Port map (an off-by-one in the extractor's substitution meant for the unused Space Ship) | maps | S | high | code | fixed `4e6a847d` |
| 18 | Infiltration graph: scaled 0-100 when values reach 200 (the top half, where takeovers happen, is a flat line), 42 days instead of 56, straight lines | city | S | high | no | fixed `c41963f9` |
| 19 | Mind control sets morale to 0, so a freed unit breaks at once; the original keeps morale at 40 or more | battle | S | high | no | fixed `38a511ed` |
| 20 | Reserve time units, stance cost (10% of max), turn-based stamina recovery, leg wound cost, aiming while walking: each follows other rules (battle-core.md 4-9) | battle | M | high | no | fixed `b9eae5d5`, `72a96f3d`, `f7193582`, `50fb0dc0`, `860a7d21` |
| 21 | Manufacturing does not stop when stores are full, and live aliens overflow containment without the original's "space exceeded" choice | bases | M | high | no | fixed `21fe13f8`, `8f22d8ad` |
| 22 | No cap of 6 small and 4 large labs or workshops per base ("Building Regulations") | bases | S | high | yes, the text is in UFO2P | fixed `26c423c1` |
| 23 | Taxis: the original walks agents through the tubes and sends a taxi only when that fails; OpenApoc makes non-soldiers wait for an Airtaxi and never sends one to soldiers | city | M | medium | no | fixed `a5354e50` |
| 24 | Buildings are repaired every night at the owners' cost; the original seems never to restore tiles | city | M | medium | no (a negative result) | extra, off by default `219a8c9f` |
| 25 | Explosions: rays over a 21x21x13 grid with direction weights and a threshold of 24 in the original; OpenApoc floods outwards and doubles wall values | battle | M | medium | no | fixed `a8e3f365` |
| 26 | Disruptor Multi-Bomb: up to 6 fragments, each guided to a different hostile craft in reach, speed 22; OpenApoc makes 4 that all chase the first target, speed 12 | data | S | high | no | fixed `c6e605bf` |
| 27 | Beam weapons with no ammo item (the Disruptor Beams, the Plasma Defense Array) never run dry in the original | city | S | high | no | fixed `b5205be2` |
| 28 | Personal Disruptor Shield recharge. The audit's "+40 (up to 120) every 4 s" was wrong: the original recharges +1 a second at the unit level ([damage-spec.md](damage-spec.md), "Shield", and data.md 2.4) | data | S | medium-low | no | fixed `e6d33e9a` (the rule is +1 a second, see below) |
| 29 | Mind Shield: +30 psi defence while held, no stacking, fades 1 a second; OpenApoc +20 per shield switched on, stacking | battle | S | high | no | fixed `57e3043b` |
| 30 | Worn armour is never restored after a battle, which matters more now that armour wears on every hit (#717) | battle | S | high in code, original not checked | no | fixed `d72eb20a` |

## The rest, by area

All of these were handled by the lanes of [vanilla-plan.md](vanilla-plan.md) on 2026-12-24 (see its
log, and the **Fixed** marks in each audit file); the deliberate differences that remain are in
[README.md](README.md), "Vanilla plan".

**Bases** (bases.md): stores count goods on their way in; losing one of several bases moves its
craft and agents to another base and cancels its orders; Psimorph and dead Multiworm containment
sizes; buying a base (price per building tile, refused under 10% intact); first base size; two
texts.

**City** (city.md): acceleration from engine power over weight; a broken shield lets the whole hit
through (probably a bug: a decision); the Dimension Shifter does nothing in the original, gate
passage depends on the craft type; crashed non-UFO craft land instead of falling; wrecks last 12-29
minutes; a lost base only goes to the Government; the base purchase price and refusals (also a
correction to game-sequence-spec.md, which calls those texts unused); collapse model; building
workforce fixed at new game; refuelling one unit a step; gate placement; tile destroyed at damage
equal to its constitution.

**Battle** (battle-core.md, battle-effects.md): reaction rules; throw range and cost; pausing
during hidden movement; vision range; "Not enough TUs" messages; big-item aiming penalty; bleeding
every 100 ticks; Entropy eats worn armour first; Brainsucker pods hatch by chance; fire, smoke and
gas model; medikit details; stun damage does not drain shields; the end rating's thresholds and
"Average" label; items carried by surviving civilians and allies are recovered on a win.

**Maps and agents** (maps-agents-ufopaedia.md): base defence map uses only the used part of the
base; in the alien dimension a placed 2x2 sector closes the edges it touches; sector placement
(largest mandatory sectors first, gaps allowed); human strength 40-55; the service record's
"Improvement"; Ufopaedia: infiltration potential on building pages, weight and protection on armour
pages, the original's entry order, two vehicle equipment lines, the Bio-Transport Module page.

**Data** (data.md): androids use the human damage row (OpenApoc's patch makes them immune to gas
and psionic blast); the Airguard Anti-Air Cannon fires one shot, not a burst of 2; items on burning
tiles wear by their fire resistance; trail sprite rows off by one; organisations taken over by the
aliens get +3 equipment tier.

**From the issue tracker** (known-issues.md), not yet checked against the original: UFO production
after the Organic Factory is destroyed (upstream #1730/#1786, not on the fork); armour dropped when
stunned (#739); alien dimension reinforcements; base turrets (#750); unit fall damage; mind control
ending a mission (#1736); a stunned enemy waking during the end countdown (#1772); one vehicle
number counter for all owners (#1404); a bombing raid after X-COM first enters the alien dimension;
the weekly UFO preview "mushrooms".

**Options:** about 25 "NewFeature" options that change the rules are on by default (for example
instant explosion damage, payload explosions, three crashing options, armoured roads, loot pick-up).
A vanilla default set is a TODO in `moreoptions.cpp`. **Done:** they default to the
original and More Options has "Reset to defaults" ([openapoc-extras.md](openapoc-extras.md)).

## Decisions (agreed 2026-12-24)

1. **Original bugs are not copied:** a broken city shield lets only the excess through; the
   Dimension Shifter grants passage (gates otherwise follow the original's craft-type rule).
2. **OpenApoc's extras** (nightly building repair, wreck towing, the weapon toggle, the ~25
   rule-changing NewFeature options) are off by default in the fork and documented in
   [openapoc-extras.md](openapoc-extras.md), with the questions to ask others about them.
3. **Fire, smoke, gas and explosions** move to the original's models.
4. **Upstream PRs are held back;** candidates are recorded in
   [upstream-pr-candidates.md](upstream-pr-candidates.md).

The implementation plan is [vanilla-plan.md](vanilla-plan.md).

## Not covered yet

**Covered since** by the second audit ([vanilla-audit/second-audit.md](vanilla-audit/second-audit.md),
milestone 12), whose items went to the lanes. The list as it stood before it:

Lighting and which parts of a map can be destroyed, civilian and building staff placement, the
equipment and assign screens, the memorial, transfers and deliveries, the vehicle equipment screen,
manual vehicle control, the motion scanner, multi-tracker, cloaking field, Stun Grapple, Toxigun,
Dimension Destabiliser, Vortex Mine, Popper and Megaspawn, collapse support rules, doodads and
scenery tables, unit falling, and costs for doors, lifts, jumping and flying.
