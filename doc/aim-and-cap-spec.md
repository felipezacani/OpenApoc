# Firing delay, fire mode changes, automatic targets, the limb damage cap and wounds from hits: behaviour of the original game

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
- Fork state checked at fork master `a76a6964`; fixes on branch feat/e2e-fire (2026-12-25).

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

### A.5 Turn-based play (confidence: high)

1. The count-down `0x63560` runs for every conscious unit (health above stun, checked at
   `0x64E9A`) at every unit update in turn-based play too, by the game-speed step (2 during the
   turns, set at `0xB8CE9`, `0xB9428`, `0xB96CE`; 0 while paused, `0xBA640`). The 400-count
   simulation between rounds (`0xB6F80`..`0xB7099`) does not call it.
2. The firing step `0x60C00` runs in turn-based play only for the units of the side whose turn it
   is (`0x64EB4`..`0x64EE5`), gated by the hand timers as in real time. Priming (A.1.6) is real
   time only (`0x3E350`, `0x3E7AA`).
3. The target choice runs in turn-based play only for the active side's computer-controlled units
   (`0x65440`..`0x65487`: the unit's controller +0x24 is the computer's, `0xE6D64`); after a
   turn-based firing step the automatic target of a unit not under computer control is cleared
   (`0x61344`..`0x6138C`), so the player's units do not fire on their own in turn-based play.
4. A turn-based reaction shot (`0xBDC30`) raises the weapon and calls the fire routine `0x615A0`
   directly (`0xBDF32`), without looking at the hand timers; it may fire more than once.

### A.6 The fire mode panel and the attack commands (confidence: high)

1. The four fire mode buttons are one choice: their handlers `0xA6820`, `0xA6850`, `0xA6880`,
   `0xA68B0` send command 22 with 0 (no shot), 3 (aimed), 2 (snap) and 1 (auto); the panel
   (`0xA7DE5`..) lights the one button that matches +0x226. Their places (x 0x48, 0x65, 0x82,
   0x9F) are those of the fork's form (data/forms/battle/battle.form: no shot, aimed, snap, auto).
   This settles open question 9 of doc/battle-ai-spec.md: the AI's fire mode values are the
   panel's.
2. A left click on an enemy gives command 10, the focus target +0x290 (`0x415F0`). A right click
   on a unit gives command 6, a one-shot order at it (`0x416C0`, sets +0x28E and the hand +0x36);
   on a tile command 12 (`0x41720`, +0x29A..+0x29E). Both refuse while the unit moves faster
   than half its speed, or moves while prone.

### A.7 Fork (fixed 2026-12-25)

- **Timers on the unit.** `BattleUnit::fireTicksRight` / `fireTicksLeft` (saved) are the hand
  timers; `BattleUnit::update` counts them down by the ticks of the update while the unit is
  conscious, in both modes (game/state/battle/battleunit.cpp, after the item updates).
  `AEquipment` no longer keeps a delay, a ready flag or a mode (`readyToFire`,
  `weapon_fire_ticks_remaining`, `aimingMode`, `startFiring`, `stopFiring`, `isFiring` and the
  restart on a mode change in `AEquipment::update` are gone); `AEquipment::getFireInterval` gives
  F, F / 2 or 2F in ticks.
- **Ready and after a shot.** `BattleUnit::updateFiring` fires a hand whose timer is 0
  (`fireHandReady`) and then sets that hand's timer from the mode of the shot, taken before the
  shot so a reload cannot change F. In turn-based play a unit of a side whose turn it is not (a
  reaction) fires without waiting (A.5.4). The fork's quarter-second turn-based delay is gone.
- **Attack orders.** `BattleUnit::orderAttack` (unit and tile) is the player's and the battle
  AI's attack order (`BattleView::orderFire`, `BattleAIOriginal::actOnItem`). In real time, with
  the weapon down (`target_hand_state` at ease) and no order pending, it primes each hand holding
  a loaded weapon to max(0, interval - 24 ticks); it marks a one-shot order (`shotOrdered`,
  saved), cleared by the next shot or by `stopAttacking`.
- **New automatic target.** `BattleUnit::setAutoTarget` keeps +0x258 (`autoTarget`, saved) and
  applies A.1.7. It is called with the target choice's result by the default AI's automatic fire
  (`UnitAIDefault`, which also makes the focus it attacks the automatic target), the reaction
  (`UnitAIBehavior::think`) and the low-morale states (`getLowMoraleTarget`).
- **No shot.** `BattleUnit::getFireMode` is snap while the unit is in cease fire, used for the
  shot's cost (`getAttackCost`), accuracy (`AEquipment::fire`), timer and the AI's aiming-error
  inputs. In cease fire `updateFiring` fires only a pending order; otherwise it stops the attack,
  except that in real time a unit attacking a unit its side sees keeps its target and its weapon
  up. The fire mode buttons are one choice: "no shot" sets cease fire and stays set, aimed, snap
  and auto set the mode and fire at will; the panel shows none of the three modes for a unit in
  cease fire (game/ui/tileview/battleview.cpp).
- **Tests:** tests/test_og_fire_timer.cpp (priming, a mode change half way through an aimed
  interval, the timer running on after the attack stops, the new-target delay in each mode, no
  shot mid-attack and an order in no shot timed as snap, turn-based waiting and reactions, an AI
  anthropod whose fire mode changes every 20 ticks and still fires); tests/test_og_fire_rate.cpp
  (the intervals).

Kept differences:

- The retry delays after a failed or withheld shot: `WEAPON_MISFIRE_DELAY_TICKS` (9 ticks, about 2
  units) instead of 4..16 units (A.1.5).
- The fork's mouse: a right click in real time sets the focus and a left click in fire mode is a
  continuous attack on a unit (not the original's one-shot command 6); the attack on a unit keeps
  firing until the target is lost. Priming applies to that first shot.
- A unit in cease fire does not run the target choice in the fork (`UnitAIDefault` only turns it
  to an enemy), so it does not raise its weapon at a new enemy on its own; one that was attacking
  keeps its weapon up while its side sees the target.
- The attack commands' movement checks (A.6.2) are not modelled.
- The reaction experience counter (A.4) is raised in `BattleUnit::setAutoTarget` with the
  delay, one per hand holding a gun, grenade or popper (doc/combat-experience-spec.md); the delay
  goes to the same hands.

### A.8 Open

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

### B.6 Fork (fixed 2026-12-25)

`BattleUnit::applyDamage` (game/state/battle/battleunit.cpp) now, after the cheat multipliers and
the "no damage" check: rolls the wound on the uncapped damage (random 0..100 inclusive, only when
the part has no wound yet, see D) and passes the result to `applyDamageDirect`; then caps the
damage at `current_stats.health / 3` for `Legs`, `LeftArm` and `RightArm` of body kinds 0 and 1,
for every damage type that does not deal stun (`dealsStunDamage`), hazards included. The AI's
tally and the explosive 1/8 stun split get the capped value.

Falls: the landing passes the fall damage as it is to body part 1 (`0x856B9`..`0x856C8`: the
damage routine with part 1, type 17, no attacker; there is no damage roll in the landing or in
`0x5F240`, the roll belongs to the projectile routine). The fork dealt it to the legs with the
50..150% roll, so it would have been capped; `BattleUnit::applyFallDamage` now deals it exactly
to the body.

Test: tests/test_og_limb_cap.cpp (legs and arms capped for kinds 0 and 1, rolled and exact hits;
body, head, kind 2 and stun not capped; a fall of 40 takes 40).

## C. The automatic target choice

### C.1 The rule (confidence: high)

`0x67B60` (doc/battle-behaviour-spec.md 5 gives the score). In detail:

1. The weapon used for the explosive test is the first **usable** hand weapon, right hand first
   (`0x614C0`: kind 1 weapon, researched, loaded, rounds left). The choice is made with no usable
   weapon too, without the explosive test.
2. Candidates: an existing unit with health, not the unit itself, conscious; an alien skips units
   carrying a brainsucker (+0x2E set); when the usable weapon is the Brainsucker Launcher (general
   item 45) only an alien unit takes a target with it, and only a unit `0x6BEE0` accepts (unit
   kinds 0, 14..20, 22..24 and 27 whose +0x96 is not 2); then hostile, seen by the unit's side and
   at tile distance under 150.
3. No kind filter: chrysalises, eggs and other harmless aliens are automatic targets like any
   other (upstream issues #777 and #778 ask OpenApoc not to shoot at them; that would be an
   OpenApoc extra).
4. A candidate in the unit's six seen slots (`0x66BF0`) counts as in sight; others need the line
   of sight `0x68570`.
5. With no candidate, the current automatic target is kept when it still exists and is conscious
   and (`0x6820E`..`0x683AD`) either the under-fire flags +0x2A8 / +0x2A9 are set and the unit has
   a usable weapon, or the unit holds cover (hold timer +0x2A6 not 0) standing on its cover tile
   (+0x2A0..+0x2A4) and one of these holds: the hold timer is 2 or more and +0x102 is set; the
   target is the last unit to shoot at the unit (+0x288, with +0x286 set) or the last one it saw
   (+0x289); its side sees the target and it is within 25 tiles.
6. A new target delays the hands (A.1.7) and raises the reaction counter (A.4). With a target and
   a usable weapon, a unit at ease that stands (or moves at most half its speed, and not prone)
   raises its weapon (`0x683C8`..`0x6845B`), in any fire mode.

### C.2 Fork (fixed 2026-12-25)

`UnitAIBehavior::chooseTarget` (game/state/battle/ai/unitaibehavior.cpp) takes the first hand
item that `canFire`, right first, and makes the choice without one; gives the Brainsucker
Launcher (`AEQUIPMENTTYPE_BRAINSUCKER_LAUNCHER`) only to aliens and only against units a
brainsucker can take (`immuneToBrainsuckers` off and a non-zero brainsucker damage modifier, the
test the fork's brainsuckers already use, standing in for `0x6BEE0`); and, when there is none, a
unit holding its cover tile (`coverTimer` not 0, standing on `coverTarget`) keeps its automatic
target while its side sees it within 25. Test: tests/test_og_fire_timer.cpp (launcher, kept
target in and out of cover).

Kept differences: the other keep conditions (under fire, +0x102, last shooter, last seen) need
records the fork does not keep (doc/battle-behaviour-spec.md 3 and 4); the seen-slot shortcut is
the fork's line of sight; the weapon raise in C.1.6 is the fork's attack.

### C.3 Open

- +0x96 in `0x6BEE0` (a unit with it at 2 is not a host) is not identified, nor the unit kinds 0,
  25 and 26 by name.
- +0x102 of a battle unit (C.1.5) is not identified.

## D. Wounds from hits

### D.1 The rule (confidence: high)

The wound decided in the damage routine (B.4 step 4) is given by `0x5FA90` (unit, count 1, part),
whose only caller is `0x5F6A5`, after the hit has been taken off health and only if the unit is
still up (a hit that brings it down gives no wound, `0x60080`). `0x5FA90` reports the wound to the
player and adds it: on the legs of body kinds 0 and 1 the count is limited so the movement speed
(+0x100) stays at 1 or more and the leg total at 5, then the speed is worked out again; on other
parts and kinds the total is limited to 5. Since the roll needs a part with no wound (`0x5F5E5`),
each part gets at most one wound from hits, and none on the legs of a unit whose speed is 1.

### D.2 Fork (fixed 2026-12-25)

The roll in `applyDamage` requires `fatalWounds[part] == 0`; `applyDamageDirect` adds the wound
only if the unit is still alive, and on the legs of body kinds 0 and 1 only while
`getMovementSpeed()` is above 1. Before, every hit over max health / 8 could add a wound, a killing
hit included. Test: tests/test_og_limb_cap.cpp.
