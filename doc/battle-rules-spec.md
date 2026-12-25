# Battle rules: aiming, fire rate, time units, stamina, throwing

How the original's battle program (TACP, final GOG build) handles a unit's aiming, the real-time
fire rate, time unit (TU) costs and reserves, stamina, throw range and the related messages.
Written from reading the GOG executable; the audit that led here is
[vanilla-audit/battle-core.md](vanilla-audit/battle-core.md). Addresses are in `TACP_GOG.elf`.

Conventions:

- Unit record fields are offsets in the 0x49C-byte battle unit (array `0x109ED0`), as in the audit.
- The original's `random(n)` is inclusive (0..n).
- **Time.** The battle counts time in steps of the game-speed value `0xE6C24` (0 paused, 1 slow,
  2 normal, 4 fast; the four speed buttons at `0xA6024`..`0xA60E4`). The main loop waits for the
  next BIOS clock tick (18.2 a second, `0x11909`..`0x11959`) before each frame, so at normal speed
  the battle clock advances about 36 units a second, the same 36 a second as the city clock. One
  such unit is 4 OpenApoc ticks (`TICKS_MULTIPLIER`).
- Stamina is kept on a 0..200 scale (+0x68 maximum, +0x69 current), twice what the screens show.
  OpenApoc keeps it x10 (internal 2000 = original 200, shown as 100).

## 1. Aiming error

`0x63C90` returns the aiming error of a unit firing from one hand (0 right, 1 left) at a target
(a unit or none). It is the square root of the sum of the squares of these terms, rounded:

1. **Skill term**, starting from the unit's miss figure (+0x8E, 100 - accuracy), multiplied in
   integer steps (each `x n / 100`, rounded down) by:
   - 1.4 when both hands hold something and either item is larger than 4 inventory cells
     (`0x63FB0`);
   - movement, by the unit's current speed v (+0xF8) against its movement speed s (+0x100):
     0.8 when not moving (v = 0), 0.95 when v < s / 5, 1.25 when v > 2s / 5, otherwise 1.0;
   - 0.8 kneeling, 0.6 prone (+0x21C);
   - 1.15 flying (+0x2BD);
   - 2 for auto fire, 1/2 for an aimed shot, 1 for a snap shot (+0x226).
2. **Weapon term:** half the payload's miss figure (payload record +6).
3. **Injury term:** `(maximum health - health) x 100 / maximum health` (+0x62, +0x64). At half
   health it is 50, at a quarter 75. It divides by the **maximum** health.
4. **Wound term:** for humanoid body kinds (+0x45 below 2), 150 for each fatal wound in the arm of
   the firing hand. Other kinds get 100 x `0x22140`(unit, 2), the count of arm wounds, which that
   routine gives only for humanoid kinds, so they get no wound term at all.
5. **Berserk:** 200 while berserk (+0x7C = 3).
6. **Cloaked target:** `2000 / (d + 3)`, d the distance to the target (`0x49B00`), when the target
   carries a working cloaking field (`0x75FA0`).
7. **Brainsucker:** 1000 while a brainsucker sits on the firer. +0x2E holds the brainsucker on the
   unit (-1 none): a brainsucker looking for a victim skips units with it set (`0x6BA0D`) and it is
   cleared when the brainsucker comes off (`0x6BEC5`, `0x6C2B6`).

The movement speeds behind the movement factor: the unit's target speed is its full movement
speed when running, half when walking and a third when crawling (`0x90990`; `0x4A711` caps it at
half while stamina is below 20 and at 1 when prone with stamina below 5), and the current speed
accelerates towards it. So a unit walking or running at full pace gets 1.25, a crawling one 1.0,
and only a unit still speeding up gets 0.95.

**OpenApoc** (`AEquipment::getAccuracy`) keeps the same sum of squares on a 0..1 scale (accuracy
= 100 - 100 x the root). It has no acceleration, so a moving unit is at full pace. It chose the
wound term by inventory (arm wounds with an inventory, all wounds x100 without), so Megaspawn,
Spitters and Psimorphs (humanoid kind, no inventory) and the worms and brainsuckers (kind 2) were
penalised by every wound; it now goes by `AgentType::bodyKind`.

## 2. Real-time fire rate

Each hand has a timer (+0x250 right, +0x252 left). After a shot the fire routine `0x615A0` sets
the hand's timer (`0x61EDC`) to F for a snap shot, F / 2 (rounded down) for auto fire and 2F for
an aimed shot, F being the payload's fire delay (payload record +8). Every frame the timers count
down by the game-speed value (`0x63560`); the hand fires again when its timer is 0. So the time
between two shots is F, F / 2 or 2F battle time units (1/36 s each at normal speed).

The TU cost of a shot in turn-based play is a separate rule (aimed F%, snap F/2 %, auto F/4 % of
the turn's TUs, at least 1).

**OpenApoc** stores F x 4 as the payload's `fire_delay`, in its own ticks (144 a second). The
interval is therefore F, F / 2 or 2F times 4 ticks (`AEquipment::getFireInterval`); OpenApoc used
`fire_delay / mode` (aimed F, snap F / 2, auto F / 4 in the original's units), twice the
original's rate in every mode. The hand timers themselves, when they are set and what a fire mode
change does to them, are in [aim-and-cap-spec.md](aim-and-cap-spec.md) A; the fork keeps them on
the unit (`BattleUnit::fireTicksRight` / `fireTicksLeft`).

## 3. Time units

### 3.1 Charging TUs

All turn-based TU charges go through `0xBADA0` (unit, cost, cost-is-a-percentage, ignore-reserve).
Nothing is charged in real time. A percentage cost c is in quarter percent of the unit's TUs for
the turn (+0x59): `max TU x c / 400`, rounded down, and **at least 1** when c is above 0. The
charge fails, and nothing is spent, when the unit has fewer TUs than the cost plus its reserve
(section 3.4; the reserve is not counted for actions that ignore it).

### 3.2 Percentage costs

| Action | Quarter percent | Share of the turn's TUs |
|---|---|---|
| Aimed shot | 4F | F% |
| Snap shot | 2F | F/2 % |
| Auto shot | F | F/4 % |
| Throw (`0x3EFEB`) | 80 | 20% |
| Stance change, per step (`0x45FE1`..`0x460AC`) | 40 | 10% |
| Kneel reserve (`0xBB000`) | 40 | 10% |
| Pick up an item | 40 | 10% |
| Medikit, per wound | 150 | 37.5% |
| Motion scanner, activate | 40 | 10% |
| Teleporter | 220 | 55% |

F is the payload's fire delay (payload record +8). The shot cost is computed in quarter percent
(`0x61B3D`..`0x61BAD`), so an auto shot of F = 15 costs 3.75%, not 3%.
A shot fired in "no shot" (a one-shot order, aim-and-cap-spec.md A.3) costs as a snap shot: the
cost table (`0x61588`) sends fire mode 0 to the snap case.

**OpenApoc** (`BattleUnit::getPercentageCost`, `AEquipment::getFireCost`) computes the same
quarter-percent costs with the minimum of 1. In cease fire it charged the cost of the aiming mode
still set; since 2026-12-25 `BattleUnit::getAttackCost` uses `BattleUnit::getFireMode`, snap in
cease fire.

### 3.3 Stance changes

The stance (+0x21C: 0 standing, 1 kneeling, 2 prone) moves one step at a time towards the wanted
stance (+0x228, `0x4AD40`), and each step costs 10% of the turn's TUs (`0x45FE1`..`0x460AC`), so
standing to prone or back costs 20%. Flying is a separate flag (+0x2BD), not a stance: taking off
and landing are not stance steps. Kneeling down from standing while the kneel reserve is set is
paid without counting the reserve (that is what the reserve is for); if the stance then did not
change, the TUs are given back.

**OpenApoc** (`BattleUnit::getBodyStateChangeCost`) charged a flat 8 TU a step.
`BattleUnitMission::advanceBodyState` already goes through kneeling, so the cost per call is one
step; only standing to kneeling ignores the kneel reserve. The refund is not modelled (a stance
change in OpenApoc does not fail once paid).

### 3.4 Reserves

The reserve (`0xBB000`) is the TUs a unit's own actions may not touch in its own turn. With F the
fire delay of the unit's weapon (`0xBCBB0`; OpenApoc: the first hand whose weapon can fire), in
quarter percent:

- shot reserve auto (+0x5C = 1): 3F, three auto shots; snap (2): 2F; aimed (3): 4F;
- kneel reserve (+0x5E set): 40 more (10%);
- reserve = `max TU x (sum) / 400`, plus **4 TU** when a shot reserve is set (and the unit has a
  weapon); at least 1 when the sum is above 0.

Every action charged through `0xBADA0` counts the reserve, firing included, unless it ignores it:
kneeling down from standing with the kneel reserve set ignores it, and so do the actions of a unit
outside its own turn (reaction fire).

**OpenApoc** reserved one shot of the chosen mode without the 4 TU and the kneel cost (8 TU), and
fired its shots ignoring the reserve (`BattleUnit::startAttacking`,
`updateAttackingRunCanFireChecks`). `BattleUnit::getReserveCost` now holds the original's sum;
`reserveShotCost` keeps the shot part for the screens and the AI.

### 3.5 The reserve message

When a charge fails, the unit is the player's and it is its side's turn, the reserve is above 0
and not more than the unit's TUs, and the message was not yet shown for this unit this turn
(`0x27EE8C`, cleared at turn start), `0xBADA0` shows the unit's name followed by one of the strings
35.72 to 35.78 (`0xBB0DE`): ": TUs reserved for kneeling", "... aimed shot", "... snap shot",
"... auto fire", or "... kneeling and aimed shot" and so on when both reserves are set. If a shot
reserve is set and the unit's fire mode differs, its fire mode is set to the reserved one
(command 0x16).

**OpenApoc:** `BattleUnit::notifyReserve`, shown in the battle's message ticker
(`GameEventType::AgentMessage`); the flag is `BattleUnit::reserveMessageShown`.

### 3.6 TUs for the turn

At turn start (`0xB9920`) a unit's TUs for the turn (+0x59) are its base TUs (+0x58) scaled by
strength s (+0x71) against the weight w it carries: `base x (16s² - w²) / (16s² + w²)`, rounded,
at least 0. Then a unit of a humanoid body kind (agent type +0x45 below 2: humans, androids,
hybrids, the humanoid aliens, also Spitter, Megaspawn and Psimorph) with a fatal wound in the legs
(+0x52) loses **10 TU**, and the result is **at least 10**.

Original bug, not copied: the floor is tested on an unsigned byte, so a wounded unit with fewer
than 10 TU wraps round to about 250 TU. OpenApoc keeps the floor of 10.

**OpenApoc** used the same formula with a floor of 8 and no leg wound effect. The body kind is
extracted as `AgentType::bodyKind` (X-COM's own agent types, filled in by hand, are kind 0).

**The first turn.** When a turn-based battle starts, the round routine (`0xB6E50`, called with 0;
v1.0 `0xB8C50`) sets every unit's current TUs (+0x5A) to a quarter of its TUs for the turn (+0x59,
integer division) before the first side's turn starts, and that side's units then get their full
TUs (`0xB9920`). The sides still waiting are caught with a quarter, so their reaction values
(section "Who reacts" in [battle-behaviour-spec.md](battle-behaviour-spec.md)) are low in the first
round. **OpenApoc** gave every unit its full TUs; the fork now applies the quarter in
`Battle::initBattle` (first run only, not on a loaded game). Found by comparing with upstream
PR #1812.

### 3.7 "Not enough TU's" messages

When the charge for one of these orders fails (`0xBADA0`, reserves counted), and the unit is the
current player's and it is its side's turn, the original shows the text followed by the action's
cost, without the unit's name (the reserve message of 3.5 may come first):

| Order | Cost | Text | Site |
|---|---|---|---|
| Throw (on the click itself) | 20% | 35.103 "Not enough TU's - TU cost per throw: " | `0x3F002` |
| Medikit, per wound | 37.5% | 35.108 "... per wound: " | `0x40068` |
| Teleporter | 55% | 35.109 "... to use: " | `0xAA41B` |
| Motion scanner | 10% | 35.110 "... to activate: " | `0x3EB61` |
| Psi attack | 10% | 35.111 "... per attempt: " | `0x3F505` |

A psi attempt costs 10% of the turn's TUs in the original, charged after the psi energy check and
before the attack, so a failed attempt is paid for too. **OpenApoc** charged no TUs for psi and
had only the pick-up message (`aequipscreen.cpp`). `BattleUnit::checkActionTU` (the check and
message, called by the battle view for throw, medikit and teleporter and by the scanner's use) and
`BattleUnit::orderPsiAttack` (used by the player and the AI) now do this.

## 4. Throwing

### 4.1 Range

`0x7E3C0` gives the throw power P of a unit and an item. s is the unit's strength (+0x71):

- from the left hand (item record +5 = 1) s = s x 9 / 10;
- for a humanoid body kind (+0x45 below 2), a fatal wound in the throwing arm (right arm for the
  right hand, left for the left) makes s = s / 4; an item not in a hand is weakened so only when
  both arms are wounded;
- with w the item's weight (`0x5AE80`), in integers:
  `P = (7s / 160 + 16) x (49s² / 25 - w²) / (49s² / 25 + 128 w²)`, 0 if below 1.

`0x80310` turns P into a range R in tiles, `round(250 P² / 121) / 24`, and a rise H in levels,
`round(125 P² / 121) / 40`. A throw is refused with "Too far to throw" (35.104) when the target is
more than R tiles away across the map (dx² + dy² > R²) or more than H levels above the thrower
(`0x3F3E6`..`0x3F446`); otherwise, when the arc simulation `0x7E4E0` finds no clear path, with
"No arc of throw" (35.105). The AI uses the same routines.

Examples: strength 60 and weight 3 give P = 15, 19 tiles and 5 levels; strength 100 gives P = 18
and 27 tiles; strength 20 cannot throw weight 30 at all.

**OpenApoc** used a made-up range (`strength / (weight - 1) - 2` plus a height term, at most 30,
anything of weight 2 or less 30 tiles) with no hand or wound effect. `AEquipment::getThrowPower`,
`getThrowRange` and `getThrowRise` hold the original's numbers for a unit's throw; its own arc
solver is kept. Launchers keep OpenApoc's distance check.

### 4.2 Accuracy

`0x80110` gives the throw error, fed to the same scatter routine as a shot's error (`0x64050`).
It is the square root of the sum of the squares of:

1. twice the unit's miss figure (+0x8E), multiplied by the movement factor of section 1, 0.8
   kneeling or 0.6 prone, and 1.1 when thrown from the left hand;
2. the injury term of section 1;
3. for humanoid kinds, 150 per fatal wound in the throwing arm (both arms when not in a hand);
4. 200 berserk, 1000 with a brainsucker on the unit.

There is no weapon, fire mode, flying, big item or cloaking term. A soldier of accuracy 60
throwing while standing still has an error of 64 (OpenApoc's accuracy 36).

**OpenApoc** used the unit's accuracy alone (60 in the example), so throws were far more accurate
than in the original. `AEquipment::getThrowAccuracy`.

### 4.3 Stance

The throw order (`0x3F19F`..`0x3F370`) starts the throw at once: it neither reads nor changes the
unit's stance, so a kneeling or prone unit throws from where it is and stays so, and pays only the
20% of the throw.

**OpenApoc's** throw animation needs a standing unit. The ThrowItem mission now stands the unit
up and puts it back in its stance afterwards (`BattleUnitMission::returnBodyState`) without
charging the stance steps.

## 5. Firing at a tile

When a unit is ordered to fire at a tile (`0x3E806`..`0x3E8A0`; the same at `0x610E3`), the target
point is the tile's corner (x 24, y 24, z 40 voxels) plus the aim offset of the tile's feature, or of
its ground when it has no feature. The offset is three signed bytes at +0x37..+0x39 of the map part
record, which the extractor called `unused01`. Typical values: floors (11, 13, 1), walls
(1, 12, 11) and (12, 1, 11), features at their middle.

**OpenApoc** aimed at a fixed point a quarter of a level above the middle of the tile, so shots
at a desk or a crate passed over or under it. The extractor now keeps the offset
(`BattleMapPartType::aimOffset`) and `BattleUnit::getTileAimPosition` aims at it; a tile with no
ground or feature keeps OpenApoc's point. Firing parallel to the ground (the
AllowForceFiringParallel option) is an OpenApoc control and is unchanged.

## 6. Stamina

Stamina is a byte on the original's scale (max +0x68, current +0x69, up to 200); OpenApoc keeps it
x10 internally. Values below are the original's.

### 6.1 Turn start

At the start of its side's turn, before its TUs are restored (`0xB71AF`..`0xB7211`), a unit
recovers `max(1, max / 64) x ((TU left x 400 / max TU) / 36)`, capped at its maximum: 11 x max / 64
for a unit that did nothing, max / 64 for one with 9% of its TUs left, nothing below.

**OpenApoc** gave 2 x max / 64 with 18% or more left, half that from 9%, so a resting unit
recovered at most 3% a turn instead of 17%. `BattleUnit::getTurnStaminaRecovery`.

### 6.2 The stamina period

Once a second of game time (every 36 counts of the battle clock, `0x65287`..`0x653B6`), in both
modes:

- a unit standing still recovers max(1, max / 64), in real time only;
- a moving unit loses 1 if it fired since the last period, 1 if it is prone, and 3 if it is
  running and not flying. What is lost is added to the stamina spent for experience.

**OpenApoc** had the real-time part (without the firing term, and running drained flyers too) and
in turn-based play charged a made-up amount per tile (6 running, 8..9 prone, from a forum
estimate). `BattleUnit::updateStamina` now runs the period in both modes; `BattleUnit::exertion`
marks a shot.

### 6.3 Movement cost

The cost of a step (`0x46F71`..`0x46FFC`) is the tile cost x distance, times a factor, divided by 4:

- running: 1 with stamina 20 or more, else 2 (the walking cost);
- walking: the unit's movement speed, at most 2;
- prone: 3 with stamina 5 or more, else the movement speed.

The movement speed (+0x100, `0x5B0E0`) is the base speed (+0xFE: TUs / 8, rounded up only above
a half, 5..14; set at `0x1FDC0`) slowed by the weight carried with the TU formula of section 3.6,
-1 for a humanoid with a leg wound, at least 1. A soldier with 60 TUs has speed 7, so an exhausted
crawl costs 7/2 of a walking step instead of 3/2.

**OpenApoc** halved the running cost while the unit could run at all (stamina above 0.5) and had
no exhausted crawl. `BattleUnit::getMovementSpeed`.

## 7. Pausing out-of-turn activity

The turn-based control panel (`0xBA340`) binds a key (the README's spacebar) to `0xBA640`, which
switches the game speed (`0xE6C24`) between 0 and 2 and shows 35.97 "Out of turn activity paused"
or 35.98 "Out of turn activity restarted". At speed 0 nothing moves, so the other side's turn,
seen or hidden, can be stopped and looked at.

**OpenApoc's** spacebar already paused and resumed, without the messages, but behind the hidden
movement screen the battle ran 16 ticks a frame whatever the speed, so hidden movement could not be
paused. Now the hidden movement screen honours the pause and says so (a label on
`battle/hidden.form`), and in turn-based play the spacebar puts the original's message in the
ticker.

## 8. Falling

When a falling unit lands (`0x84C30`, at `0x85640`..`0x856C8`), unless it is a brainsucker (unit
kind 2), the height it fell, d in height units (40 a level), is checked: over 41, it takes
max(1, (d - 40) / 2) damage of type 17 "Falling Object" to body part 1, the body (the legs are
part 0, whose wounds are +0x52; aim-and-cap-spec.md B.2), through the normal damage routine
`0x5F240` (armour and shields count). The damage is passed as it is: neither the landing nor the
damage routine rolls it (the 50..150% roll belongs to the projectile routine). So a one-level drop
does nothing, two levels 20, three 40.

**OpenApoc** dealt no fall damage (a FIXME where the unit lands). `BattleUnit::fallStartZ` keeps
the height the fall (or a leap) started from, and `BattleUnit::getFallDamage` gives the damage.
Until 2026-12-25 the fork dealt it to the legs with the 50..150% roll; now
`BattleUnit::applyFallDamage` deals it exactly to the body, so the limb cap does not cut it (test:
tests/test_og_limb_cap.cpp).

## 9. Recharging items in turn-based play

The recharge routine `0x5A7E0` gives every item its recharge value (a weapon's built-in payload:
weapon record +6..+8, e.g. 1 for the Disruptor Gun, Devastator Cannon, Stun Grapple and Power
Sword; a general item its own, e.g. 40 for the teleporter), up to its rounds. In real time it runs
every 4 seconds. In turn-based play the round loop `0xB6E50` (the whole turn-based game: each
side's turn through `0xB70D0`, then the between-round timers) runs 400 counts of the battle clock
after every full round (`0xB6F80`..`0xB7099`) and calls the recharge at each whole second of it
(`0xB7088`): 11 times a round, 12 when the clock's remainder adds up. A Disruptor Gun (28
rounds) gets back 11 a round; a Stun Grapple (5) or a teleporter is full again.

So it is once per full round, not once per side's turn (settling the second audit's I1 question):
`0xB6E50` is entered once from the main loop (`0x109E6`/`0x109F5`, on entering turn-based play or
on load) and loops over the rounds itself.

**OpenApoc** refilled every recharging weapon to full at each of its owner's turns (`rechargeTB`
set to the rounds by the extractor), so a Disruptor Gun never ran dry. `AEquipment::updateInner`
now adds the 400 counts at each turn-based update (one a round for every item) and recharges once
per 144 ticks of them, carrying the remainder. The Disruptor Shield keeps OpenApoc's rule (morale
and shields lane).

## 10. Lifts, jumps and leaving the map

**Gravity lift.** In the step charge of 6.3, when the step changes level and the unit's own tile
has a gravity lift (`0x4C530`: ground or feature +0x48), the mode factor is skipped: tile cost x
direction factor / 4, i.e. 4 x 2 / 4 = 2 TU a level in every mode. The direction factor
(`0x49B00`) is 2a + b + c for the sorted distances a >= b >= c. **OpenApoc** charged a lift level as
a normal vertical step (4 walking, 2 running, 6 prone). `BattleUnitMission::getStepCost`.

**Jumps.** The original has no jump term: a jump over a one-tile gap costs what two tiles cost, 8
TU walking straight and 12 diagonally, whether it is one step of two tiles (direction factor 4 or
6) or two steps of one (2 + 2, or 3 + 3), so the question of how the original stores a jump does
not change the cost. **OpenApoc** charged twice that (16 / 24). `BattleUnitMission::getJumpCost`;
the mode factor still applies (half running).

**Leaving the map** (`0x22670`). A unit leaves when its order's destination tile is an exit (one
of the last four ground parts) and either it stands on it, or it can fly (agent type flag +0x42
bit 2, kept at unit +0x2BC), it is on the destination's level, the destination is on the map's far
x or far y edge, and it is within one tile of it in x and y. **OpenApoc** only let a unit leave on
the exit tile itself, so a flyer that could not settle there stayed. `BattleUnitMission::
flyerAtEdgeExit`, checked when a move order that allows leaving ends.

## 11. Cloaking field and motion scanner

### 11.1 Cloaking field

`0x75FA0`: a unit is cloaked whenever either hand holds a Personal Cloaking Field (general item
26). It cannot be switched on or off, there is no delay, and firing does not uncloak it.
**OpenApoc** needed 2 seconds in hand first and restarted that wait after every shot. Now
`BattleUnit::updateCloak` cloaks at once while the field is held.

### 11.2 Motion scanner

Only the selected unit's scanner is shown, while it is conscious and has a scanner in use in a hand
(`0xA10A0`). The grid is 41 x 41 tiles centred on the holder.

- **Real time** (`0xA1150`, once per battle clock count, so faster at higher game speed): a cycle of
  six steps. Step 0 keeps the snapshot, step 2 takes a new one (`0xA0C60`): 10 for every tile of
  every unit whose whole footprint is inside (any level), plus the size byte (+0x3A, OpenApoc's
  `BattleMapPartType::size`) of the ground, both walls and the feature of every tile on the
  holder's level. Step 4 (`0xA0FF0`) adds the change between the two snapshots to each display
  cell; a cell of 15 or more becomes 14, any other lit cell fades by 1. So moving units light up
  (large ones in full), as do doors and parts that change, and everything fades in about 2
  seconds. When a holder's scanner first shows, a snapshot is taken at once.
- **Turn-based** (`0xA1280`, every frame): the display is cleared, and every unit within 20 tiles
  in x and y adds half the tiles it moved since its side's turn began (+0x61) to its cell, at most
  14 a cell. The original puts the holder one cell right of and below the centre it uses in real
  time (index 882 = 21 x 41 + 21 for a centre at 20), so the picture shifts by a cell between the
  modes; this is not copied.
- Switching a scanner on costs 10% of the TUs in turn-based play (3.2, 3.7).

The screen shows 38 x 39 of the grid, two pixels a cell, with the holder under the unit icon.

**OpenApoc** lit the tile a unit entered for half a turn (one tile for large units), relit every
unit whenever the holder moved and ignored map parts; turn-based it showed 5 + 2/3 of the tiles
moved by the fastest unit in a cell. `BattleScanner` now holds the original's display and
snapshots; `BattleScanner::getTurnBasedGrid` gives the turn-based picture.

Switching an item on in one hand (`0x3EAAD`..`0x3EDBE`) in turn-based play first asks `0xA9790`
whether either hand's "in use" slot holds a weapon that is loaded with rounds left (or unlimited
ones); if so, the other hand's "in use" slot is cleared. The hand being switched on holds the
device, so in practice: a gun firing from the other hand stops. Real time keeps both.
`BattleUnit::switchOffOtherHand`, called when the motion scanner or the medikit is switched on,
stops the unit's attack when the other hand's loaded weapon is firing.
