# How a battle ends: behaviour of the original game

Behaviour notes written from reading the original's battle program (TACP) and city program
(UFO2P), the final patched build (GOG), with the RE workspace's tools. They contain no original
code, decompiler output or disassembly. Addresses are TACP_GOG unless marked UFO2P; they are given
as evidence, for re-finding the code.

Units of the original used below: a battle unit record (`0x109ED0`, 60 x 0x49C) holds the agent
type id at +0x00 (the agent type table's +0x68 value: 0 an X-COM agent, 1 Multiworm Egg, 5
Chrysalis, 12 Queenspawn, 21 Corporate Boss; -1 once the unit has left the map, the old id is then
kept at +0x02), its side at +0x20 (0 X-COM, 1 aliens), its rank at +0x2F, its battle score at +0x42,
its value at +0x44 (10 a human, +2 a rank), health at +0x64 and stun at +0x80. A unit is **down**
when its stun is at least its health (dead units have health 0, so they are down too). The battle
result (`0x1ED32C`) is 1 when X-COM has won, -1 when X-COM has lost and 0 while undecided.

## 1. Unconscious agents when X-COM does not win

When the battle program writes the units' results for the city (`0x156A0`, `unitr.dat`), an X-COM
unit that is down (stun at least its health) is written with health 0 unless the result is 1. So
after a lost or aborted battle every unconscious X-COM agent is lost, with everything it carries:
the city program removes an agent whose health is 0 (UFO2P `0xB2E80`), and an item is only taken
back into the agent's equipment when its agent is still there (UFO2P `0xB34A0`). The score has
already been counted by then, so these deaths add no casualty penalty.

**OpenApoc** (`Battle::finishBattle`): when the player did not win, every unconscious player agent
still on the map dies, and the equipment of the player's dead agents is not recovered. (Before:
unconscious agents came home after a defeat with everything they carried, and what a dead agent
still carried was always returned.)

## 2. Abort

The abort routine (`0x127F0`, from the abort button of the battle's options) goes through the
units of the side in control that are alive. A unit is **lost** if any of these holds:

- it is down (stun at least its health);
- it is in contact (`0x69750`): one of its seen-unit slots holds a conscious unit, it has a target,
  it is under threat, or one of three combat-state flags is set (+0x286 hits made, +0x2A6,
  +0x2A8; their exact meaning was not needed);
- it is in the seen-unit slots of a conscious unit of a hostile side (hostile in either direction
  of the relation table);
- a conscious hostile unit has a clear line of sight to it (`0x73780`, the original's sight line
  test from the enemy's eyes, within sight range; the enemy's facing does not matter).

The routine counts the lost units and asks for confirmation ("Units lost"). When confirmed, every
lost unit is killed (`0x60080`, a normal death with its score) and every other unit leaves the map
at once, wherever it stands. There is no rule about the distance to an exit.

**OpenApoc** (`Battle::killStrandedUnits`, used for the count and by `abortMission`): the rule
above. In contact is "sees a conscious enemy, is firing, or has a target or a unit it is told to
attack"; OpenApoc keeps no hit counter or threat flags, so those parts of the original's test have
nothing to read. The line of sight uses OpenApoc's sight line and range (`VIEW_DISTANCE`) without
the vision cone. (Before: a unit was lost only if a hostile organisation saw it and its nearest
exit was farther than a third of the distance to the nearest enemy; unconscious units nobody saw
were carried out.)

## 3. What X-COM recovers

The result writer (`0x156A0`) decides which items go back to the city, before the city program
takes them (UFO2P `0xB34A0`):

- Built-in alien weapons (items 75-83 and 86) are always destroyed.
- An item carried by a dead X-COM unit, or by a non-X-COM unit that is down, is put on the ground
  first.
- On a win (result 1) every item left becomes X-COM's: the ground items and everything the other
  sides' units still carry, whether those units stand, lie stunned or are dead, aliens, civilians
  and allies alike. Armour left on a body is recovered with the rest.
- Otherwise only what X-COM's units carry is kept; the ground items and everything else are
  destroyed.

Units that left the map (evacuated by an abort or fled) are no longer in the battle and take their
items with them.

**Which craft carry the loot.** The city program (UFO2P `0xB2E80`..`0xB42FC`) puts each recovered
item on a craft: at a base defence into the base; at a UFO (scenario type 3) only on the craft that
landed there (`0x244088`); at a building on any of X-COM's craft at the building, the first that
can take it (`0xB33A0`, `0xB3400`). A craft takes items only with a cargo module, and aliens only
with a bio-transport module (module capacity sums `0x72F00`, `0x72F80`); there is no space limit
beyond that. Loot no craft can take is lost without a message; only alien containment is checked
at the base.

**OpenApoc** (`Battle::getPlayerVehicles`): at a building every craft of the player's there takes
loot; at a UFO only the craft that landed, unless the `AllowNearbyVehicleLootPickup` option adds
craft nearby. (Before: the other craft at a building only took loot with that option on.) The
module requirement was already OpenApoc's. Kept as options, OpenApoc's extras:
`AllowNearbyVehicleLootPickup` at a UFO and `AllowBuildingLootDeposit` (loot no craft can take is
left in the building for collection instead of being lost).

**OpenApoc** (`Battle::finishBattle`): on a win the equipment of every non-player unit that is
still on the map and has an inventory is added to the loot, as the ground items already were.
(Before: only ground items were recovered; units that went down dropped everything on the ground
during the battle, but what standing civilians and allies carried was not taken.)

## 4. When the battle is over, and alien buildings

### Who is still fighting

The end check (`0x23190`, which calls `0x23720`) looks at the units still on the map from the
side of the player in control. A unit keeps its side in the battle when it is present and
conscious (stun below health), unless it is a Multiworm Egg, a Chrysalis or the Corporate Boss
(type ids 1, 5 and 21). The Queenspawn counts. A unit belongs to the enemy when its side and the
player's are hostile in either direction. One more exclusion applies in base defence battles
(battle kind 2): an alien standing in a line-of-sight block whose raw spawn type is 1 does not
count (`0x23150`, the unit's current block +0x2C0, block byte +0x84). In the base map those
blocks are only in the two alien containment facilities (sector files `37SEC30`, Alien
Containment, one block; `37SEC31`, Advanced Alien Containment, four cells), so an alien inside
the containment does not keep the battle going.

| Player's side fighting | Enemy fighting | Result |
|---|---|---|
| yes | no | won, but undecided at an alien building that is not disabled yet |
| yes | yes | undecided |
| no | yes | lost, but won at an alien building that has been disabled |
| no | no | undecided |

The check runs when a unit goes down (knock-out `0x5FC20`, death `0x60080`), when a unit leaves
the map (`0x22670`), when control of a unit changes (`0x6C2C0`) and again after the end delay
(`0x11CD0`). The message names what ended the battle (`0x10EE0`, strings of group 24):

- a unit went down: "All hostile units are dead or unconscious. You win." (24.1) or "All your
  units are unconscious or dead. You lose." (24.0);
- one of the player's units left the map: "All your units have fled the combat zone." with
  "You win." (24.36, at a disabled alien building) or "You lose." (24.33);
- an enemy unit left the map: "All hostile units have fled the combat zone." with "You win."
  (24.34) or "You lose." (24.37).

### Alien buildings

At a building owned by the aliens (scenario +0x60 = 1) in a building battle (+0x38 = 1), the
building is **disabled** (`0x25590`) when:

- in the Spawning Chamber (building function 1, map 40spawn): every Queenspawn and Multiworm Egg
  is down (`0x259B0`; dead counts as down);
- in the other nine (functions 0, 2-9): none of the function's objective features is left in the
  map. The lists are a table in TACP (`0x281FA8`, 22 values per function, -1 ends a list):

| Function | Map | Objective features |
|---|---|---|
| 0 | 39incub | 139-146 |
| 1 | 40spawn | none (the units above) |
| 2 | 41food | 140 |
| 3 | 42megapd | 213-216, 223-226 |
| 4 | 43sleep | 180, 181, 183 |
| 5 | 44organ | 138-158 |
| 6 | 45farm | 180-182 |
| 7 | 46contrl | 155-158 |
| 8 | 47maint | 142-144 |
| 9 | 48gate | 76, 77, 78, 138 |

When the last objective goes the message "Building has been disabled" (24.29) shows once. In the
Spawning Chamber, once its objectives are down, Queenspawns and eggs no longer recover from stun
(`0x65A10`).

When the battle program writes its results (`0x156A0`), a disabled alien building makes the
result a win even if the battle was undecided or aborted. If the player's side had nobody left
fighting at that moment (`0x23720` is not a win by units), every alien-side unit is removed from
the results, so no alien is taken, alive or dead; the items are recovered as for any win
(section 3).

**OpenApoc:**

- `Battle::checkMissionEnd` follows the table and the base defence exclusion: the extractor marks
  the base map's raw spawn type 1 blocks as `alien_containment`, and an alien whose tile is in
  such a block does not count in a base defence. (Before: OpenApoc dropped those blocks' type,
  and an alien in the containment kept the battle going.) Civilians are left out of the check, as
  before.
- Deliberate difference, kept: with nobody fighting on either side OpenApoc ends the battle as a
  loss (or a win at a disabled alien building), where the original stays undecided. That state is
  a bug in the original: it only ends when someone wakes up or the player aborts, and with every
  unit down nobody may ever wake up, so the battle can hang. OpenApoc's ending is the one the
  original reaches when the player then aborts.
- `buildingCanBeDisabled` is set only at buildings owned by the aliens; `tryDisableBuilding` uses
  the Spawning Chamber's units (eggs are now mission objectives, as the Queenspawn was) or the
  features read from TACP's table by the extractor (`TACP::alien_building_objectives`); disabling
  re-runs the end check. A downed objective unit of the Spawning Chamber does not recover once the
  building is disabled.
- `BattleView` picks the message from the last event as above.
- `Battle::finishBattle` takes no aliens after a win at an alien building where none of the
  player's units was left fighting.

(Before: a win was declared with the objectives still standing, the objective lists were typed by
hand and wrong for 42megapd, 44organ, 47maint and 48gate, objective units counted as done only when
dead, stationary units such as the Queenspawn did not keep the aliens in the battle, and the
disabled-building win showed "fled" messages that did not match what happened.)

The upstream pull requests #1756 (Andre Faria: no win while the objectives stand, objective units
done when not conscious) and #1781 (Jari: the four corrected lists) make the same corrections;
the fork reads the lists from the executable instead of typing them.

## 5. End rating

The debriefing (`0xB20B0` -> `0xB22F0`, picture `tacdata/debrief.pcx`) shows the rows the end
check (`0x23190`) computes for the player's side, then a rating.

- **Combat rating**: the player's side's kill table (`0x279F68`, one entry per other side: + the
  victim's value for a hostile kill, - the value for any other kill), plus on a win the values of
  hostile units left down but alive that are not aliens. Downed aliens go to "aliens captured"
  in the campaign when the player can keep them (`0x1ED350`), else to the combat rating.
- **Casualties**: minus the values of the player's own units lost (`0x27A068`).
- **Leadership bonus**: the positive kill table entries plus, on a win, the values of all hostile
  units left down, times (100 - 3 x casualties) / 100, and 0 when that factor is below 0
  (casualties above 33).
- **Equipment captured / lost**: item scores, for items held at the end by a conscious unit of
  another side than the item's owner, and for ground items (on a win those not the player's are
  captured, on a loss the player's are lost).
- **Total**: the sum of the rows.

The rating compares the total with what was at stake (`0x23A40`, computed once the units are
deployed; `0x23940` and `0x23890`):

- best = 2 x the values of every unit hostile to the player + the scores of every item that is not
  the player's; reinforcements later add their value and their items' scores once (`0x24E90`);
- each side's worst = minus (its units' values + its items' scores), lowered again by its
  reinforcements;
- a Multiworm counts 4 x the bytes at `0x2B01FC`/`0x2B01FD` on top of its own value. Those bytes
  are the value of agent type table entry 4 (a human, 10 + 0), so a Multiworm adds 40; this looks
  like a slip for the Hyperworms a Multiworm releases (4 x 5). **Question for others.** OpenApoc
  adds 4 x the Hyperworm's value, not the slip.

With T = the player's best and W = the highest worst of the sides in the battle (at least -999),
the rating is Very Poor below W / 2, Poor below 1, Average below T / 3 + 1, Good below
(T / 3) x 2 + 1 (integer division), else Very Good (TACP strings 35.89-35.93).

**OpenApoc** (`BattleScore`): the thresholds above, from `ratingBest` and `ratingWorst` (saved
with the battle; counted in `Battle::enterBattle` and in `spawnReinforcements`), the label
"Average", the leadership factor clamped at 0 and without the friendly fire penalty, and the
values of hostile humans left unconscious added to the combat rating on a win. (Before: fixed
thresholds 500/200/0/-200, the label "OK", and a leadership bonus that went negative.)

Differences kept: OpenApoc's kill score only counts kills by the player's own units, keeps its own
-10 friendly fire row and scores captured live aliens by their species item. A battle
saved before this change has no stakes and rates every positive total Very Good.

## 6. Worn armour after the battle

Armour loses value in the battle as it is hit, but the wear does not leave the battle. The city
program keeps, for each agent, only the item types of its equipment and worn armour, with the
ammunition of each (UFO2P `0xB34A0` copies type, ammo and ammo type back into the agent record at
`0x173DC8`; the per-body-part armour of the agent record holds types only, cleared and refilled in
`0xB2E80`). The armour's current value (battle item +0x0E) is not stored, so every battle starts
with the armour whole. There is no repair step and no repair cost: the original simply does not
keep the damage.

**OpenApoc** (`Battle::finishBattle`): the armour each agent brings home gets its type's full
value back. (Before: the wear stayed for the rest of the campaign, upstream issue #717.) Whether a
piece worn down to nothing is lost during the battle belongs to the damage rules, not to this one.

## 7. Tracker items: control changes, stun recovery, downed units' items

- **Control changes end the battle (#1736).** Taking or losing control of a unit (`0x6C2C0`, at the
  start and the end of mind control) runs the end check, so controlling the last enemy wins at
  once. OpenApoc: `BattleUnit::changeOwner` re-runs `checkMissionEnd`.
- **No recovery once the outcome is decided (#1772).** Stun recovery (`0x65A10`) runs only while
  the battle end code (`0xE4C20`) is 0; the knock-out and death routines set it as soon as the
  result is decided. So a unit cannot wake up during the end delay and undo the result.
  OpenApoc: `BattleUnit::updateRegen` neither lowers stun nor lets a unit rise while
  `missionEndTimer` runs. Upstream pull request #1773 (Nikita Makarov) makes the same change.
- **The end delay** (`0x11CD0`, checked 2026-12-28, GOG). Once the result is decided, the program
  waits until no projectile or explosion is left, then counts 50 passes of its main loop whatever
  the game speed, and checks the result again. The loop runs at most once per BIOS clock tick (18.2
  a second), so that is 2.75 seconds. OpenApoc: `Battle::update` starts `missionEndTimer` once
  nothing is in flight or exploding, and `BattleView` ends the battle after 165 updates (60 a
  second), again with nothing in flight. (Before: 576 updates, 9.6 seconds, with shots in the air
  or not. Upstream PR #1767 counts game ticks, so its delay follows the speed, unlike the
  original's.) Not taken over: the original also waits for its queued messages to be shown.
- **Downed units' items (#739).** A unit knocked out (`0x5FC20` -> `0x57D20`) drops only a primed
  item in a hand (the primed grenade the player was about to throw); everything else, armour
  included, stays on it, so it still has its weapons when it wakes up. A unit that dies (`0x57C70`)
  drops every item that is not armour; its armour stays on the body. A unit without an inventory
  (built-in weapons only) keeps nothing: its items are destroyed. OpenApoc:
  `BattleUnit::dropDown` drops what the original drops; armour no longer falls off a body. (Before:
  any downed unit dropped all its gear, armour after the rest.) What stays on a downed or dead
  unit is recovered after a win (section 3).

## 8. Alien dimension reinforcements

In a battle at an alien building (owner 1, building battle) the aliens get reinforcements
(`0x24640`). In real time it runs every tick (caller `0x6AFA8`); in turn-based play it runs 400
times at the end of each full round with the other between-round timers (loop at `0xB6F80`), so a
round counts as 400 of the original's ticks, about 11 seconds. Each run lowers a countdown
(`0x27AD10`) by the game-speed step; when it runs out:

1. **Pad** (`0x247B0`): a random tile is picked and the map is scanned from there on, x fastest,
   then y, then level, wrapping round to the start, for the first 2 x 2 square of ground parts
   matching the function's pattern (table `0x281F7E`, four bytes a function: 208, 209 for x + 1,
   210 for y + 1, 211 for x + 1 and y + 1, the same for all ten). The unit goes to the square's
   first tile. The search does not look for units on the pad. A ground part destroyed into another
   part no longer matches.
2. **Kind** (`0x24A20`): one of the distinct kinds Anthropod, Skeletoid, Spitter and Popper
   (battle kinds 6-9) among every unit that has been in the battle, alive, dead or gone, at
   random. If there is none, nothing comes.
3. **Room** (`0x246F0`): the battle holds 60 units. When it is full, the body of the dead alien
   with the lowest kind number (kinds 1-11) is cleared to make room.
4. **One** unit is made for the aliens with its built-in equipment (`0x1F9E0`, `0x24B30`).
5. The countdown restarts from the building function's interval (scenario +0xB0: 20, 18, 35, 10,
   40, 20, 12, 10, 30 and 5 seconds for 39incub .. 48gate).

Each reinforcement adds its value and its items' scores to what the player could gain and what
the aliens could lose (`0x24E90`, section 5).

**OpenApoc** (`Battle::spawnReinforcements`, `Battle::update`, `Battle::updateTBBegin`): one unit
at a time, of a kind found as above, on the first pad from a random tile in the same scan order;
the extractor reads the pad table from TACP (`TACP::alien_building_pads`) and marks only the
first part of the pattern, so each pad counts once. A body is cleared when 60 units are in the
battle. A turn-based round takes 400 x 4 OpenApoc ticks off the countdown, once a round at the
aliens' turn. Deliberate difference, kept from OpenApoc: a pad with a unit standing on it is
passed over, where the original places the new alien there anyway. OpenApoc does not support two
units on one tile (movement, line of fire and the map's unit lists assume one), so the next free
pad in the same scan order is used instead. The interval table stays typed in the extractor (it comes from the city
program's scenario block, not from a TACP table). (Before: four units at once from the aliens'
fixed list Anthropod, Spitter, Skeletoid on any of the pads' eight ground parts, at most 36 live
aliens, and 4 seconds a turn.)

## 9. Promotions

At the end of a campaign battle (`0xB26F0`, only when the campaign flag, scenario +0x34 at
`0x1ED2C8`, is 1) the battle program promotes some of X-COM's agents and lists them on the
debriefing.

- **Candidates**: units of the player's side (side 0) that are X-COM agents (type id 0, any of the
  three kinds), still on the map or evacuated, alive, and conscious, or unconscious too when the
  battle was won (`0x1ED32C` = 1 is the battle result).
- **Order**: by battle score (+0x42, the sum of the values of the units the agent killed) from the
  highest down to 5; units with the same score in the order of the unit list. A score below 5 is
  never promoted, whatever the rank. Each unit is looked at once.
- **Rank counts**: the whole X-COM soldier roster by rank (UFO2P `0xB0E0F` fills them at battle
  start, scenario `0x1ED310`..`0x1ED328`), lowered by one for each X-COM soldier who dies in the
  battle (`0x60080`). After each promotion the new rank's count rises by one; the old rank's count
  is not lowered.
- **Rules** (integer division):
  - Rookie to Squaddie: score above 8;
  - Squaddie to Squad Leader: squaddies / (squad leaders + 1) + rookies > 4;
  - Squad Leader to Sergeant: squad leaders / (sergeants + 1) > 3;
  - Sergeant to Captain: sergeants / (captains + 1) > 2;
  - Captain to Colonel: captains / (colonels + 1) > 2;
  - Colonel to Commander: no commander yet and more than one colonel.
- **At most 7** promotions (the counter starts at -1 and stops at 6, `0xB29DC`). Each line shows
  the name and the new rank at x 96, y 312 + 24 per line.
- Each promotion adds 2 to the unit's value (+0x44), which goes back to the agent: a higher rank is
  worth more as a kill and as a loss.

The squaddie rule adds the rookies after the division (checked in the disassembly at
`0xB2825`..`0xB283E`: the division comes first, then the rookie count is added). It reads like a
slip for (rookies + squaddies) / (leaders + 1), the form OpenApoc had. The fork follows the
original. **Question for others.**

**OpenApoc** (`Battle::finishBattle`, `Battle::pickPromotions`): the rules above, counted from the
player's living soldiers at the end of the battle (those killed in it left out), with the counts
updated as promotions are made, at most 7, and none in a skirmish (the original's non-campaign
battles have none). The debriefing has room for 7 names. (Before: no minimum score above Rookie,
(rookies + squaddies) / (leaders + 1) for squaddies, > 2 for squad leaders, counts over every
organisation's soldiers and never updated, unconscious agents promoted after a loss, at most 5.)

**Unit value by rank.** An agent starts at its type's value (10 for a human) and gains 2 a
promotion, kept in the agent record, so the value is the type's value + 2 x rank. OpenApoc
(`BattleUnit::getValue`) computes it from the rank and uses it wherever the battle counts a unit's
value: casualties, the kill score, the relation changes of section 10, the stakes of section 5 and
the brainsucker penalty. (Before: the type's value whatever the rank.) The commendation points
that should add the victim's value (maps-agents-ufopaedia.md A3) are the units lane's.

## 10. Relations after a kill

When a unit is killed by another unit (`0x60080`), with V the victim's value (+0x44), the sides
being the ones in control of the two units, and nothing done when both are on the same side:

- the victim's side's attitude to the killer's side drops by 3 x V, or by V / 2 if it is already
  hostile (at -50 or below), never below -100; not when the victim is a civilian (side 27);
- every other side except the civilians, the killer's included, reacts to how it stands with the
  victim's side: allied (75 or more) it loses V / 2 towards the killer's side, hostile it gains
  V / 4 (never above 100), otherwise nothing. Fractions are dropped.

The battle program writes the relation table back for the city program (UFO2P `0xB2AB9`), so the
changes last. The victim's value is 10 for a human plus 2 a rank (section 9), and the alien
values of the header.

**OpenApoc** (`BattleUnit::die`): the rule above with the unit's value (`BattleUnit::getValue`). X-COM's own row is
left to OpenApoc's mirror of the others' attitudes, as everywhere. (Before: fixed -30 or -5 for the
victim's organisation, -5 for its allies and +2 for its enemies, whatever was killed; a civilian's
death changed the civilians' attitude; the sides were the agents' owners, not the units' current
controllers.)

**Shooting X-COM.** When a projectile from a unit of another side hits the X-COM unit it was
aimed at (the projectile's target unit, +0x13A, set when the shot is fired at a unit, `0x5C640`
from `0x61C74`; the hit loop at `0x5D6D1` walks the units with index `0x2D181C`) and X-COM is not
already hostile to that side, X-COM's attitude to it is set to -50 (`0x5DBB0`). A stray shot or a
blast that hits an X-COM unit it was not aimed at changes nothing. That side then counts as an
enemy for the rest of the battle (end check, section 4). The city program mirrors X-COM's row from
the others' attitudes afterwards, so it does not last. OpenApoc (`BattleUnit::handleCollision`)
does the same, with the projectile's `trackedUnit` as the target; OpenApoc's mirror runs again
whenever another organisation's attitude to X-COM changes, which can undo it earlier in the
battle.
