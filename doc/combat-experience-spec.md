# Combat experience: behaviour of the original game

Reverse-engineered behaviour notes, written from analysis of the original executables. They contain
no original code, decompiler output or disassembly; the raw analysis artifacts stay in the private
reverse-engineering workspace and must not be copied into OpenApoc.

## Source

- Build: X-COM: Apocalypse CD "XCOM APOC V1.00 25 June 1997".
  - `TACP.EXE` SHA-1 `af32ccc371c153c514fb8e3cc80e765de380aef9`
  - `UFO2P.EXE` SHA-1 `6be861d611548f5a00b0b3bc49a82ed29d25fd4a`
- Also checked against the patched GOG build (`TACP.EXE` SHA-1
  `48ef00969d8880a0a152de1b652853fa7ac27393`, from the GOG install, 2026-12-02): the experience
  routine (GOG `0xB2510`) and the result writer (GOG `0x156A0`) use the same data, record offsets
  and constants; the builds differ only in how the compiler encoded them. Everything below holds
  for the patched build too, including the speed bug.
- Method: static analysis in Ghidra 12.0.4 of an ELF made by `tools/le2elf.py`. Addresses in
  "Where it happens" are CD build addresses; the accuracy accrual, the reaction counter, the speed
  field and every address marked GOG are GOG addresses (checked 2026-12-25).

## Where it happens

- At mission end the battle program applies experience to each unit's stats (TACP `0xB3F74`), then
  writes per-unit results to `scenario/unitr.dat` (TACP `0x15494`). Both are called in that order
  from the end-of-mission sequence (`0x10A37`, `0x10A92`).
- The city program reads `unitr.dat` (UFO2P `0xB1DC0`) and copies the finished stat values into
  the agent records (UFO2P `0xB21A8`). The city side applies **no** experience formula. It also
  increments one agent counter by 1 and adds 10 to another field (likely missions and a score-like
  value; not investigated).

## Who trains (confidence: high)

A unit is processed only if all of these hold:
- it is alive (current health > 0);
- it belongs to the player's side;
- its type flag is not 2 (very likely androids; matches OpenApoc's `canTrain`).

## Stat scales used below

Original value -> OpenApoc value: accuracy `100 - x`, bravery `x * 10`, stamina `x * 10` internal
(display = internal / 20), others 1:1. Formulas below are stated in **OpenApoc/displayed terms**
unless marked "original units".

## Rules

### Accuracy (confidence: high, checked in the GOG build 2026-12-25)
- The counter (unit +0x8C) is capped at 40 **at conversion time** (`0xB257D`), not as it grows.
- Gain: the original stores a miss figure m = 100 - accuracy. Above 4 it shrinks by
  floor(hits / 4) percent: m = floor(max(0, m - 4) x (100 - floor(hits / 4)) / 100) + 4. On the
  displayed value that is `ceil((96 - accuracy) * floor(hits / 4) / 100)`. An accuracy above 96 is
  brought back to 96 (the `max(0, m - 4)`), even with no hits.
- **Accrual (GOG `0x5D90E`..`0x5D979`).** In the projectile's flight routine, when the projectile
  meets a unit and that unit is the one it was fired at (projectile +0x13A, the target unit; -1 for
  a shot at a tile) and the firer still exists (projectile +0x15A), the firer's counter grows by
  `max(1, floor(floor(P / 24) / 8))`, divided by 4 first (still at least 1) when the payload is
  guided (payload record +0xC, OpenApoc's `guided`). A hit on any other unit, or from a shot at a
  tile, gives nothing.
- **P is the projectile's age** (projectile +0x158, a 16-bit counter set to 0 at launch,
  `0x5C7E4`): the same counter the flight compares with the payload's range (payload +0x12, `ttl`,
  at `0x5E1C6`). Every step of the flight adds to it: 2 for a step along one horizontal axis, 3 for
  a diagonal step, and 3 more for a step that also changes height (the line set-up is `0x1ED10` and
  `0x1EF90`; the steps are at `0x5D2CC`..`0x5D4A7`). Positions are 24 units a tile across and 40
  units a level in height. For a straight path of a, b, c units (|x|, |y|, |height|), with
  high = max(a, b) and low = min(a, b): P = 2 high + low + 3c when high > c, else 2c + 3 high + low.
  So a straight horizontal hit gives about one point per 4 tiles flown, at least 1.

### Reactions (confidence: high, GOG build)
- Gain = `min(floor(reaction_count / reactions), 5)`, stat capped at 100 (`0xB2616`).
- No guard for reactions = 0 in the original (would divide by zero); not copied.
- **The counter (unit +0x6E)** is raised only in the engine's target choice (`0x67B60`), at
  `0x68151` and `0x681FC`: by one for each hand whose item is of the weapon class (class 1 of the
  equipment record: guns, launchers, grenades and the popper bomb), each time the choice picks a
  target other than the unit's current automatic target (+0x258). The choice then stores the new
  target (+0x258, `0x68550`; -1 when there is none, `0x684B0`), so choosing the same target again
  adds nothing, and a target after none counts again. It counts target acquisitions, in both real
  time and turn-based play (the choice runs every 36 units, when a reaction starts, and for berserk
  units; doc/aim-and-cap-spec.md A.1.7 and A.4), not shots or hits.

### Stamina (confidence: high)
- XP = stamina points actually drained during the battle, in original units (0..200 scale): drained
  while moving with exertion, an extra point per tick in one movement mode (probably running), and up
  to 3 at a time under another condition. When stamina is empty nothing is drained and no XP accrues.
- Gain (original units) `g = floor(XP / max_stamina)`; max stamina += `g`, capped at 200 (display 100).
- No per-mission cap on the stamina gain itself.

### Speed (confidence: high, both builds)
- The original computes `min(floor(g / 2), 5)` from the same `g` as stamina, capped at 100, **but
  adds it to a battle-only working field** (+0x5A: the per-turn value derived from speed, reset to
  speed / 4 each turn), not to the persistent speed stat (+0x58). The result file only saves +0x58
  (`0x15766`), and nothing copies the working field back. **In both CD v1.0 and the GOG release,
  combat never raises speed.**
- Intended rule (what the code was evidently meant to do): speed += `min(floor(g / 2), 5)`, at
  most 100.
- **Decision (2026-12-25): original bug, not copied.** The routine computes a gain, caps it at 5
  and caps the stat at 100, exactly as it does for the stats it really raises; the only thing wrong
  is the field it writes, which is the working copy that sits next to the stat in the record and is
  thrown away at the end of the battle. A gain computed and capped like this was meant to be kept.
  OpenApoc applies the intended rule: speed += `min(floor(g / 2), 5)`, at most 100.

### Health (confidence: high)
- Kill score = sum of the score values of enemies this unit killed.
- Gain = `min(floor(kill_score / 15), 2)`, added to **both** current and maximum health, each
  capped at 100.

### Bravery (confidence: high)
- The original stores bravery / 10 (0 to 10). Only if that is not 0 and below 10.
- Gain of +10 if `floor(kill_score / (bravery / 10)) > 5`, i.e. `kill_score >= 0.6 * bravery`
  (`0xB2690`).
- UFOpaedia states "kill score / bravery > 0.5"; the binary's threshold is effectively 0.6 because
  of integer division on the stored (bravery / 10) value.

### Not trained from combat
- Strength and psi stats are not touched by the experience routine.

## Comparison with OpenApoc

Fixed 2026-12-25 (fork branch `feat/e2e-misc`); `BattleUnit::processExperience`,
`BattleUnit::getAccuracyExperience` and the counter in `BattleUnit::setAutoTarget`
(game/state/battle/battleunit.cpp), called from `BattleUnit::handleCollision` and from every
caller of `UnitAIBehavior::chooseTarget` that records the automatic target. Test:
tests/test_og_combat_experience.cpp.

| Rule | Original (GOG) | OpenApoc before | OpenApoc now |
|---|---|---|---|
| Eligibility | alive, player side, not android | `canTrain` only | as the original |
| Accuracy gain | as above, above 96 back to 96 | same, but no change above 96 | as the original |
| Accuracy XP per event | `max(1, P / 24 / 8)`, / 4 guided, on a hit on the unit fired at | +1 per hit on any unit | as the original (P below) |
| Accuracy cap 40 | at conversion | as it grows | at conversion |
| Reactions gain | `min(counter / reactions, 5)` | same, guarded for 0 | same, guarded for 0 |
| Reactions counter | +1 per weapon hand per new automatic target, both modes | +1 per turn-based hit while interrupting | as the original |
| Stamina gain | `floor(XP / max_stamina)` in original units | the same on half-scaled values (rounding differed) | original units (/ 10) |
| Speed gain | lost (bug); intended `min(g / 2, 5)` | `min(g, 5)` | intended `min(g / 2, 5)` (bug not copied) |
| Health | `min(K / 15, 2)` to current and max | same | same |
| Bravery | `K / (B / 10) > 5`, none at 0 or 100 | `2K > B`, gains at 0 | as the original |

How OpenApoc gets P: a battle projectile's `age` counts the original's step costs as it flies
(see the side finding below), so `getAccuracyExperience` uses it directly.

The automatic target (+0x258) the counter compares with is `BattleUnit::autoTarget`, set by
`BattleUnit::setAutoTarget` after OpenApoc's target choice (`0x67B60`); the counter and the
new-target delay of the hands (doc/aim-and-cap-spec.md A.1.7) are applied there together, as in
the original's loop over the two hands (`0x680A8..0x681FC`). The counter takes every item of the
original's weapon class (item list byte +0 = 1: guns, grenades and poppers) and counts even when
the delay works out at 0. The delay goes to the same hands, grenade and popper hands too, as in
the original's loop (the timer belongs to the hand, so it holds for a gun put there later;
whether the original's throw reads it was not checked). The original's choice also runs for a unit without a weapon (it then counts nothing but
still stores its target); OpenApoc's returns early there and keeps the last one.

## Side finding: battle projectile range

The flight compares the step-cost age above (about 2 a voxel) with the payload's range `ttl`
(`0x5E1C6`). OpenApoc's battle projectiles aged by their straight length in voxels, so with the
same `ttl` they flew about twice as far as the original's. **Fixed (2026-12-26):** a battle
projectile's `age` now counts the step costs, as a city projectile's already did
(`Projectile::update`, `Projectile::cityAge` with the height doubled: 20 voxels a level here, 40
height units in the original), and `getAccuracyExperience` takes the age directly as P, which is
also exact for a guided projectile that turns. The firing range check (`AEquipment::canFire`,
payload `range` against the straight distance in voxels) is unchanged: every weapon's `ttl` is
over twice its `range`, so a shot still reaches every target the check allows. Test:
test_og_combat_experience (`checkFlightAge`).

## Open questions

1. Answered 2026-12-25: P is the projectile's step-cost age; the class divided by 4 is guided
   payloads; the accrual is on a hit on the unit fired at.
2. Answered 2026-12-25 (doc/aim-and-cap-spec.md A.4): the reaction counter counts new automatic
   targets per weapon hand, in both modes.
3. Answered 2026-12-02: the patched GOG build does not fix the speed field. Decided 2026-12-25:
   original bug, not copied.
4. Stamina drain conditions (fields `0x104`, `0x21C`, `0x100`/`0xF8`, `0x2BD`): map to OpenApoc
   movement states (doc/battle-rules-spec.md 6 covers the drain OpenApoc now uses).
