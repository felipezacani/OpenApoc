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
4. **Wound term:** for humanoid units (+0x45 below 2), 150 for each fatal wound in the arm of the
   firing hand; for other units, 100 for each fatal wound (`0x22140`).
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
= 100 - 100 x the root). It has no acceleration, so a moving unit is at full pace.

## 2. Real-time fire rate

Each hand has a timer (+0x250 right, +0x252 left). After a shot the fire routine `0x615A0` sets
the hand's timer (`0x61EDC`) to F for a snap shot, F / 2 (rounded down) for auto fire and 2F for
an aimed shot, F being the payload's fire delay (payload record +8). Every frame the timers count
down by the game-speed value (`0x63560`); the hand fires again when its timer is 0. So the time
between two shots is F, F / 2 or 2F battle time units (1/36 s each at normal speed).

The TU cost of a shot in turn-based play is a separate rule (aimed F%, snap F/2 %, auto F/4 % of
the turn's TUs, at least 1).

**OpenApoc** stores F x 4 as the payload's `fire_delay`, in its own ticks (144 a second). The
interval is therefore F, F / 2 or 2F times 4 ticks (`AEquipment::startFiring`); OpenApoc used
`fire_delay / mode` (aimed F, snap F / 2, auto F / 4 in the original's units), twice the
original's rate in every mode.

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

**OpenApoc** (`BattleUnit::getPercentageCost`, `AEquipment::getFireCost`) computes the same
quarter-percent costs with the minimum of 1.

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
