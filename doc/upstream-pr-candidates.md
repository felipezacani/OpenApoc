# Upstream PR candidates

Fork changes that could go to `OpenApoc/OpenApoc`, recorded while upstream PRs are held back
(decision 4 in [vanilla-plan.md](vanilla-plan.md)). Each entry is cut to become **one isolated PR**:
branched from `upstream/master`, one rule or bug, its own spec and test files, no shared lists
touched (rules in vanilla-plan.md, "Upstream PR candidates: keep them isolated").

Our upstream PRs already open are #1790-#1811; they are not repeated here.

## How to read an entry

- **Branch / title:** the proposed upstream branch and PR title.
- **Fork commits:** the commits on fork `master` that hold the change.
- **Scope:** what the PR would change, in a few lines.
- **Spec file:** the `doc/<topic>-spec.md` the PR would add, and where its text comes from in the
  fork's `doc/`.
- **Test:** the fork test, and how to register it upstream (upstream lists tests in
  `tests/CMakeLists.txt` `TEST_LIST` or in a block like `test_serialize`'s, until candidate 0
  merges).
- **Upstream code:** the same as the fork's, or how it differs and what must be rewritten.
- **Depends on:** other candidates or open PRs it needs first ("none" for most).
- **Status:** candidate, not opened.

## Infrastructure

### ci/auto-register-tests: Register game state tests by name

- **Fork commits:** 5386aaba
- **Scope:** `tests/CMakeLists.txt` finds every `tests/test_og_*.cpp` and registers it with the
  game state arguments `test_serialize` uses, so independent PRs add tests without editing the
  shared list.
- **Spec file:** none; the description explains the conflict it avoids.
- **Test:** the build itself; a `test_og_*.cpp` file appears in `ctest -N`.
- **Upstream code:** upstream's `tests/CMakeLists.txt` also has `TEST_SUPPORT_SOURCES` and a
  `test_starting_base` special case; keep those, and add `${TEST_SUPPORT_SOURCES}` to the globbed
  executables.
- **Depends on:** none.
- **Status:** candidate, not opened.

## Battle units: aiming, time units, morale, psionics, promotions

<!-- lane: battle units. Entries below this line. -->

## Battle end and recovery

<!-- lane: battle end. Entries below this line. -->

## City

<!-- lane: city. Entries below this line. -->

## Bases

<!-- lane: bases. Entries below this line. -->

## Data and battle maps

<!-- lane: data and maps. Entries below this line. -->

## Ufopaedia and agent screens

<!-- lane: ufopaedia. Entries below this line. -->

## Explosions, fire, smoke and gas

<!-- lane: hazards. Entries below this line. -->

## Option defaults and extras

<!-- lane: options. Entries below this line. -->

## Morale, psionics and wounds

<!-- lane: morale. Entries below this line. -->

### fix/psi-panic-stun: Psi panic link no longer stuns its target

- **Fork commits:** "Psi panic link no longer stuns" (branch `feat/og-vanilla-morale`)
- **Scope:** add the missing `break` after `case PsiStatus::Panic` in
  `BattleUnit::applyPsiAttack`, so a panic step only lowers morale.
- **Spec file:** doc/morale-spec.md section 5 only (cut the rest of the file).
- **Test:** tests/test_og_psi_panic.cpp (upstream: add to a test_serialize-style block until
  ci/auto-register-tests merges).
- **Upstream code:** same as the fork's.
- **Depends on:** none.
- **Status:** candidate, not opened.

### fix/commendation-points: A kill adds the victim's value to the commendation points

- **Fork commits:** "A kill adds the victim's value to the commendation points"
- **Scope:** `Agent::incrementKillCount` takes the victim's value (agent type score + 2 per
  rank) instead of adding 1; `BattleUnit::recordKill` passes it.
- **Spec file:** doc/commendations-spec.md, from doc/screens-and-periodic-steps-spec.md section 5
  (the +0x2C and victim's value bullets).
- **Test:** tests/test_og_commendations.cpp (upstream: add to a test_serialize-style block until
  ci/auto-register-tests merges).
- **Upstream code:** same as the fork's (`victoryPoints` and medals are upstream, 3177db69).
- **Depends on:** none.
- **Status:** candidate, not opened.

### fix/mind-control-morale: Mind control no longer drops morale to 0

- **Fork commits:** "Mind control no longer drops morale to 0"
- **Scope:** `BattleUnit::changeOwner` (used when control takes hold, ends, and on brainsucking)
  ends a low-morale state (+20 morale, new helper `endLowMorale`) and raises morale to 40;
  `applyPsiAttack` no longer calls `loseMorale(100)`.
- **Spec file:** doc/morale-spec.md sections 4.5 and 6.
- **Test:** tests/test_og_mind_control.cpp (upstream: add to a test_serialize-style block until
  ci/auto-register-tests merges).
- **Upstream code:** same as the fork's.
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-side-change-tu: Changing sides halves the unit's time units

- **Fork commits:** "Changing sides halves the time units"
- **Scope:** one line in `BattleUnit::changeOwner`: the unit's current time units are halved when
  it changes sides (mind control taking hold or ending, brainsucking).
- **Spec file:** doc/morale-spec.md section 6 (last bullet).
- **Test:** the time unit checks in tests/test_og_mind_control.cpp.
- **Upstream code:** same as the fork's.
- **Depends on:** fix/mind-control-morale (same function and test; can be cut alone by keeping only
  the time unit lines).
- **Status:** candidate, not opened.

### pr/og-morale-wounds: Wounds cost the original's morale

- **Fork commits:** "Wounds cost the original's morale"
- **Scope:** one expression in `BattleUnit::applyDamageDirect`: the morale lost to a wound is
  `(15 - bravery / 10) x (damage x 50 / max health) / 10`; OpenApoc divided by 100.
- **Spec file:** doc/morale-spec.md sections 1 and 2.1.
- **Test:** tests/test_og_morale_wounds.cpp.
- **Upstream code:** same as the fork's.
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-morale-deaths: Deaths change morale as in the original

- **Fork commits:** "Deaths change morale as in the original"
- **Scope:** `BattleUnit::die` calls a new `applyDeathMorale`: the dead unit's organisation loses
  morale by the dead unit's rank share and each member's squad leader rank, every hostile unit
  gains; the killer's +20 / -20 and the leadership-scaled gains go. This also removes the
  integer division that made the old squad loss always 0.
- **Spec file:** doc/morale-spec.md sections 1 and 2.2.
- **Test:** tests/test_og_morale_deaths.cpp.
- **Upstream code:** same as the fork's in `die` (the fork's extra lines there are the battle AI
  hook `originalAI->unitDown`, which the PR leaves out).
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-morale-check: The morale check follows the original

- **Fork commits:** "The morale check follows the original"
- **Scope:** `BattleUnit::updateMorale` split into `checkMorale` / `startLowMorale`: real-time
  check every 400 ticks (chance (31 - morale) / 31, +5 a check in a state), turn-based check once
  a turn (chance (41 - morale) / 41, +10 every check, +20 in a state), the original's state roll,
  back to normal above 30 with +20, berserk without a loaded weapon and immobile units become
  frozen, the unit is deselected, the mind-control exclusion goes. New `MoraleState::Panic`
  (serialized by name, appended) for the original's state 1, run by the low-morale AI as frozen.
  OpenApoc's item drop on panic becomes the option `OpenApoc.NewFeature.PanicDropsItems`, off.
- **Spec file:** doc/morale-spec.md sections 3 and 4.
- **Test:** tests/test_og_morale_check.cpp.
- **Upstream code:** same as the fork's in `updateMorale`; `endLowMorale` comes from
  fix/mind-control-morale. The options list in `moreoptions.cpp` differs in the fork (rebase the
  one-line list entry).
- **Depends on:** fix/mind-control-morale (`endLowMorale`).
- **Status:** candidate, not opened.

### pr/og-mind-shield: Mind Shield works as in the original

- **Fork commits:** "Mind Shield works as in the original"
- **Scope:** `Agent::updatePsiDefence` (run on every equipment change) is replaced by
  `Agent::updateMindShield`, run once a second from `BattleUnit::updateRegen`: a raised psi
  defence falls by 1, a Mind Shield in either hand holds it at base + 30, at most 200. The use
  button no longer toggles the shield. A brainsucked unit's psi defence of 100 now fades by 1 a
  second like any raised value.
- **Spec file:** doc/morale-spec.md section 7.
- **Test:** tests/test_og_mind_shield.cpp.
- **Upstream code:** same as the fork's.
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-bleeding: Bleeding follows the original's rate

- **Fork commits:** "Bleeding and medikits follow the original" (the bleeding part:
  `TICKS_PER_WOUND_EFFECT` = 400, `TICKS_SIMULATED_PER_TB_ROUND` and its use in
  `updateStateAndStats`)
- **Scope:** bleeding every 400 OpenApoc ticks in real time and 4 times per turn-based round.
- **Spec file:** doc/wounds-spec.md section 1.
- **Test:** `checkBleeding` in tests/test_og_wounds.cpp.
- **Upstream code:** same as the fork's.
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-medikit: Two medikits heal two body parts, as in the original

- **Fork commits:** "Bleeding and medikits follow the original" (the medikit part)
- **Scope:** one healing slot per hand (new serialized members `healingBodyPartLeft`,
  `isHealingLeft`, `healingTicksRemaining`, `healingTicksRemainingLeft`); a wound healed every
  600 ticks with +5 health, the timer restarted while the unit moves, fires or throws; turn-based
  healing gives no health. `BattleView::orderHeal` passes the hand; the medikit screen and the
  healing icon read both hands.
- **Spec file:** doc/wounds-spec.md sections 2 and 3.
- **Test:** `checkMedikit` in tests/test_og_wounds.cpp.
- **Upstream code:** same as the fork's.
- **Depends on:** pr/og-bleeding (the same function; the old +6 offset assumed the old bleed tick).
- **Status:** candidate, not opened.

### pr/og-disruptor-shield: The disruptor shield follows the original

- **Fork commits:** "The disruptor shield follows the original"
- **Scope:** the unit's shield points are the sum of its usable shield items; a hit smaller than
  that drains them in order, a bigger one breaks them all and only the excess goes on (the
  original passes the whole hit: not copied); the first item that is not full regains 1 point a
  second (`BattleUnit::rechargeShields` in the regen loop); items are full at the start of a battle
  (`BattleUnit::init`); the extractor reads the shield's recharge from its general record (0)
  instead of hard-coding 1 / 12, and the one-shield-at-a-time update in `BattleUnit::update` /
  `updateTB` goes.
- **Spec file:** doc/damage-spec.md, "Shield".
- **Test:** `checkShields` in tests/test_og_shields.cpp.
- **Upstream code:** same as the fork's in the shield block and extractor lines.
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-stun-damage: Stun damage follows the original

- **Fork commits:** "The disruptor shield follows the original" (the stun part)
- **Scope:** stun is reduced by the shield's points without draining it, goes through the armour
  type's rating and the unit's own modifier, and is capped at 255.
- **Spec file:** doc/damage-spec.md, "Stun".
- **Test:** `checkStun` in tests/test_og_shields.cpp.
- **Upstream code:** same as the fork's.
- **Depends on:** pr/og-disruptor-shield (same block in `applyDamage`).
- **Status:** candidate, not opened.

### pr/og-entropy: Entropy follows the original

- **Fork commits:** "Entropy follows the original"
- **Scope:** an Entropy projectile hit adds the projectile's damage (18 for the Pod) to the unit's
  counter after a shield check of its own (`BattleUnit::applyEntropyHit`, called from
  `handleCollision`), at most 255; the counter steps every 24 ticks (1600 ticks per turn-based
  round) and eats one worn armour piece, or every part's natural armour (new saved map
  `naturalArmorLoss`, read by the damage routine), then the carried items by width x height; no
  body damage.
- **Spec file:** doc/entropy-spec.md.
- **Test:** tests/test_og_entropy.cpp.
- **Upstream code:** same as the fork's. Uses `getShieldPoints` / `drainShields` from
  pr/og-disruptor-shield and `TICKS_SIMULATED_PER_TB_ROUND` from pr/og-bleeding.
- **Depends on:** pr/og-disruptor-shield, pr/og-bleeding.
- **Status:** candidate, not opened.

### pr/og-brainsucker-pods: Brainsucker pods hatch as in the original

- **Fork commits:** "Brainsucker pods hatch as in the original"
- **Scope:** a Brainsucker pod on the ground hatches by chance, 51 in 1000 per 4 ticks
  (`BattleItem::updateHatching`, new saved member `hatchTicksAccumulated`), in real time and in
  the aliens' turn-based turns, not while a conscious unit stands on it or the alien squads are
  full; `BattleUnit::triggerBrainsuckers` and the launcher's proximity priming of pods go.
- **Spec file:** doc/brainsucker-pod-spec.md.
- **Test:** tests/test_og_brainsucker_pods.cpp.
- **Upstream code:** same as the fork's.
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-multiworm-death: A Multiworm releases its Hyperworms on every death

- **Fork commits:** "Multiworms, Poppers and proximity items follow the original" (the Spawner
  case in `BattleUnit::die`)
- **Scope:** `useSpawner` runs on every death, not only a "violent" one (guarded for a unit that
  fell off the map).
- **Spec file:** doc/alien-specials-spec.md section 1.
- **Test:** `checkMultiworm` in tests/test_og_alien_specials.cpp.
- **Upstream code:** same as the fork's.
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-popper-death: A Popper killed by a hit blows up only for four damage types

- **Fork commits:** same commit (the `popperBlast` flag in `BattleUnit::applyDamage`)
- **Scope:** the `violent` flag passed to `die` is true only for incendiary, explosive, armour
  piercing and falling object hits; other deaths keep the default (blow up).
- **Spec file:** doc/alien-specials-spec.md section 2.
- **Test:** `checkPopperDeath` in tests/test_og_alien_specials.cpp.
- **Upstream code:** same as the fork's.
- **Depends on:** pr/og-multiworm-death (otherwise the flag would also stop the Hyperworms).
- **Status:** candidate, not opened.

### pr/og-popper-blast: A Popper weighs its own blast before blowing itself up

- **Fork commits:** same commit (`BattleAIOriginal::popperStep`, `blastValue`'s `exclude`, the
  suicide decision removed from `UnitAIVanilla`, `die`'s `deathMorale` parameter)
- **Scope:** fork only as it stands: it lives in the fork's original battle AI. For upstream, the
  same rule would go into `UnitAIVanilla::getSuicideDecision` with its own blast evaluation.
- **Spec file:** doc/alien-specials-spec.md section 3.
- **Test:** `checkPopperBlast` in tests/test_og_alien_specials.cpp.
- **Upstream code:** differs: upstream has no `BattleAIOriginal`.
- **Depends on:** the fork's battle AI (upstream PR #1740).
- **Status:** candidate, not opened.

### pr/og-proximity-fuse: Proximity items react on their own level, after a short fuse

- **Fork commits:** same commit (`BattleUnit::triggerProximity`, `BattleItem::hopTo`,
  `BOOMEROID_RANGE`)
- **Scope:** only units on the item's level trigger it; in real time the item goes off after
  (damage / falloff, rounded down to even) + 10 original ticks; a Boomeroid hops towards units
  within 15 tiles by the difference halved until under 5 tiles in x and y.
- **Spec file:** doc/alien-specials-spec.md section 4.
- **Test:** `checkProximity` in tests/test_og_alien_specials.cpp.
- **Upstream code:** same as the fork's.
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-psi-link-rate: Psionic links step at the original's rate

- **Fork commits:** "Psionic links step at the original's rate"
- **Scope:** `TICKS_PER_PSI_CHECK` 72 -> 76 (19 original ticks); a real-time stun step 7 -> 8.
- **Spec file:** doc/morale-spec.md section 5.
- **Test:** the stun step check in tests/test_og_psi_panic.cpp.
- **Upstream code:** same as the fork's.
- **Depends on:** fix/psi-panic-stun (same test).
- **Status:** candidate, not opened.
