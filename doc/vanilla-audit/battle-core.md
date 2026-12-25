# Vanilla gap audit: the battle's core rules (TACP)

Reference: TACP GOG build (`elf/TACP_GOG.elf`). OpenApoc: fork master `400d4878`.
Not redone here: battle AI, damage, combat experience.

Conventions used below:

- Unit record fields are offsets in the 0x49C-byte battle unit (array `0x109ED0`). Fields found here:
  +0x58 base TU, +0x59 max TU, +0x5A current TU, +0x5C shot reserve (-1 none, 1 auto, 2 snap,
  3 aimed), +0x5E kneel reserve, +0x52+part fatal wounds (part 0 legs, 1 body, 2 left arm, 3 right
  arm, 4 head; this numbering matches the armour pieces' sub-index in the item table `0x2B2854`),
  +0x68/+0x69 max/current stamina (original scale, 0..200), +0x6A stamina spent, +0x6D reactions,
  +0x71 strength, +0x8E accuracy as a miss figure, +0xF8 current movement speed (accelerates
  towards the target speed +0x102), +0x100 movement speed, +0x21C stance (0 standing, 1 kneeling,
  2 prone), +0x21E movement mode used for the TU charge (0 crawl, 1 walk, 2 run), +0x222
  behaviour (0 safe, 1 cautious, 2 aggressive), +0x226 fire mode (0 none, 1 auto, 2 snap,
  3 aimed), +0x228 target stance, +0x250/+0x252 per-hand fire timers, +0x2BD flying.
- Weapon figures come from the agent payload table (base `0x2B1EF4`, 38 bytes, the same records
  OpenApoc's extractor reads as `AgentPayloadData`): +6 accuracy, +8 fire delay (F below),
  +0x10 range.
- The TU charge routine `0xBADA0` takes a cost either in TUs, or (flag set) in quarter-percent of
  max TU: cost = max TU x c / 400, at least 1. So "c = 0x28" is 10% of max TU.
- Game speed step `0xE6C24`: 0 pause, 1 slow, 2 normal, 4 double. Every per-unit timer counts
  down by this step each tick (fire timers at `0x63560`).

## 1. Feature table

| # | Feature | OpenApoc status | Impact | Effort | Confidence |
|---|---|---|---|---|---|
| 1 | Max TU per turn (base TU, encumbrance by weight vs strength) | correct (same formula) | - | - | high |
| 2 | TU floor (original 10, OpenApoc 8) | wrong | low | S | high |
| 3 | Leg wound costs 10 TU per turn | missing | medium | S | high |
| 4 | Walking TU per tile (4 straight, 6 diagonal, x terrain cost) | correct | - | - | high |
| 5 | Running TU (half of walking) only while stamina >= 20 (orig.) | partial (OpenApoc halves until stamina is almost 0) | low | S | high |
| 6 | Crawling TU (1.5x walking); exhausted crawl (stamina < 5) costs x speed | partial (no exhausted case) | low | S | medium |
| 7 | Turning: 1 TU per 45 degrees | correct | - | - | high |
| 8 | Stance change: 10% of max TU per step | wrong (flat 8 / 16 TU) | medium | S | high |
| 9 | Fire cost per mode (aimed F%, snap F/2 %, auto F/4 % of max TU, min 1) | correct | - | - | high |
| 10 | TU reserve: auto reserves 3 auto shots; every shot reserve +4 TU; kneel reserve 10% | wrong (1 shot, no +4, kneel 8 TU) | medium | S | high |
| 11 | Reserve blocks an action: message "TUs reserved for ..." and fire mode set to the reserved mode | missing | low | S | medium |
| 12 | Throw cost 20% of max TU | wrong (18%) | low | S | high |
| 13 | Pick-up 10%, medikit 37.5% per wound, activate items 10%, psi attempt 10%, teleporter 55% | correct | - | - | high |
| 14 | "Not enough TUs - TU cost per throw / wound / use / activate / attempt" messages | partial (only the pick-up one) | low | S | high |
| 15 | Stamina recovery in real time (max/64 per period when standing) | correct (same tiers) | - | - | medium |
| 16 | Stamina recovery in turn-based play (max/64 per 9% of TU left, up to 11x) | wrong (at most 2x max/64) | medium | S | high |
| 17 | Stamina drain (time-based in both modes: run -3, prone -1, exertion -1 per period) | partial (TB charged per tile with community values) | low | M | medium |
| 18 | Aiming error terms (stance, fire mode, flying, berserk, wounds, weapon accuracy, two-handed) | mostly correct (wound term by inventory, not body kind; fixed) | low | S | high |
| 19 | Aiming error: health term divides by max health | wrong (OpenApoc divides by current health) | high | S | high |
| 20 | Aiming error while moving: by current speed (walk ~ run, x1.25) | wrong (walking 0.95) | medium | S | medium |
| 21 | Big-item penalty when either hand holds a big item | partial (only when the firing weapon is big) | low | S | high |
| 22 | Aiming error 1000 while unit byte +0x2E is set (probably a brainsucker on the head) | missing | low | S | low |
| 23 | Cloaked target: +2000/(d+3) aiming error | correct | - | - | high |
| 24 | Real-time fire rate (per-hand timer: snap F, auto F/2, aimed 2F original ticks) | wrong (half of that with the fork's tick convention) | high | S | medium |
| 25 | Throw range formula (strength, weight, off hand x0.9, wounded arm /4) | wrong (made-up formula) | medium | M | medium |
| 26 | Throw accuracy (`0x80110`: twice the miss figure, stance, movement, left hand x1.1, wounds) | wrong (plain accuracy) | medium | S | high |
| 27 | Reaction fire trigger rule (reactions x TU / max TU, strictly higher; on each tile, shot, explosion) | partial | medium | M | medium |
| 28 | Reaction choice by behaviour (safe moves away, cautious fires and/or moves, aggressive fires) | missing | high | M | medium |
| 29 | Behaviour setting (safe / cautious / aggressive) effect on the player's units | missing (stored, unused) | high | L | medium |
| 30 | Vision: range budget along the ray, smoke and gas eat into it, cloak halves it | partial (fixed 20 tiles, smoke budget present) | medium | M | low |
| 31 | Vision cone | not checked (OpenApoc: 90 degrees) | - | - | - |
| 32 | Speed settings pause / slow / normal / double (step 0/1/2/4) | correct | - | - | high |
| 33 | Battle starts paused in real time | correct | - | - | medium |
| 34 | Pause during hidden movement and out-of-turn activity (spacebar / button) | missing | medium | S | medium |
| 35 | "Execute remaining movement orders" prompt, auto-execute option | prompt correct; the option was stored but never read, **fixed** (end of turn carries the orders out without asking) | - | - | high |
| 36 | Hidden movement screen | correct | - | - | high |
| 37 | "No active units. End of turn." at turn start | not checked in OpenApoc | low | S | medium |
| 38 | Grenade priming in turn-based play (now / end of turn / turns) | correct | - | - | high |
| 39 | Squads (6), squad assignment, group vs single-file move | present; formation shape not compared | low | - | low |
| 40 | Fire permission | different (OpenApoc adds a separate cease-fire setting; the original only has "No shot" fire mode) | low | - | high |
| 41 | Messages "Always pause to display", "Center and pause game" | present | - | - | medium |
| 42 | Unit falling damage | not checked (OpenApoc deals none, `battleunit.cpp:2982` FIXME) | - | - | - |
| 43 | Doors, gravity lifts, jumping, flying TU costs | not checked | - | - | - |
| 44 | Reload in real time / turn-based | not checked | - | - | - |
| 45 | Keyboard and mouse controls | not checked beyond the spacebar | - | - | - |

## 2. Gaps

### 2.1 Health term of the aiming error (high, confidence high)

Original (`0x63C90`): the aiming error is the square root of the sum of squares of several terms;
the health term is (max health - health) x 100 / max health (`0x63E31`..`0x63E48`, +0x62 max,
+0x64 health). A soldier at half health gets 50.

OpenApoc (`game/state/shared/aequipment.cpp:239`): `(current_stats.health - modified_stats.health)
/ modified_stats.health`. `modified_stats.health` is the current health, so at half health the term
is 1.0 (100), at a quarter 3.0 (300, accuracy 0). Wounded soldiers shoot far worse than in the
original.

**Fixed** on the fork ("Battle: Aiming injury term divides by maximum health"); rule in
[battle-rules-spec.md](../battle-rules-spec.md) section 1.

### 2.2 Real-time fire rate (high, confidence medium)

Original: after a shot the hand's timer (+0x250 + 2 x hand) is set to F for snap, F / 2 for auto,
2F for aimed (written at `0x61EDC`, end of the fire routine `0x615A0`), and counts down by the game-speed step
each tick (`0x63560`). F is the payload's fire delay.

OpenApoc (`aequipment.cpp:285`): `fire_delay / mode` with `fire_delay = F x TICKS_MULTIPLIER`
(`extract_agent_equipment.cpp:776`) and mode 1/2/4, so aimed = F, snap = F / 2, auto = F / 4 in
original ticks. With the fork's own convention (one original tick = 4 OpenApoc ticks,
`doc/README.md` "Time"), every mode fires twice as fast as in the original. The TB TU cost of a
shot is right; only the real-time interval differs. Confidence is medium because the tick
convention is an assumption shared with the AI port, not checked against the original's frame
rate.

Checked 2026-12-24: the main loop waits for the next BIOS clock tick (18.2 a second) before each
frame and normal speed steps the timers by 2, so the battle clock runs at about 36 units a second
and the claim stands. **Fixed** on the fork ("Battle: Real-time fire rate follows the original's
hand timers"); rule in [battle-rules-spec.md](../battle-rules-spec.md) section 2.

### 2.3 Behaviour setting and reactions (high, confidence medium)

Original:
- Turn-based reactions (`0xBCDC0`), run when a unit enters a tile (`0x462BA`), fires (`0x613BE`,
  only if TUs were spent), throws or explodes something (`0x84C06`, `0x85292`; the last one lets
  units react to an attacker they have not seen). Each other unit gets a chance when: it is alive
  and conscious, hostile, not a civilian, its organisation has seen the acting unit (flag on the
  acting unit +0x25E + organisation) or it is the target, and its reactions x TU / max TU is
  strictly higher than the acting unit's. No random roll. The unit must afford the reaction
  (`0xBD170`: a shot in its fire mode for aggressive units, 2 TUs otherwise).
- What it does depends on its behaviour (`0xBD3E0`): safe units only move away (`0xBD540`),
  cautious units fire if the target is in the weapon's range (`0xBD6B0`) and also move if TUs
  allow both, aggressive units only fire. Chrysalises and queenspawn never fire a reaction;
  brainsuckers and poppers have their own reaction (jump / explode). During the reaction a unit
  with stamina >= 21 runs.
- In both modes the per-unit behaviour routine (`0x65D70`, called from the per-tick unit update
  at `0x65062`) branches on the behaviour setting (+0x222) for every unit; the branches call
  cover, pursue and return-to-position routines (`0x66D30`, `0x6CDD0`, `0x6A730`, `0x69C30`). Not
  analysed further.

Reactions **Fixed** on the fork in turn-based play ("Battle: Turn-based reactions follow the
original's rules and the behaviour setting"): who reacts (side has seen the actor, strict value,
affordability, explosions), and safe / cautious / aggressive choosing between moving away and
firing, turning to an actor outside the view cone. The cover tile (`0x67110`, `0x673A0`,
`0x214E0`, `0x67930`), the line-of-fire tolerance, the run at stamina 21, the cautious "move
instead of fire", the real-time positioning of `0x65D70` and the target choice `0x67B60` are
**Fixed** too ("Battle: The engine's positioning, reactions and target choice as in the
original"); see [battle-behaviour-spec.md](../battle-behaviour-spec.md) sections 2 to 5.

OpenApoc:
- `Battle::giveInterruptChanceToUnit` (`game/state/battle/battle.cpp:2870`..`2896`) has the same
  reaction value test, but the receiver must see the acting unit itself (`battle.cpp:2862`), lets
  the general AI decide what to do, and limits it to the TUs above the acting unit's reaction
  value (`getTULimit`). No reactions to unseen attackers from explosions.
- `BattleUnit::behavior_mode` is only stored (`battleunit.cpp:5581`) and shown
  (`battleview.cpp:2116`); `UnitAIDefault` ignores it, so the safe / cautious / aggressive
  buttons do nothing for the player's units.

### 2.4 Stance changes and TU reserve (medium, confidence high)

Original:
- Stance change (`0x45FE1`..`0x460AC`): each step costs 10% of max TU. Kneeling with the kneel
  reserve set pays from the reserve and refunds if the stance did not change.
- Reserve (`0xBB000`): auto reserves 3 auto shots (F x 3 quarter-percent), snap one snap (F x 2),
  aimed one aimed (F x 4), and any shot reserve adds 4 TUs; the kneel reserve adds 10% of max TU.
- When an action fails only because of the reserve (`0xBADA0`), the game shows the unit's name
  with "TUs reserved for ..." (strings 35.72..35.78) once per unit per turn and sets the unit's
  fire mode to the reserved one.

OpenApoc: stance costs are flat 8 TU per step, 16 prone to standing
(`battleunit.cpp:1386`..`1430`); the reserve is one shot of the chosen mode
(`battleunit.cpp:1291`) and the kneel reserve is the 8-TU kneel cost (`battleunit.cpp:1318`);
no reserve message.

Reserve and reserve message **Fixed** on the fork ("Battle: TU reserves as in the original, with
the reserve message"); rules in [battle-rules-spec.md](../battle-rules-spec.md) sections 3.4 and
3.5. The original also counts the reserve when firing, which OpenApoc did not.

Stance cost **Fixed** on the fork ("Battle: Each stance step costs 10% of the turn's TUs");
rule in [battle-rules-spec.md](../battle-rules-spec.md) section 3.3.

### 2.5 Turn-based stamina recovery (medium, confidence high)

Original (`0xB71AF`..`0xB7211`, turn start): stamina += max(1, max stamina / 64) x
((TU left x 400 / max TU) / 36), capped at max. A unit that did nothing recovers 11/64 of its
maximum (17%); one with 9% of its TUs left recovers 1/64.

OpenApoc (`battleunit.cpp:2428`..`2434`, run before the TUs are restored): 2 x max/64 with 18% or
more TUs left, half that with 9..18%, nothing below. Resting units recover at most 3% per turn.

**Fixed** on the fork ("Battle: Stamina as in the original"); rule in
[battle-rules-spec.md](../battle-rules-spec.md) section 6.1.

### 2.6 Leg wounds and the TU floor (medium / low, confidence high)

Original (`0xB9920`, turn start): max TU = base x (16s^2 - w^2) / (16s^2 + w^2) (rounded), then
-10 for humanoid units (+0x45 <= 1) with a fatal wound in the legs (+0x52), then at least 10.

OpenApoc (`game/state/shared/agent.cpp:836`): same formula, floor 8, no leg wound penalty
(`fatalWounds[BodyPart::Legs]` is never read).

**Fixed** on the fork ("Battle: A leg wound costs humanoids 10 TU, floor 10 TU"); rule in
[battle-rules-spec.md](../battle-rules-spec.md) section 3.6. The original's floor wraps for a unit
below 10 TU (unsigned byte); that bug is not copied.

### 2.7 Aiming error while moving (medium, confidence medium)

Original (`0x63CE9`..`0x63D74`): not moving x0.8; current speed below speed / 5 x0.95; above
2 x speed / 5 x1.25; otherwise x1.0. The target speed is the full movement speed when running,
half when walking, a third when crawling (`0x90990`, `0x4A711`), so a walking unit at full pace
is above 2/5 and gets x1.25 like a running one; a crawling one gets x1.0.

OpenApoc (`aequipment.cpp:165`..`179`): walking x0.95, running x1.25, prone movement x0.95.

**Fixed** on the fork ("Battle: Aiming while moving, with a big item and under a brainsucker");
rule in [battle-rules-spec.md](../battle-rules-spec.md) section 1.

### 2.8 Two other aiming terms (low)

- Big item (`0x63FB0`): the x1.4 applies when both hands hold something and either item is
  bigger than 4 cells. OpenApoc (`aequipment.cpp:211`) only when the firing weapon is big.
- A term of 1000 while the firer's byte +0x2E is set (`0x63F4A`). It is cleared in the
  brainsucker routine (`0x6BEC5`, `0x6C2B6`), so it is most likely "a brainsucker is on this
  unit". Not in OpenApoc. Confidence low.

Settled 2026-12-24: +0x2E holds the brainsucker sitting on the unit; a brainsucker looking for a
victim skips units with it set (`0x6BA0D`). Both terms **Fixed** on the fork (same commit as 2.7).

### 2.9 Throw range (medium, confidence medium)

Original (`0x7E3C0`): s = strength (+0x71); x0.9 when thrown from the second hand; /4 when the
throwing arm has a fatal wound. With w the item weight: P = (7s/160 + 16) x (49s^2/25 - w^2) /
(49s^2/25 + 128 w^2), at least 0. `0x80310` turns P into the maximum distance (float code, not
decoded; result / 40). The arc check is separate ("No arc of throw", `0x3F446`).

OpenApoc (`aequipment.cpp:931`): its comment calls the formula made up: strength / (weight - 1) - 2
plus a height term, capped at 30, anything of weight <= 2 goes 30 tiles. No hand or wound effect.

Settled 2026-12-24: `0x80310` gives the range in tiles `round(250 P² / 121) / 24` and the rise in
levels `round(125 P² / 121) / 40`. Throw accuracy (table row 26) is `0x80110`: twice the miss
figure with movement and stance factors, x1.1 from the left hand, injury, arm wounds, berserk and
brainsucker; OpenApoc used the plain accuracy. And the throw keeps the unit's stance (known-issues
section 3). All three **Fixed** on the fork ("Battle: Throw range, accuracy and stance as in the
original"); rules in [battle-rules-spec.md](../battle-rules-spec.md) section 4.

### 2.10 Small TU differences (low, confidence high)

- Throw: 20% of max TU (`0x3EFEB`); OpenApoc 18% (`battleunit.cpp:1363`). **Fixed** on the fork
  ("Battle: A throw costs 20% of the turn's TUs").
- Running at half cost needs stamina >= 20 (`0x46FE8`); OpenApoc only needs `canRun()`
  (internal stamina > 5, original 0.5) (`battleunitmission.cpp:2346`).
- Crawling with stamina below 5 costs tile x distance x movement speed / 4 (`0x46FBD`); not in
  OpenApoc (`battleunitmission.cpp:2351`). This and the running bullet above **Fixed** on the fork
  ("Battle: Stamina as in the original"); movement speed is +0x100 (TUs / 8, encumbrance, leg
  wound); rule in [battle-rules-spec.md](../battle-rules-spec.md) section 6.3.
- Every percentage cost is at least 1 TU in the original; OpenApoc's can be 0 for low-TU units.
  **Fixed** on the fork ("Battle: Percentage TU costs in quarter percent, at least 1"); the shot
  cost is also computed in quarter percent as in the original (`0x61B3D`), which OpenApoc did not
  (an auto shot of F = 15 was 3%, the original's 3.75%).
- The "Not enough TUs - TU cost per ..." popups for throw, medikit, use, activate and psi
  (`0x3F059`, `0x400D5`, `0xAA477`, `0x3EBBD`, `0x3F5FF`) are missing; OpenApoc only has the
  pick-up one (`aequipscreen.cpp:682`). **Fixed** on the fork ("Battle: Not enough TU messages, and
  psi attempts cost 10% of the TUs"). Also found: the psi attempt itself costs 10% of the TUs
  (`0x3F505`), which OpenApoc never charged. Rule in
  [battle-rules-spec.md](../battle-rules-spec.md) section 3.7.

### 2.11 Stamina drain model (low, confidence medium)

Original (`0x65287`..`0x653B6`, once per 36-tick period per unit, more often at higher game
speed): standing still in real time recovers max/64 (min 1); while moving, -1 with the exertion
flag (+0x104), -1 when prone, -3 when moving faster than half its speed (not when flying). The
drain part is not limited to real time, so in turn-based play stamina also drains by time spent
moving.

OpenApoc: real time matches (10/20/30 internal per second, -10 prone, -30 running,
`battleunit.cpp:2375`..`2420`); turn-based drain is per tile (6 running, 8..9 prone,
`battleunitmission.cpp:2384`..`2405`, from a forum estimate).

Settled 2026-12-24: the drain does run in turn-based play (the period is skipped only for a unit
held still by +0x47E, and the rest part checks the turn-based flag `0x27A0EA`); the exertion flag
+0x104 is set when the unit fires (`0x5C7FE`, from the shot routine), and running drains only
when not flying. **Fixed** on the fork ("Battle: Stamina as in the original"); rule in
[battle-rules-spec.md](../battle-rules-spec.md) section 6.2.

### 2.12 Vision range (medium, confidence low)

Original (`0x72530` loop, LOS ray `0x73780`, cone `0x63100`): a candidate must be within 1200
fine units (`0x1F1F0`, x/y at 24 per tile, z counted double); the ray then spends a budget of 1200
(1800 for unit kind 11) as it advances, smoke/gas/fire tiles add 8x or 4x their density to it,
and a target carrying a cloaking field starts it at 600. Spitters see anything within about 1.4
tiles regardless of facing. The exact per-step cost was not decoded, so the range in tiles is not
settled (between about 25 and 50 tiles).

OpenApoc: fixed 20 tiles (`battleunit.h:34`), halved for cloaked targets, smoke handled by a
budget in `TileMap::findCollision`. Same idea; the numbers are not confirmed.

Settled 2026-12-24: the ray pays 2 a fine step along an axis, 3 diagonally and 2 more for a step
in height, the same measure as `0x1F1F0`, so the range is 24 tiles along an axis, 16 diagonally
and 14 levels up. Kind 11 (psimorph) is the target, not the viewer; the spitter's 33-unit rule
skips the ray but not the view cone. **Fixed** on the fork ("Battle: Sight range as in the
original"); rule in [battle-vision-spec.md](../battle-vision-spec.md).

### 2.13 Pausing hidden movement (medium, confidence medium)

Original: in turn-based play the not-my-turn screen has a button (`0xBA36E`, handler `0xBA640`)
that toggles out-of-turn activity between paused (speed 0, "Out of turn activity paused") and
running (speed 2); the README says the spacebar pauses hidden movement.

OpenApoc: the spacebar toggles pause (`battleview.cpp:3170`), but while the hidden-movement screen
is up the update forces 16 ticks a frame whatever the speed (`battleview.cpp:1555`), so it cannot
be paused. Not tested in the game.

Settled 2026-12-24: `0xBA340` builds the turn-based control panel and binds the key to
`0xBA640`; the strings are 35.97 (paused) and 35.98 (restarted). **Fixed** on the fork ("Battle:
Hidden movement can be paused, with the original's messages"); rule in
[battle-rules-spec.md](../battle-rules-spec.md) section 7.

## 3. Open questions and things not covered

1. The original's frame rate in battle, to settle the real-time fire-rate comparison (2.2) without
   the fork's tick convention.
2. `0x80310`: how the throw power becomes a distance; throw accuracy.
3. The vision ray's per-step cost and the cone width (`0x4AE20`): settled, battle-vision-spec.md
   section 2 (seven sixteenths).
4. What the reacting unit does in `0xBDB20` (TU limit, number of shots). The real-time behaviour
   routine `0x65D70` per setting is settled (battle-behaviour-spec.md section 4).
5. The extra terrain cost in `0x49B80` (half of `0x49E10`, probably stairs or height) and how it
   compares with OpenApoc's `movementCostIn`.
6. In turn-based play, `0xBADA0` applies the tile's hazard (`0x7B090`) once per 4% of max TU
   spent, so acting in fire or gas hurts per action. Belongs to hazards; not compared.
7. Not looked at: falling damage for units, doors, gravity lifts, jumping and flying costs,
   reload, the turn order and "No active units. End of turn." in OpenApoc, the original's key map
   (only the README's spacebar note), formation shapes.
