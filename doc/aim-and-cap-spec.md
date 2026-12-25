# Real-time firing delay, fire mode changes, and the limb damage cap: behaviour of the original game

Behaviour notes written from analysis of the original battle program. They contain no original
code, decompiler output or disassembly.

## Source

- GOG battle program (`TACP.EXE` SHA-1 `48ef00969d8880a0a152de1b652853fa7ac27393`, flat ELF
  `elf/TACP_GOG.elf`), analysed 2026-12-25. All addresses are GOG addresses.
- Unit records: 60 x 0x49C bytes at `0x109ED0`. Fields used here: +0x32 / +0x34 right / left hand
  item, +0x45 body kind, +0x46 + 2P armour slot of part P, +0x52 + P wounds on part P, +0x62 max
  health, +0x64 health, +0x6D reactions, +0x6E reaction experience counter, +0x222 behaviour,
  +0x226 fire mode (0 no shot, 1 auto, 2 snap, 3 aimed), +0x250 / +0x252 right / left hand fire
  timer, +0x258 automatic target, +0x28E one-shot order at a unit, +0x290 the unit's focus target
  (command 10), +0x296 random-spot fire, +0x29E one-shot order at a tile, +0x479 arm state
  (0 at ease, 1 raising, 2 just fired, 3 weapon up, 4 lowering).
- Time: one original unit = 1/36 s at normal speed = 4 OpenApoc ticks (`TICKS_MULTIPLIER`).
  F below is the loaded payload's fire delay (payload record +8, table `0x2B1EF4`, 38 bytes).
- Fork state checked at fork master `a76a6964`.

## A. Real-time firing delay and fire mode changes

### A.1 The hand timers (confidence: high)

1. Each hand has its own timer (+0x250 right, +0x252 left), in original time units.
2. **Count-down.** Every unit update, before the firing step, `0x63560` (called at `0x64EAF`)
   takes the game-speed step (`0xE6C24`) off each non-zero timer, stopping at 0. This happens
   whatever the unit is doing: firing or not, any fire mode, any target.
3. **Ready.** The firing step (`0x60C00`) may fire a hand only when its timer is 0
   (`0x60D82`, `0x60DC5`).
4. **After a shot** the fire routine (`0x615A0`, write at `0x61EDC`; the fire-at-a-spot routine
   `0x62190` does the same at `0x6269C`) sets the firing hand's timer from the fire mode at the
   moment of the shot: auto (1) F / 2 (rounded down), aimed (3) 2F, snap (2) and no shot (0) F.
   This is where the fire rates come from: one shot per F, F / 2 or 2F units.
5. **Failed or withheld shots** set short retry delays instead: 4 units when the shot cannot be
   paid or the projectile cannot be launched (`0x61EFF`, `0x626F3`), 8 and 10 (`0x61F3A`,
   `0x61F65`) and 12 (`0x6201E`) on other failures, and 16 units (`0x60FC8`, `0x61018`,
   `0x612DD`, `0x61327`, `0x62727`) when the behaviour setting or the explosive check
   (`0x613D0`) holds the shot back.
6. **Priming on an attack order** (`0x64770`, called by the attack-unit command 6 at `0x3E367`
   and the attack-tile command 12 at `0x3E7C1`). In real time only, and only when the unit's
   weapon is not already up (arm state not 1, 2 or 3) and it has no one-shot order of that kind
   pending, each hand holding a loaded weapon gets timer = (interval for the current mode) - 6,
   at least 0. The value replaces whatever the timer held. The unit then raises its weapon.
7. **New automatic target** (target choice `0x67B60`, at `0x680A8`..`0x681FC`). When the choice
   (run every 36 units, and when a reaction starts) picks a target other than the current
   +0x258, each hand holding a weapon gets timer = max(timer, d), where
   d = (100 - reactions) / 3 (integer), halved in auto, doubled in aimed, unchanged in snap and
   no shot. The current timer is never shortened. Reactions 50 gives d = 16 units snap
   (0.44 s), 8 auto, 32 aimed.
8. Timers are zeroed when a unit is created (`0x153C1`, `0x20298`). No other code writes them.

### A.2 Fire mode changes (confidence: high)

1. The fire mode command (command 22, handler `0x3F658`), the combined settings command
   (`0x3FA11`), the shot reserve (`0xBAFB0`), the morale states (`0xB15DD`, `0xB16DC`,
   `0xB1A56`, `0xB1D0B`, berserk `0xBFF40`) and the other AI writers (`0xC0740`, `0xC0966`,
   `0xC0DFA`) write +0x226 and nothing else of the firing state. The AI's unit actions 108 and
   109 cycle the mode through command 22 (doc/battle-ai-spec.md, unit actions table).
2. Every writer of +0x250 / +0x252 is listed in A.1; none of them runs on a mode change.
3. So **a mode change neither restarts nor rescales a running timer.** The new mode is used at the
   next timer write: the next shot, the next priming order or the next target change.

### A.3 "No shot" (confidence: high for real time)

1. The firing step `0x60C00` returns at once (`0x60C27`..`0x60C4D`) when the fire mode is 0 and
   the unit has no one-shot order pending (+0x28E at a unit, +0x29E at a tile). So in no shot
   the unit stops firing at its automatic target (+0x258), at its focus target (+0x290) and at
   random spots (+0x296) immediately, even in the middle of a burst of shots.
2. Its timers keep counting down (A.1.2). When a firing mode is set again, a hand whose timer has
   reached 0 can fire at the next firing step; there is no new delay unless a new target is
   chosen (A.1.7).
3. Target choice keeps running in no shot, so the unit keeps its target, and its weapon stays up
   while it has one (it is lowered only with no target and both timers at 0, `0x64F23`).
4. A one-shot order given in no shot still fires, priced and timed as a snap shot (the cost jump
   table `0x61588` sends mode 0 to the snap case; the post-shot timer is F; the aiming error has
   no auto or aimed factor, `0x63DDA`).

### A.4 Side finding: the reaction experience counter (confidence: high)

The reaction counter that the end-of-battle gain divides by reactions (`0xB261A`:
min(counter / reactions, 5)) is +0x6E. It is raised only at `0x68151` and `0x681FC`: by one for
each hand holding a weapon, each time the target choice switches to a new target (A.1.7). It
counts target acquisitions, in both real time and turn-based play, not shots or hits. This
settles open question 2 of doc/combat-experience-spec.md.

### A.5 Comparison with the fork

| Rule | Fork now | Difference |
|---|---|---|
| Mode change while firing | Restarts the delay with the new mode's full interval: `AEquipment::update`, game/state/shared/aequipment.cpp:585-588 and 596-599 | **Yes.** The original leaves the timer alone. A unit whose mode changes more often than its interval never fires |
| After a shot | Next `updateFiring` calls `startFiring` with the mode current then (game/state/battle/battleunit.cpp:4285-4292, aequipment.cpp:334-363): F, F / 2, 2F x 4 ticks | Same, apart from using the mode a frame later |
| Timer when the attack stops | `stopFiring` zeroes it whenever the hand is no longer firing (aequipment.cpp:328-332, 570-604) | **Yes.** The original keeps counting the post-shot timer through target loss, stops and mode changes |
| Start of an attack | Always the full interval of the current mode (battleunit.cpp:4285-4292) | **Yes.** The original uses interval - 6 only for an explicit attack order when the weapon is down, and max(timer, reaction delay) when the automatic target changes |
| No shot (cease fire) mid-attack | Blocks only new attacks (unitaidefault.cpp:114, unitaibehavior.cpp:1180, unitailowmorale.cpp:61); `updateAttacking` (battleunit.cpp:4155) never checks `fire_permission_mode`, so a running attack goes on | **Yes.** The original stops all but one-shot orders at once |
| Retry delays | `WEAPON_MISFIRE_DELAY_TICKS` = 9 ticks (about 2 units, battleunit.cpp:4104-4113) | Minor: the original waits 16 units when a shot is held back, 4..12 on failures |
| Reaction experience | `reactionHits` is raised on a hit by a unit interrupting in turn-based play (battleunit.cpp:2250-2255) | **Yes**, see A.4 |

### A.6 What the fork would need

1. Remove the restart on mode change (aequipment.cpp:585-588 and 596-599). Keep `aimingMode`
   only as the mode of the last timer write, or drop it.
2. Keep each hand's timer running on its own: do not zero it in `stopFiring` or when the hand
   stops firing; count it down every tick (already done at aequipment.cpp:552-563). A hand is
   ready when its timer is 0.
3. After a shot, set the hand's timer to F, F / 2 or 2F (x 4 ticks) from the mode at the shot;
   do not set it again when the next attack starts.
4. When the player (or the AI through an attack order) orders an attack in real time and the
   unit's weapon is not up, set each loaded weapon hand's timer to max(0, interval - 6 units).
5. When the automatic target changes to a different unit, set each weapon hand's timer to
   max(timer, d) with d = (100 - reactions) / 3 units, / 2 in auto, x 2 in aimed, and raise the
   reaction counter by one per weapon hand.
6. While the fire mode is no shot (`CeaseFire`), a real-time attack on a unit must not fire;
   tile attacks that fire once may still go off, as snap shots. The unit keeps its target and
   its raised weapon.

Items 1 and 6 are what explains an AI unit that aims but never fires. Items 2 to 5 change the
fire rhythm in general and can be done separately.

### A.7 Not checked

- Turn-based play: whether the timers matter there (the game-speed step may be 0), and the fork's
  quarter-second "instant" delay in turn-based play (aequipment.cpp:338-341).
- `0x62140` sets a hand's timer to the mode's interval but has no caller found.

## B. The limb damage cap

### B.1 The rule (confidence: high)

In the damage routine `0x5F240` (arguments: unit, damage D, body part P, damage type), at
`0x5F5F7`..`0x5F627`:

- when the unit's body kind (+0x45) is below 2 and P is 0, 2 or 3,
- D = min(D, max health / 3), with max health +0x62 and integer division.

### B.2 Body parts (confidence: high)

The original numbers parts 0 legs, 1 body, 2 left arm, 3 right arm, 4 head (5 a sixth part of
some kind-2 aliens). Proof: armour of part P sits in slot +0x46 + 2P, filled from the armour
type's part byte that OpenApoc's extractor reads as `AGENT_ARMOR_BODY_PART_*` (0 legs, 1 body,
2 left arm, 3 right arm, 4 helmet); the wound counter routine `0x22140` sums +0x52 (part 0) as
the leg wounds, +0x54 and +0x55 (parts 2 and 3) as the arm wounds, +0x53 as body and +0x56 as
head; the hit-location routine `0x631E0` returns 0 for low hits, 4 for high ones and 1, 2 or 3
by the side hit. Mapped to the fork's `BodyPart` (game/state/rules/agenttype.h:34):

| Original part | Fork `BodyPart` | Capped |
|---|---|---|
| 0 | `Legs` | yes |
| 1 | `Body` | no |
| 2 | `LeftArm` | yes |
| 3 | `RightArm` | yes |
| 4 | `Helmet` | no |

So the cap is on the limbs: a single hit on the legs or an arm of a humanoid can take at most a
third of its maximum health.

### B.3 Which units (confidence: high for the field, medium for the names)

Body kind +0x45 is the agent type's kind byte, which the fork already extracts as
`AgentType::bodyKind` (tools/extractors/extract_agent_types.cpp:1070). From the agent type table
(CD data):

- kind 0: X-COM agents and specialists, gang leader, android, alien grey, all civilians,
  micronoid aggregate;
- kind 1: cult leader, politician, chief of police, corporate hood, police, gangster, cultist,
  building security, anthropod, skeletoid, spitter, megaspawn, psimorph;
- kind 2 (no cap): the corporate boss record, multiworm egg, brainsucker, multiworm, hyperworm,
  chrysalis, popper, queenspawn.

Kind-2 units get parts 0..3 by the side hit rather than as limbs (`0x631E0`), which is why the cap
leaves them out.

### B.4 Where it sits (confidence: high)

Order inside `0x5F240`:

1. no effect on a unit with no health (`0x5F280`);
2. shield (`0x5F28B`..`0x5F3AE`);
3. worn armour for kind 0 (`0x5F3B1`..`0x5F4AD`), natural armour for other kinds
   (`0x5F4B2`..`0x5F551`), the unit's own damage modifier (`0x5F553`..`0x5F585`);
4. the wound roll (`0x5F5A8`..`0x5F5F5`): D > max health / 8 and random(100) <
   D x 100 / max health, and no wound on part P yet, marks the hit as wounding. **It uses D before
   the cap;**
5. **the cap** (`0x5F5F7`..`0x5F627`);
6. D at or above health brings the unit down (`0x5F62C`, `0x60080`); otherwise D comes off
   health (from `0x5F68F`).

So the cap is after shield and armour (armour wear uses the uncapped D) and before the
knock-down check and the health loss. The AI's damage tally (`0x95880`, called at `0x5F226`)
gets the health actually lost, so the capped value.

### B.5 Stun and other paths (confidence: high)

- Stun (damage class 5 in the payload record) goes to its own routine `0x5FEA0` (from
  `0x5F1E6`), which never reads max health: **stun is not capped.**
- Everything else that calls `0x5F240` is capped the same way when it passes part 0, 2 or 3:
  projectiles (`0x5F200`) and burning, gas and blasts (`0x7B00F`, `0x7D625`), whose random part
  is often a limb. The stun overflow path at `0x7B2E8` passes the head for kind 0 and a random
  part for the others. Fire damage at `0x8472E` and `0x856C8` passes part 4 or 1 and is never
  capped.

### B.6 Comparison with the fork

`BattleUnit::applyDamage` (game/state/battle/battleunit.cpp:1986) and `applyDamageDirect`
(battleunit.cpp:1886) have **no cap**. Shield, armour and modifiers are at lines 2025-2116, the
cheat multipliers at 2118-2125, the AI tally at 2133-2137 (with the uncapped damage), the
explosive 1/8 stun split at 2140-2147, and the wound roll inside `applyDamageDirect` at 1931-1938
(on the damage it is given).

### B.7 What the fork would need

In `applyDamage`, after the cheat multipliers (line 2125) and before the "no damage" check and
the AI tally:

- if the damage type does not deal stun (`!damageType->dealsStunDamage()`), the unit's
  `agent->type->bodyKind < 2`, and `bodyPart` is `Legs`, `LeftArm` or `RightArm`:
  damage = min(damage, agent->current_stats.health / 3) (`current_stats.health` is the maximum);
- keep the wound roll on the damage before the cap: pass the uncapped value to
  `applyDamageDirect` for the roll (an extra argument), or decide the wound in `applyDamage`
  before capping;
- pass the capped value to `originalAI->unitHit` (the original's tally sees the health lost);
- hazards (`DamageSource::Hazard`) go through the same cap.

Side note, not part of the cap: the original makes a wound only on a part with no wound yet
(+0x52 + P is 0, `0x5F5E5`); the fork's roll (battleunit.cpp:1932) has no such condition. How
`0x5FA90` adds wounds was not analysed.
