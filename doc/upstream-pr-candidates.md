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

All the entries below come from the units lane (branch `feat/og-vanilla-units`, merged into fork
`master` without a rebase, so the hashes stay). They were checked with
`git diff upstream/master <fork base> -- <file>`: every function they change is the same upstream
as on the fork before the change, except where an entry says otherwise. Tests that share a file
(`tests/test_og_tu_costs.cpp`, `test_og_aiming.cpp`, `test_og_stamina.cpp`) are split per PR:
each PR takes its own `check...` function and the file's small helpers. Rules are in
doc/battle-rules-spec.md unless an entry names another spec; the PR's spec file is the named
section copied out.

### fix/injury-aim-penalty: Battle: The aiming injury term divides by maximum health

- **Fork commits:** 8fdcea4a
- **Scope:** `AEquipment::getAccuracy`: the injury term divides lost health by the unit's maximum
  health, not the current one.
- **Spec file:** doc/battle-aiming-spec.md, from battle-rules-spec.md section 1 (injury term)
- **Test:** `tests/test_og_aiming.cpp`, the injury check
- **Upstream code:** same as the fork's.
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-fire-rate: Battle: Real-time fire rate follows the original's hand timers

- **Fork commits:** 5e276255
- **Scope:** `AEquipment` fire delay in real time: F battle time units between snap shots, F/2 on
  auto and 2F aimed (OpenApoc divided the delay by the mode, firing twice as fast).
- **Spec file:** doc/battle-fire-rate-spec.md, from battle-rules-spec.md section 2
- **Test:** `tests/test_og_fire_rate.cpp`
- **Upstream code:** same as the fork's.
- **Depends on:** none.
- **Status:** candidate, not opened.

### fix/tu-cost-minimum: Battle: Percentage TU costs in quarter percent, at least 1

- **Fork commits:** 0a0459b5
- **Scope:** `BattleUnit::getPercentageCost` (new): the original's cost of a share of the turn's
  TUs, counted in quarter percent and never below 1; used for the fire cost.
- **Spec file:** doc/battle-tu-costs-spec.md, from battle-rules-spec.md section 3
- **Test:** `tests/test_og_tu_costs.cpp`, the percentage check
- **Upstream code:** same as the fork's.
- **Depends on:** none.
- **Status:** candidate, not opened.

### fix/throw-tu-cost: Battle: A throw costs 20% of the turn's TUs

- **Fork commits:** 5ca9f355
- **Scope:** `BattleUnit::getThrowCost`: 20% (80 quarter percent) instead of 18%.
- **Spec file:** doc/battle-tu-costs-spec.md, section 3 (throw)
- **Test:** `tests/test_og_tu_costs.cpp`, the throw cost check
- **Upstream code:** same as the fork's.
- **Depends on:** fix/tu-cost-minimum.
- **Status:** candidate, not opened.

### pr/og-stance-cost: Battle: Each stance step costs 10% of the turn's TUs

- **Fork commits:** 72a96f3d
- **Scope:** `BattleUnit::getBodyStateChangeCost` and the ChangeBodyState mission: each step
  between standing, kneeling and prone costs 10%.
- **Spec file:** doc/battle-tu-costs-spec.md, section 3 (stance)
- **Test:** `tests/test_og_tu_costs.cpp`, the stance check
- **Upstream code:** same as the fork's.
- **Depends on:** fix/tu-cost-minimum.
- **Status:** candidate, not opened.

### pr/og-tu-reserve: Battle: TU reserves as in the original, with the reserve message

- **Fork commits:** b9eae5d5
- **Scope:** `BattleUnit::canAfford` / `notifyReserve`: the auto reserve holds three auto shots,
  every shot reserve adds 4 TU, the kneel reserve is 10%, shots respect the reserve in the unit's
  own turn; a blocked charge tells the player once a turn and switches to the reserved fire mode
  (new `GameEventType` for agent messages); saved fields.
- **Spec file:** doc/battle-tu-costs-spec.md, section 3 (reserves)
- **Test:** `tests/test_og_tu_costs.cpp`, the reserve check
- **Upstream code:** same as the fork's; `gamestate_serialize.xml` differs around the field (place
  it next to the class's members).
- **Depends on:** fix/tu-cost-minimum.
- **Status:** candidate, not opened.

### pr/og-leg-wound-tu: Battle: A leg wound costs humanoids 10 TU, floor 10 TU

- **Fork commits:** 50fb0dc0
- **Scope:** `AgentType::bodyKind` (extracted from the original's agent type data) and
  `Agent::updateSpeed`: a fatal leg wound takes 10 TU from humanoid kinds, never below 10.
- **Spec file:** doc/battle-tu-costs-spec.md, section 3 (wounds)
- **Test:** `tests/test_og_tu_costs.cpp`, the leg wound check
- **Upstream code:** same as the fork's; needs the data re-extracted (`extract_agent_types.cpp`).
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-aim-moving: Battle: Aiming while moving, with a big item and under a brainsucker

- **Fork commits:** 860a7d21
- **Scope:** `AEquipment::getAccuracy`: walking at full pace aims like running, crawling is
  unaffected; the big-item penalty applies when either hand's item is big; a brainsucker on the
  head adds an error of 1000. Can be cut in two PRs by hunk (movement; big item and brainsucker).
- **Spec file:** doc/battle-aiming-spec.md, battle-rules-spec.md section 1
- **Test:** `tests/test_og_aiming.cpp`, the movement, big item and brainsucker checks
- **Upstream code:** same as the fork's.
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-throw-range: Battle: Throw range, accuracy and stance as in the original

- **Fork commits:** 8617f323
- **Scope:** `AEquipment::getThrowPower` / `getThrowRange` / `getThrowRise` /
  `getThrowAccuracy`; the ThrowItem mission keeps the unit's stance (`returnBodyState`, saved).
- **Spec file:** doc/battle-throw-spec.md, from battle-rules-spec.md section 4
- **Test:** `tests/test_og_throw.cpp`
- **Upstream code:** same as the fork's; `gamestate_serialize.xml` context differs.
- **Depends on:** pr/og-leg-wound-tu (`bodyKind`).
- **Status:** candidate, not opened.

### fix/aim-wound-body-kind: Battle: Wounds spoil the aim of humanoid units only

- **Fork commits:** 7f28f960
- **Scope:** `AEquipment::getAccuracy` and the throw's wound term: arm wounds count only for
  humanoid body kinds; an item not in a hand needs both arms wounded.
- **Spec file:** doc/battle-aiming-spec.md, section 1 (wounds)
- **Test:** `tests/test_og_aiming.cpp`, `checkWounds`
- **Upstream code:** same as the fork's.
- **Depends on:** pr/og-leg-wound-tu (`bodyKind`); the throw hunk on pr/og-throw-range.
- **Status:** candidate, not opened.

### pr/og-tile-aim-offset: Battle: A shot at a tile aims at the map part's aim offset

- **Fork commits:** 722ae130
- **Scope:** `BattleMapPartType::aimOffset` (extracted, saved) and
  `BattleUnit::getTileAimPosition`, used when firing at a tile.
- **Spec file:** doc/battle-tile-aim-spec.md, from battle-rules-spec.md section 5
- **Test:** `tests/test_og_tile_aim.cpp`
- **Upstream code:** same as the fork's; needs the tilesets re-extracted
  (`extract_battlescape_map_parts.cpp`).
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-stamina: Battle: Stamina as in the original

- **Fork commits:** f7193582
- **Scope:** `BattleUnit::updateStamina` (both modes), `getTurnStaminaRecovery`,
  `getMovementSpeed`; running and exhausted movement costs; two saved fields.
- **Spec file:** doc/battle-stamina-spec.md, from battle-rules-spec.md section 6
- **Test:** `tests/test_og_stamina.cpp` (without `checkSteps`)
- **Upstream code:** same as the fork's.
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-tu-messages: Battle: Not enough TU messages, and psi attempts cost 10% of the TUs

- **Fork commits:** facbca1e (without the teleporter hunk)
- **Scope:** `BattleUnit::checkActionTU` and `orderPsiAttack`; BattleView calls them for throws,
  teleports, medikits and psi attacks; the original's messages.
- **Spec file:** doc/battle-tu-costs-spec.md, section 3.7
- **Test:** `tests/test_og_tu_costs.cpp`, `checkActions`
- **Upstream code:** same as the fork's for these functions; upstream has no
  `battleaioriginal.cpp`, so leave out that hunk.
- **Depends on:** fix/tu-cost-minimum.
- **Status:** candidate, not opened.

### fix/teleporter-cheat: Battle: The teleport without a teleporter needs the debug hotkeys

- **Fork commits:** facbca1e (the `BattleView::orderTeleport` hunk only)
- **Scope:** teleporting a unit that holds no teleporter is a debug cheat; it now needs
  `debugHotkeyMode`.
- **Spec file:** none (a bug).
- **Test:** none (UI).
- **Upstream code:** same as the fork's.
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-hidden-movement-pause: Battle: Hidden movement can be paused, with the original's messages

- **Fork commits:** 44e9fa49
- **Scope:** `BattleView::update` honours the pause while the hidden-movement screen is up; space
  in turn-based play adds the original's messages; `hidden.form` gets the "paused" label.
- **Spec file:** doc/battle-hidden-movement-spec.md, from battle-rules-spec.md section 7
- **Test:** none (UI); seen in a turn-based arena run.
- **Upstream code:** `BattleView::update` and `handleKeyDown` differ from the fork's (other fork
  changes nearby): rewrite the two hunks by hand.
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-fall-damage: Battle: Units take fall damage as in the original

- **Fork commits:** 9e89b067
- **Scope:** `BattleUnit::getFallDamage` and `fallStartZ` (saved): a fall of more than one level
  hurts the legs; brainsuckers are exempt.
- **Spec file:** doc/battle-fall-spec.md, from battle-rules-spec.md section 8
- **Test:** `tests/test_og_fall.cpp`
- **Upstream code:** same as the fork's.
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-tb-recharge: Battle: Recharging weapons regain 11 a round in turn-based play

- **Fork commits:** 2cef7424
- **Scope:** `AEquipment::updateInner` in turn-based play counts a full round of recharge ticks.
- **Spec file:** doc/battle-recharge-spec.md, from battle-rules-spec.md section 9
- **Test:** `tests/test_og_recharge.cpp`
- **Upstream code:** same as the fork's.
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-lift-jump-exit: Battle: Gravity lifts, jumps and flyers leaving the map as in the original

- **Fork commits:** ffaaf337
- **Scope:** `BattleUnitMission::getStepCost`, `getJumpCost`, `flyerAtEdgeExit`.
- **Spec file:** doc/battle-movement-spec.md, from battle-rules-spec.md section 10
- **Test:** `tests/test_og_stamina.cpp`, `checkSteps`
- **Upstream code:** same as the fork's.
- **Depends on:** pr/og-stamina (stamina thresholds in the step cost).
- **Status:** candidate, not opened.

### pr/og-cloak-scanner: Battle: Cloaking at once and the original's motion scanner

- **Fork commits:** 07962053
- **Scope:** `BattleUnit::updateCloak` (no warm-up, no reset on firing); `BattleScanner`
  rewritten to the original's 41 x 41 grid and six-step cycle (saved), with the turn-based grid;
  `Battle::notifyScanners` removed.
- **Spec file:** doc/battle-scanner-spec.md, from battle-rules-spec.md section 11
- **Test:** `tests/test_og_scanner.cpp`; the cloak check in `test_og_aiming.cpp`
- **Upstream code:** same as the fork's.
- **Depends on:** none. Can be cut in two (cloak; scanner).
- **Status:** candidate, not opened.

### pr/og-reactions: Battle: Turn-based reactions follow the original's rules and the behaviour setting

- **Fork commits:** 6aedef21, 6145b345, c502212e
- **Scope:** `Battle::giveInterruptChanceToUnit(s)` and `canAffordReaction`: the side that has seen
  the actor reacts, if it can afford it; explosions let units react to an unseen attacker;
  `BattleUnit::onReachGoal` drops OpenApoc's mutual surprise rule; `UnitAIBehavior` (empty
  upstream) makes the safe / cautious / aggressive choice.
- **Spec file:** doc/battle-behaviour-spec.md
- **Test:** `tests/test_og_tu_costs.cpp`, `checkReactionCost` (move it to test_og_reactions.cpp)
- **Upstream code:** same as the fork's.
- **Depends on:** fix/tu-cost-minimum (fire cost); c502212e uses `getSightBudgetLeft` from
  pr/og-sight-range.
- **Status:** candidate, not opened.

### pr/og-sight-range: Battle: Sight range as in the original

- **Fork commits:** 054b7cf6
- **Scope:** `VIEW_DISTANCE` 25, `BattleUnit::getSightDistance` / `getSightBudgetLeft`,
  `isWithinVision` and `calculateVisionToUnit`; the spawn rule in `Battle` keeps its 20 tiles.
- **Spec file:** doc/battle-vision-spec.md
- **Test:** `tests/test_og_vision.cpp`. Upstream has no `test_battle_ai.cpp`; leave that hunk out.
- **Upstream code:** same as the fork's.
- **Depends on:** none.
- **Status:** candidate, not opened.

### fix/debug-hotkeys-option: Options: The debug hotkeys need an option, off by default

- **Fork commits:** 640696ce, 0fd36ce7 (the option's declaration, left out of the first)
- **Scope:** `OpenApoc.NewFeature.DebugHotkeys` (framework/options), listed in More Options; F1 in
  `TileView` switches `debugHotkeyMode` only with it on.
- **Spec file:** doc/openapoc-extras.md, the DebugHotkeys section
- **Test:** `tests/test_og_option_defaults.cpp`, the DebugHotkeys line
- **Upstream code:** same as the fork's (F1 always switches the mode upstream).
- **Depends on:** none; fix/teleporter-cheat reads the same mode.
- **Status:** candidate, not opened.

### pr/og-other-hand-off: Battle: Switching an item on stops the other hand's gun in turn-based play

- **Fork commits:** 49ba1b13
- **Scope:** `BattleUnit::switchOffOtherHand`, called when a motion scanner or medikit is switched
  on.
- **Spec file:** doc/battle-rules-spec.md section 11
- **Test:** `tests/test_og_tu_costs.cpp`, `checkOtherHand` (move it to its own file)
- **Upstream code:** same as the fork's, except the motion scanner hunk, which sits in
  pr/og-cloak-scanner's version of the scanner code.
- **Depends on:** pr/og-cloak-scanner (scanner hunk).
- **Status:** candidate, not opened.

### pr/og-view-cone: Battle: The view cone, eye height and spitter sight as in the original

- **Fork commits:** 70d1a354
- **Scope:** `BattleUnit::getDirectionSector`, `isInViewCone`, `getEyeHeight`; `isWithinVision`
  uses the cone for every unit (no all-round sight for static units); `getEyeLocation` and the
  ray's end use the eye height; a spitter skips the ray within 33 fine units.
- **Spec file:** doc/battle-vision-spec.md section 2
- **Test:** `tests/test_og_vision.cpp`, `checkCone` and `checkEyes`
- **Upstream code:** same as the fork's in `getEyeLocation`; `isWithinVision` and
  `calculateVisionToUnit` are pr/og-sight-range's versions.
- **Depends on:** pr/og-sight-range.
- **Status:** candidate, not opened.

### fix/ai-items-while-firing: Battle AI: The item layer also acts for units that are firing

- **Fork commits:** 3b5d9fed
- **Scope:** `BattleAIOriginal::actOnItem` skips only a unit throwing, not one attacking.
- **Spec file:** doc/battle-ai-spec.md section 8 (acting on the chosen item)
- **Test:** `tests/test_battle_ai.cpp`, the cloaking field in hand
- **Upstream code:** none: `BattleAIOriginal` is the fork's (upstream PR #1740 carries it).
- **Depends on:** the battle AI (#1740).
- **Status:** candidate, not opened; fold into #1740 rather than a PR of its own.

### pr/og-positioning: Battle: The engine's positioning, reactions and target choice as in the original

- **Fork commits:** e150ebe1
- **Scope:** `UnitAIBehavior` (cover tile `findCoverTile` with its rules, reaction choice,
  line of fire, explosive test, target choice `chooseTarget`, real-time `positioningStep`);
  `BattleUnit` cover fields (saved), `getStanceHeight`, the panicked unit's turn-based move,
  `getLowMoraleTarget` and the panic run's shared block links; `UnitAILowMorale` runs the
  positioning for a panicked unit; `UnitAIDefault`'s automatic fire takes `chooseTarget`.
- **Spec file:** doc/battle-behaviour-spec.md sections 2 to 5; morale-spec.md section 8
- **Test:** `tests/test_og_behaviour.cpp`
- **Upstream code:** `UnitAIBehavior` is empty upstream; the morale hunks sit on the morale lane's
  versions (`MoraleState::Panic`, `actLowMoraleTurnBased`, `getPanicRunDestination`), the
  automatic fire hunk on upstream's `UnitAIDefault`.
- **Depends on:** pr/og-reactions, pr/og-view-cone (cone and eye height), the morale lane's
  morale states entry. Large; it could be split into the cover search with reactions, the
  real-time step, and the target choice, in that order.
- **Status:** candidate, not opened.

## Battle end and recovery

<!-- lane: battle end. Entries below this line. -->

Common to every entry below: the rule text comes from the fork's `doc/battle-end-spec.md`; each PR
carries only its own section as `doc/battle-end-<topic>-spec.md`. Tests are blocks of
`tests/test_og_battle_end.cpp` (one function per rule, named in the entry) unless stated; upstream,
copy the set-up helpers (`prepare`, `startBattle`, `unitsOf`) and the one function into a test of
its own. Upstream's hostility bands are `x < -50` (the fork's organisations work made them
`x <= -50`, the original's); entries that test hostility say so.

### fix/battle-unconscious-agents-lost: Battle: Unconscious agents are lost unless X-COM wins

- **Fork commits:** 0265423c Battle: Unconscious agents are lost unless X-COM wins
- **Scope:** `Battle::finishBattle`: after a loss or an abort, unconscious player agents still on
  the map die, and what dead agents carried is not recovered.
- **Spec file:** doc/battle-end-unconscious-spec.md, from battle-end-spec.md section 1
- **Test:** `checkUnconsciousAgents` (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's; the surrounding loop is upstream's.
- **Depends on:** none.
- **Status:** candidate, not opened.

### fix/battle-abort-rule: Battle: Abort loses the agents the original loses

- **Fork commits:** 10964ab2 Battle: Abort loses the agents the original loses
- **Scope:** `Battle::killStrandedUnits` rewritten: lost = unconscious, in contact, seen by or in
  the line of sight of a conscious hostile unit; the exit-distance rule goes.
- **Spec file:** doc/battle-end-abort-spec.md, from battle-end-spec.md section 2
- **Test:** `checkAbort` (as above)
- **Upstream code:** same; `isAttacking`, `visibleEnemies`, `focusUnit` exist upstream.
- **Depends on:** none.
- **Status:** candidate, not opened.

### fix/battle-recover-carried-items: Battle: Recover what the other sides' units carry after a win

- **Fork commits:** 848a639b Battle: Recover what the other sides' units carry after a win
- **Scope:** `Battle::finishBattle`: on a win, the equipment of every non-player unit still on the
  map is added to the loot.
- **Spec file:** doc/battle-end-recovery-spec.md, from battle-end-spec.md section 3 (first part)
- **Test:** `checkRecovery`
- **Upstream code:** same.
- **Depends on:** none; needed by fix/downed-units-keep-items (without it, the gear that stays on
  downed enemies would be lost).
- **Status:** candidate, not opened.

### fix/alien-building-objectives: Battlescape: The battle at an alien building ends with its objective

- **Fork commits:** 520e3018 (parts: `checkMissionEnd`'s objective test, `checkIfBuildingDisabled`
  re-check, `tryDisableBuilding`, `buildingCanBeDisabled` at alien buildings only, eggs as
  objectives in `extract_agent_types.cpp`, no Spawning Chamber recovery once disabled, no aliens
  recovered after a win by the building alone)
- **Scope:** no win while the objective stands; a disabled building wins even with no agent left;
  objective units done when down; the Spawning Chamber's eggs count with the Queenspawn.
- **Spec file:** doc/battle-end-alien-building-spec.md, from battle-end-spec.md section 4
  ("Alien buildings")
- **Test:** `checkAlienBuilding`, `checkSpawningChamber`
- **Upstream code:** upstream PR #1756 (Andre Faria, "Battlescape: require objectives gone before
  mission end (#1065)", open) already blocks the win while the objective stands, re-checks the end
  when the building is disabled and counts objective units done when not conscious; it matches the
  original. If #1756 merges, cut this PR on top of it with the rest: the disabled-building win with
  nobody left, alien-owned buildings only, the eggs, the Spawning Chamber stun rule and no aliens
  recovered. If not, credit Andre Faria for the shared part.
- **Depends on:** none (or #1756, see above).
- **Status:** candidate, not opened.

### fix/extractor-alien-objectives-from-tacp: Extractor: Read the alien buildings' objectives from TACP

- **Fork commits:** 520e3018 (parts: `TACP::alien_building_objectives`, the map-parts extractor
  reading it, `missionObjectives` removed, `extract_battlescape_map.cpp` using the timer table's
  keys)
- **Scope:** the objective features come from the executable's table (`0x281FA8`), which corrects
  42megapd, 44organ, 47maint and 48gate.
- **Spec file:** the table section of doc/battle-end-alien-building-spec.md
- **Test:** `checkAlienBuilding` (the Megapod Chamber's objectives are exactly 213-216, 223-226)
- **Upstream code:** upstream PR #1781 (Jari, "Extractor: Correct the mission objectives of four
  alien buildings", open) types the same four corrected lists by hand; its lists match the
  executable. Either PR fixes the data; ours removes the typed table. If #1781 merges first, this
  becomes "replace the typed lists with the executable's table".
- **Depends on:** none.
- **Status:** candidate, not opened.

### fix/battle-end-who-fights: Battle: Eggs, chrysalises and the Corporate Boss do not hold a side in the battle

- **Fork commits:** 520e3018 (part: `keepsSideInBattle` in `checkMissionEnd`)
- **Scope:** the end check counts every conscious unit except eggs, chrysalises and the Corporate
  Boss, so the Queenspawn keeps the aliens in the battle; OpenApoc's movement test goes.
- **Spec file:** doc/battle-end-check-spec.md, from battle-end-spec.md section 4 ("Who is still
  fighting")
- **Test:** add a block: a battle with a Queenspawn and nothing else standing is not won.
- **Upstream code:** same; it rewrites the same function as fix/alien-building-objectives, so cut
  the second on top of the first.
- **Depends on:** none (conflicts textually with fix/alien-building-objectives).
- **Status:** candidate, not opened.

### fix/battle-end-messages: Battle: The end message tells what ended the battle

- **Fork commits:** 520e3018 (part: `BattleView` message choice)
- **Scope:** "fled" messages only when a unit left the map, the player's or the enemy's as it was;
  otherwise the "dead or unconscious" pair.
- **Spec file:** the message list of doc/battle-end-check-spec.md
- **Test:** none (UI); checked in play.
- **Upstream code:** same.
- **Depends on:** fix/alien-building-objectives (the disabled-building win sets `playerWon`).
- **Status:** candidate, not opened.

### fix/mind-control-ends-battle: Battle: Taking control of the last enemy ends the battle (#1736)

- **Fork commits:** 520e3018 (part: `BattleUnit::changeOwner` calls `checkMissionEnd`)
- **Scope:** one line at the end of `changeOwner`.
- **Spec file:** doc/battle-end-tracker-spec.md, from battle-end-spec.md section 7
- **Test:** `checkMindControlEnd`
- **Upstream code:** same. Closes upstream issue #1736.
- **Depends on:** none.
- **Status:** candidate, not opened.

### fix/no-stun-recovery-after-outcome: Battle: No stun recovery once the outcome is decided (#1772)

- **Fork commits:** 520e3018 (part: `BattleUnit::updateRegen`)
- **Scope:** no stun decrease and no rising while `missionEndTimer` runs.
- **Spec file:** doc/battle-end-tracker-spec.md, section 7
- **Test:** `checkNoRecoveryAfterOutcome`
- **Upstream code:** upstream PR #1773 (Nikita Makarov, "Battle: no stun recovery once the
  mission outcome is decided", open) makes the same change and matches the original; prefer it
  and do not open this one. The fork's version also keeps the Spawning Chamber's objectives down
  (part of fix/alien-building-objectives).
- **Depends on:** none.
- **Status:** candidate, not opened (covered by #1773).

### fix/downed-units-keep-items: Battle: A stunned unit keeps its gear; a dead one keeps its armour (#739)

- **Fork commits:** 520e3018 (part: `BattleUnit::dropDown`)
- **Scope:** a stunned unit drops only a primed item in a hand; a dead one drops all but armour.
- **Spec file:** doc/battle-end-tracker-spec.md, section 7
- **Test:** `checkDownedUnitsItems`
- **Upstream code:** same. Answers upstream issue #739 (its claim "only hand items drop" is close:
  the original drops only a primed one).
- **Depends on:** fix/battle-recover-carried-items.
- **Status:** candidate, not opened.

### fix/battle-rating-thresholds: Battle: Rate the battle against what was at stake

- **Fork commits:** 4d02563e Battle: Rate the battle against what was at stake
- **Scope:** `BattleScore`: the original's rating thresholds from new saved members `ratingBest`
  and `ratingWorst` (counted in `enterBattle` and `spawnReinforcements`), "Average" for "OK",
  leadership bonus never negative and without friendly fire, unconscious hostile humans counted
  on a win.
- **Spec file:** doc/battle-rating-spec.md, from battle-end-spec.md section 5
- **Test:** tests/test_og_mission_rating.cpp
- **Upstream code:** same; the serialize XML gets the two members. The reinforcement line belongs
  to fix/alien-reinforcements if that goes first.
- **Depends on:** none.
- **Status:** candidate, not opened.

### fix/armour-whole-after-battle: Battle: Worn armour is whole again after the battle (#717)

- **Fork commits:** d72eb20a Battle: Worn armour is whole again after the battle
- **Scope:** `Battle::finishBattle` gives every armour piece an agent brings home its full value.
- **Spec file:** doc/battle-end-armour-spec.md, from battle-end-spec.md section 6
- **Test:** `checkArmourRestored`
- **Upstream code:** same. Closes upstream issue #717.
- **Depends on:** none.
- **Status:** candidate, not opened.

### fix/battle-promotions: Battle: Promote agents by the original's rules

- **Fork commits:** da6fde10 Battle: Promote agents by the original's rules
- **Scope:** `Battle::pickPromotions` (static, testable): the original's ratios, minimum score 5,
  counts that rise with each promotion, cap 7, player's soldiers only, unconscious agents only
  after a win, none in a skirmish; the debriefing form gets PROMOTION_6 and PROMOTION_7.
- **Spec file:** doc/battle-promotions-spec.md, from battle-end-spec.md section 9 (flag the
  squaddie rule's precedence as a question in the PR)
- **Test:** tests/test_og_promotions.cpp
- **Upstream code:** same; upstream's loop is the one replaced.
- **Depends on:** none.
- **Status:** candidate, not opened.

### fix/alien-reinforcements: Battle: Alien dimension reinforcements come one at a time

- **Fork commits:** c870b02d Battle: Alien dimension reinforcements come one at a time; 520e3018
  (part: `TACP::alien_building_pads`, only a pad's first tile marked)
- **Scope:** one unit per interval, of a kind already in the battle (Anthropod, Skeletoid,
  Spitter, Popper), on the first pad from a random tile; a body cleared when 60 units are in;
  400 original ticks per turn-based round. The `reinforcementSpawners` table goes.
- **Spec file:** doc/alien-reinforcements-spec.md, from battle-end-spec.md section 8
- **Test:** `checkReinforcements`
- **Upstream code:** same; drop the `addRatingPotential` line unless fix/battle-rating-thresholds
  is in.
- **Depends on:** none.
- **Status:** candidate, not opened.

### fix/battle-kill-relations: Battle: Kills change relations by the victim's value

- **Fork commits:** b7363802 (part: `BattleUnit::die`)
- **Scope:** 3V / V/2 for the victim's side, -V/2 for its allies, +V/4 for its enemies, nothing
  for the civilians' own attitude, sides by current control.
- **Spec file:** doc/battle-kill-relations-spec.md, from battle-end-spec.md section 10
- **Test:** `checkKillRelations`
- **Upstream code:** differs: upstream's `adjustRelationTo` has no ripple flag and changes X-COM's
  row; call it as upstream does, and expect upstream's `x < -50` hostility band in the test.
- **Depends on:** none.
- **Status:** candidate, not opened.

### fix/loot-craft-at-building: Battle: Every craft of the player's at a building takes loot

- **Fork commits:** b7363802 (part: `Battle::getPlayerVehicles`)
- **Scope:** the craft at the building take loot without `AllowNearbyVehicleLootPickup`; the
  option keeps only the UFO-crash extra.
- **Spec file:** the "Which craft carry the loot" part of doc/battle-end-recovery-spec.md
- **Test:** `checkLootCraft`
- **Upstream code:** same.
- **Depends on:** none.
- **Status:** candidate, not opened.

### fix/shooting-xcom-hostile: Battle: Shooting X-COM makes the shooter's side an enemy

- **Fork commits:** 60a4683a Battle: Shooting X-COM makes the shooter's side an enemy; abe3a05d
  Battle: Only a shot aimed at an X-COM unit turns its side hostile
- **Scope:** `BattleUnit::handleCollision` sets X-COM's attitude to a non-hostile shooter's side
  to -50 when the projectile hits the X-COM unit it was aimed at (`trackedUnit`); stray shots and
  blasts change nothing.
- **Spec file:** the "Shooting X-COM" part of doc/battle-kill-relations-spec.md
- **Test:** the last block of `checkKillRelations` (split it out), with the stray shot check
- **Upstream code:** same.
- **Depends on:** none.
- **Status:** candidate, not opened.

### fix/unit-value-by-rank: Battle: Each rank adds 2 to a unit's value

- **Fork commits:** 3ee72bd6 Battle: Each rank adds 2 to a unit's value
- **Scope:** new `BattleUnit::getValue()` (type's value + 2 x rank), used for casualties, the kill
  score, kill relations, the rating stakes and the brainsucker penalty in place of
  `agent->type->score`.
- **Spec file:** the "Unit value by rank" part of doc/battle-promotions-spec.md, from
  battle-end-spec.md section 9
- **Test:** `checkRankValue` (a sergeant's death costs its value + 6)
- **Upstream code:** same for `die`, `finishBattle` and `battleunitmission.cpp`; the
  `addRatingPotential` and kill-relations uses only exist with fix/battle-rating-thresholds and
  fix/battle-kill-relations, so leave those lines to whichever lands second.
- **Depends on:** none.
- **Status:** candidate, not opened.

### fix/base-defence-containment-aliens: Battle: Aliens in the alien containment do not hold off a base defence win

- **Fork commits:** 6d409896 Battle: Aliens in the alien containment do not hold off a base
  defence win
- **Scope:** the extractor marks the base map's raw enemy spawn blocks (only in the two alien
  containment facilities) as `LineOfSightBlock::alien_containment` (saved member); in a base
  defence `Battle::checkMissionEnd` does not count an alien whose tile is in such a block.
- **Spec file:** doc/battle-end-check-spec.md, from battle-end-spec.md section 4 (the base defence
  exclusion)
- **Test:** `checkContainmentAliens`
- **Upstream code:** upstream's `checkMissionEnd` counts differently (movement test, no
  `keepsSideInBattle`); add the same `continue` to its unit loop.
- **Depends on:** none (re-extract the data).
- **Status:** candidate, not opened.

## City

<!-- lane: city. Entries below this line. -->

### fix/beam-weapon-ammo: Vehicle weapons with no ammunition item never run dry

- **Fork commits:** "City: Weapons with no ammunition item never run dry"
- **Scope:** the extractor gives vehicle weapons whose original ammunition item is -1 (the three
  Disruptor Beams, the Plasma Defense Array) `max_ammo` 0, which the game already treats as
  unlimited. UFOs no longer run out after 100-450 shots.
- **Spec file:** doc/beam-weapon-ammo-spec.md, from doc/city-rules-spec.md section 2
- **Test:** tests/test_og_beam_weapons.cpp (upstream: add to TEST_LIST or a test_serialize-style
  block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (tools/extractors/extract_vehicle_equipment.cpp).
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-fuel-rate: Fuel burns and refuels as in the original

- **Fork commits:** "City: Fuel burns and refuels as in the original", "City: The starting craft
  have a full tank" (fix of the first: the new-game craft got the tank size in stores)
- **Scope:** every 5 minutes an X-COM craft out in the city burns its weight / 50 points from a
  tank of 1000 x the engine's capacity, moving or not; one step or less left sends it home and
  refuses a launch; refuelling adds one unit of stores (1000 points) per 5 minutes with the
  original's messages; old saves' fuel is converted on load; the stats screen shows fuel in %.
- **Spec file:** doc/fuel-spec.md, from doc/city-rules-spec.md section 1
- **Test:** tests/test_og_fuel.cpp, plus the launch check in tests/test_messages.cpp (fork-only
  test; upstream: fold the launch check into test_og_fuel.cpp). Upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges.
- **Upstream code:** differs: upstream warns at 2 units left but has no return home and no
  launch refusal (those come with the fork's game-sequence work, #1798); write `burnFuel` on
  upstream's `updateEachSecond` code and leave the low-fuel order to #1798. Upstream already has
  the owner fix (795eb522).
- **Depends on:** #1798 for the low-fuel return home and launch refusal parts.
- **Status:** candidate, not opened.

### pr/og-investigate-refusal: Refuse to investigate or raid a building below 10% intact

- **Fork commits:** "City: Refuse to investigate or raid a destroyed building"
- **Scope:** `Building::isDestroyed` (human city, below 10% intact); the building screen refuses
  Investigate and Raid with their own texts when it is true, instead of only when no part is left.
- **Spec file:** doc/investigate-refusal-spec.md, from doc/city-rules-spec.md section 4
- **Test:** tests/test_og_building_destroyed.cpp (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** upstream's buildingscreen.cpp is the same; upstream has no
  `isAtLeastTenPercentIntact`/`originalStructure` (they come with #1738).
- **Depends on:** #1738 (the 10% measure).
- **Status:** candidate, not opened.

### pr/og-base-loss: Lose a base as the original does

- **Fork commits:** "City: Lose a base as the original does"
- **Scope:** a base is lost once its building is below 10% intact; `Base::die` no longer kills
  the people and craft inside or collapses the building; it unassigns the base's research
  (progress kept), removes its labs and workshops, and rehomes X-COM craft and people round robin
  to the remaining bases. Killing everyone when the crew quarters fall becomes the option
  `OpenApoc.NewFeature.CrewQuartersCollapseKills`, off by default (removed 2026-12-27: the
  original does kill them, see pr/og-hiring-and-tile-deaths).
- **Spec file:** doc/base-loss-spec.md, from doc/city-rules-spec.md section 3
- **Test:** tests/test_og_base_loss.cpp (upstream: add to TEST_LIST or a test_serialize-style
  block until ci/auto-register-tests merges)
- **Upstream code:** base.cpp and building.cpp are the same as the fork's apart from the 10%
  measure (`isAtLeastTenPercentIntact`, from #1738) and `Building::isDestroyed` (from
  pr/og-investigate-refusal); without them, the PR can keep the `!isAlive()` trigger and change
  only `Base::die`. The fork's all-out attack (#1810) does not touch this code.
- **Depends on:** #1738 for the 10% trigger; pr/og-investigate-refusal for `isDestroyed`
  (or carry the one-line helper).
- **Status:** candidate, not opened.

### pr/og-ufo-production-stop: Stop UFO production once the Control Chamber is won

- **Fork commits:** "City: Stop UFO production once the Control Chamber is won"
- **Scope:** `GameState::updateUfoGrowth` returns at once when the Control Chamber's
  `researchUnlock` topic is complete. No new state.
- **Spec file:** doc/ufo-production-spec.md, from doc/first-infestation-spec.md section 2 (the
  stop rule)
- **Test:** tests/test_og_ufo_production.cpp (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** differs: upstream has 48e25160 and 7dc7f36c (#1730, #1786), which stop
  growth when every `spawnsUfos` building (the Organic Factory) is destroyed. The PR replaces that
  check with the Control Chamber rule and explains why (the original never reads the buildings'
  tiles; winning the Organic Factory changes nothing); it can drop or keep the unused
  `spawnsUfos` field. The rest of upstream's `updateUfoGrowth` is the same.
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-city-damage-score: Score "damage to city" per hit by X-COM or the aliens (#776)

- **Fork commits:** "City: Score damage to the city per hit, as the original does"
- **Scope:** `Scenery::scoreHit`, called from `handleCollision`: every projectile hit by an X-COM
  or alien craft on a building's tile in the human city costs the tile's value; `Scenery::die` no
  longer scores destroyed tiles (any cause, roads included).
- **Spec file:** doc/city-damage-score-spec.md, from doc/city-rules-spec.md section 5
- **Test:** tests/test_og_city_damage_score.cpp (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** the score lines in `Scenery::die` are the same; upstream's
  `handleCollision` differs only in its relation code (the fork's #1802), which the PR leaves
  alone: add the `scoreHit` call before `applyDamage`.
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-infiltration-graph: Infiltration graph on the original's scale, days and curves

- **Fork commits:** "City: Draw the infiltration graph as the original does"
- **Scope:** the graph shows 0..200 (not 0..100, which clipped every organisation over 100), 56
  days at 6 pixels a day, as B-spline curves, placed on the original's clip rectangle
  (`data/forms/city/infiltration.form`); organisations keep 55 past days instead of every day.
- **Spec file:** doc/infiltration-graph-spec.md, from doc/city-rules-spec.md section 6
- **Test:** tests/test_og_infiltration_history.cpp (the history length); the graph itself was
  checked on screen. Upstream: add to TEST_LIST or a test_serialize-style block until
  ci/auto-register-tests merges.
- **Upstream code:** same as the fork's (infiltrationscreen.cpp, the form, organisation.cpp's
  history function).
- **Depends on:** none.
- **Status:** candidate, not opened.

### opt/nightly-scenery-repair: Make nightly building repair an option

- **Fork commits:** "City: Nightly building repair becomes an option, off by default"
- **Scope:** `City::dailyLoop` runs `repairScenery` only with the new option
  `OpenApoc.NewFeature.NightlySceneryRepair`. Upstream would likely want the option **on** by
  default (it is upstream's own feature); the PR's point is the switch and the documentation that
  the original never repairs the city.
- **Spec file:** doc/scenery-repair-spec.md, from doc/city-rules-spec.md section 13
- **Test:** the repair part of tests/test_og_city_extras.cpp (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (city.cpp `dailyLoop`, options.cpp/.h, moreoptions.cpp).
- **Depends on:** none.
- **Status:** candidate, not opened.

### opt/rescue-wreck-towing: Make towing crashed vehicles an option

- **Fork commits:** "City: Towing wrecks home becomes an option, off by default"
- **Scope:** `VehicleMission::canRecoverVehicle` and the city view's recovery order allow towing a
  crashed non-alien vehicle only with `OpenApoc.NewFeature.RescueWreckTowing`. Upstream would
  likely want it on by default; the PR documents that the original has no towing.
- **Spec file:** doc/wreck-towing-spec.md, from doc/city-rules-spec.md section 13
- **Test:** the towing part of tests/test_og_city_extras.cpp (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (vehiclemission.cpp `canRecoverVehicle`, cityview.cpp).
- **Depends on:** none.
- **Status:** candidate, not opened.

### opt/vehicle-weapon-toggle: Make the vehicle weapon switches an option

- **Fork commits:** "City: The vehicle weapon switches become an option, off by default"
- **Scope:** `VEquipment::canFire` ignores `disabled` and the city view hides the weapon switches
  unless `OpenApoc.NewFeature.VehicleWeaponToggle` is on. Upstream would likely want it on by
  default; the PR documents that the original has no such switch.
- **Spec file:** doc/vehicle-weapon-toggle-spec.md, from doc/city-rules-spec.md section 13
- **Test:** the weapon part of tests/test_og_city_extras.cpp (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (vequipment.cpp `canFire`, cityview.cpp).
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-tile-damage-threshold: A city tile breaks when the damage reaches its constitution

- **Fork commits:** "City: A tile breaks when the damage reaches its constitution"
- **Scope:** `Scenery::applyDamage`: destroy at damage >= constitution (was >), never for
  constitution 255.
- **Spec file:** doc/city-tile-damage-spec.md, from doc/city-rules-spec.md section 14
- **Test:** tests/test_og_tile_damage.cpp (upstream: add to TEST_LIST or a test_serialize-style
  block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (scenery.cpp `applyDamage`).
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-building-workforce: Damage does not lower a building's workforce

- **Fork commits:** "City: Damage no longer lowers a building's workforce"
- **Scope:** removes `Building::updateWorkforce` and its daily call in `City::dailyLoop`; the
  maximum set by `initBuilding` stays.
- **Spec file:** doc/building-workforce-spec.md, from doc/city-rules-spec.md section 14
- **Test:** tests/test_og_building_workforce.cpp (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (city.cpp `dailyLoop`, building.cpp/.h).
- **Depends on:** none.
- **Status:** candidate, not opened.

### doc/og-shield-shifter: Document the shield and Dimension Shifter differences (no code change)

- **Fork commits:** "City: Record the shield and Shifter differences as deliberate"
- **Scope:** documentation and a guard test only. Upstream already behaves like the fork (excess-only
  shield, Shifter grants gate passage); the PR would add the spec and the test so the choice is
  visible, and correct nothing.
- **Spec file:** doc/shield-and-gates-spec.md, from doc/city-rules-spec.md section 12 (also the
  altitude note in section 14: no difference)
- **Test:** tests/test_og_shield_shifter.cpp (upstream: add to TEST_LIST or a test_serialize-style
  block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (vehicle.cpp `applyDamage`, `hasDimensionShifter`).
- **Depends on:** none. Low priority; only if upstream wants the record.
- **Status:** candidate, not opened.

### pr/og-out-of-fuel-crew: Out of fuel explodes and reports the crew killed

- **Fork commits:** "City: Out of fuel, an explosion and the crew reported killed"
- **Scope:** with `CrashingOutOfFuel` off, the craft explodes (doodad and sound) before it is
  removed; `Vehicle::die` kills its agents with `Agent::die(state, false)`, so each of the
  player's agents killed aboard gets "Unit killed", whatever removed the craft.
- **Spec file:** doc/fuel-spec.md (with pr/og-fuel-rate), from doc/city-rules-spec.md section 1
- **Test:** the out-of-fuel part of tests/test_og_fuel.cpp (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** `Vehicle::die`'s agent loop is the same; upstream's out-of-fuel code differs
  (no `burnFuel`; the silent `die` sits in `updateEachSecond`), so the explosion goes there.
- **Depends on:** pr/og-fuel-rate for the test (or rewrite the test on upstream's fuel ticks).
- **Status:** candidate, not opened.

### pr/og-gate-refused-wait: A craft that cannot pass a gate waits on it

- **Fork commits:** "City: A craft that cannot pass a gate waits on it"
- **Scope:** `VehicleMission::update`, GotoPortal finished, without a way through and with
  `CrashingDimensionGate` off: no `takePositionNearPortal`; the mission ends and the craft stays.
- **Spec file:** doc/dimension-gates-spec.md, from doc/city-rules-spec.md section 11
- **Test:** tests/test_og_gate_rules.cpp, the waiting part (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (vehiclemission.cpp GotoPortal).
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-building-defence-cooldown: Defenders launch only with the attack report, 30-second cooldown

- **Fork commits:** "City: Building defenders launch only with the attack report"
- **Scope:** `Building::underAttack` returns unless the attacker is hostile, the human city is
  shown and the cooldown has run out; then the message and `VehicleAI::defendBuilding`.
  `TICKS_ATTACK_EVENT_TIMEOUT` becomes 30 game seconds (was one hour).
- **Spec file:** doc/building-defence-spec.md, from doc/vehicle-ai-spec.md section 10
- **Test:** tests/test_og_building_defence.cpp (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** differs: upstream's `underAttack` sends every capable vehicle parked in the
  building on patrol and has no `VehicleAI::defendBuilding`; the PR there is the cooldown value,
  the human-city test and launching only when the message is raised.
- **Depends on:** the fork's vehicle AI (pr for doc/vehicle-ai-spec.md 10) for the defence itself.
- **Status:** candidate, not opened.

### pr/og-road-vehicle-off-road: A road vehicle whose tile is not a road is destroyed

- **Fork commits:** "City: A road vehicle off the road is destroyed"
- **Scope:** `GroundVehicleMover::update`: for Road-type vehicles, a non-road owning tile destroys
  the vehicle (an empty tile still falls with `CrashingGroundVehicles`). ATVs keep the old test.
- **Spec file:** doc/road-vehicles-spec.md, from doc/city-rules-spec.md section 14
- **Test:** the off-road part of tests/test_og_tile_damage.cpp (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (vehicle.cpp `GroundVehicleMover::update`).
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-gate-arrival-route: Craft arriving in the alien dimension fly to the next building

- **Fork commits:** "City: Craft arriving in the alien dimension fly to the next building"
- **Scope:** ArriveFromDimensionGate start: the player's craft in the alien dimension gets a
  GotoBuilding to `VehicleMission::nextRaidableAlienBuilding` (first building with its access
  researched and its unlock topic not complete), else a GotoLocation within 5 tiles. Fixes #761.
- **Spec file:** doc/dimension-gates-spec.md, from doc/city-rules-spec.md section 11
- **Test:** tests/test_og_gate_rules.cpp, the arrival part (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (vehiclemission.cpp ArriveFromDimensionGate start).
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-alien-fleet-refresh: The alien fleet is back at full strength on each visit

- **Fork commits:** "City: The alien fleet is back at full strength on each visit"
- **Scope:** new `GameState::remakeAlienFleet`, called from `setCurrentCity` for the alien
  dimension: every alien craft there gets its default equipment (full health, shield, ammo), loses
  its orders and targets, gets the organisation-fighter profile and a new random free spot.
  Fixes #1317.
- **Spec file:** doc/alien-dimension-fleet-spec.md, from doc/city-rules-spec.md section 11
- **Test:** tests/test_og_alien_fleet.cpp (upstream: add to TEST_LIST or a test_serialize-style
  block until ci/auto-register-tests merges)
- **Upstream code:** differs: upstream's `setCurrentCity` is the same, but its AI profiles and
  `aiTarget`/`lastAttacker`/`givingUp` are fork-only; upstream would clear missions and restore
  equipment only.
- **Depends on:** the fork's vehicle AI for the profile part.
- **Status:** candidate, not opened.

### pr/og-vehicle-numbers: Vehicle numbers and "UFO n" names as in the original

- **Fork commits:** "City: Vehicle numbers and UFO names as in the original"
- **Scope:** new `Vehicle::newName` used by `City::createVehicle` and the skirmish: X-COM craft
  numbered per type (`VehicleType::numCreated`, now X-COM only), all others by the new saved
  `GameState::vehicleSerial`; an alien UFO of an unresearched type is named "UFO n" when made.
  The city view shows the stored name instead of a bare "UFO". Fixes #1404.
- **Spec file:** doc/vehicle-names-spec.md, from doc/city-rules-spec.md section 14
- **Test:** tests/test_og_vehicle_names.cpp (upstream: add to TEST_LIST or a test_serialize-style
  block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (city.cpp `createVehicle`, skirmish.cpp, cityview.cpp's
  hostile panel, gamestate.h and the serialize xml).
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-crash-landing: Craft glide down below the crash constitution; wreck lifetime

- **Fork commits:** "City: Craft glide down below the crash constitution; wrecks last 12-29 minutes"
- **Scope:** `Vehicle::applyDamage`: strictly below `crash_health`, `crash()` for every type (no
  physics fall); `Vehicle::crash`: Flying types get the Crash mission like UFOs; the Crash
  mission only refuses ground types; the landing search covers the map (radius 100, bounds
  checked). `VehicleMission::selfDestruct`: (50 + random(75)) x 2000 ticks for every type (the
  per-type table goes). `VehicleAI::canBeTargeted` allows health equal to the threshold.
- **Spec file:** doc/crash-landing-spec.md, from doc/city-rules-spec.md section 9
- **Test:** tests/test_og_crash.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** applyDamage, crash, the Crash mission, findTileToLandOn and selfDestruct are
  the same; `VehicleAI::canBeTargeted` is fork-only (drop that line upstream).
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-gate-placement: Dimension gates placed and moved as in the original

- **Fork commits:** "City: Dimension gates placed and moved as in the original"
- **Scope:** `City::canPlacePortal` (3 x 3 x 3 box, scenery only), the human city's initial gates
  (uniform over the map, levels 3..8) and their move at each incursion (5 tries within
  2 x week + 15, redrawn inside 10..130, levels 3..9); the unused `curPortalPosList` member goes.
- **Spec file:** doc/dimension-gates-spec.md, from doc/city-rules-spec.md section 11
- **Test:** tests/test_og_gate_rules.cpp, the placement part (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (city.cpp `generatePortals`, `canPlacePortal`, city.h).
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-multi-bomb: The Multi-Bomb splits at up to six hostile craft

- **Fork commits:** "City: The Multi-Bomb splits at up to six hostile craft"
- **Scope:** the extractor reads the 25th weapon record (`VEHICLE_WEAPON_DATA_OFFSET_END`) and
  builds the fragment type from the bomb's split record through a new `fillWeapon` helper, with
  one `splitIntoTypes` entry; the hand-typed fragment leaves
  `data/common_patch/gamestate/vehicle_equipment.xml`. `City::handleProjectileHit`: on expiry,
  one fragment per hostile craft within the fragment's range, at most six, no sound.
- **Spec file:** doc/multi-bomb-spec.md, from doc/city-rules-spec.md section 7
- **Test:** tests/test_og_multi_bomb.cpp (upstream: add to TEST_LIST or a test_serialize-style
  block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (extractor, common/vequipment.h, the patch file,
  city.cpp's split).
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-vehicle-acceleration: Acceleration and top speed from the first engine; a speed ramp

- **Fork commits:** "City: Vehicles speed up and slow down by their acceleration"
- **Scope:** `VehicleType::getAcceleration` / `getSpeed`: the type's values for types with a
  speed of their own, else the first engine only (acceleration power / weight clamped 1..10, top
  speed + 4 under 350 weight). Vehicles get a saved `currentSpeed` (and `speedTicks`) that
  `Vehicle::updateSpeed` moves towards the wanted speed by the acceleration every 8 ticks; the
  flying and ground movers rescale their velocity to it each update; launching sets min(4, top).
- **Spec file:** doc/vehicle-acceleration-spec.md, from doc/city-rules-spec.md section 8
- **Test:** tests/test_og_vehicle_acceleration.cpp (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** the vehicletype.h part is the same (a clean PR on its own). The ramp differs:
  `wantedSpeed`/`getMoveSpeed` are the fork's vehicle AI; upstream would ramp towards
  `getSpeed()` in the same mover lines.
- **Depends on:** the fork's vehicle AI for the wanted speed (ramp part only).
- **Status:** candidate, not opened.

### pr/og-people-travel: People walk first and call a Transtellar taxi only when no tube leads there

- **Fork commits:** "City: People walk first and call a taxi only when no tube leads there"
- **Scope:** `AgentMission::start` routes before leaving the building; with no route,
  `requestTaxi` (refused when Transtellar is hostile either way, message for the player only) and
  `callTaxi` (one Transtellar Autotaxi per agent, Airtaxi for rank 6, needs a road route or a
  landing pad). Staff no longer forced into taxis; `Agent::hire`/`transfer` walk;
  `Building::updateCargo` drops its agent ferries; the closest-building loop fix; no automatic
  return while refused with no tube home; `AllowSoldierTaxiUse` default off.
- **Spec file:** doc/people-travel-spec.md, from doc/city-rules-spec.md section 10
- **Test:** tests/test_og_people_travel.cpp (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same in agentmission.cpp/.h, agent.cpp and building.cpp (upstream's ferry
  code is the fork's); the option default differs (upstream on).
- **Depends on:** pr/og-out-of-fuel-crew for "Unit killed" when a taxi is destroyed (optional).
- **Status:** candidate, not opened.

### fix/destroy-facility-lab: Destroying a lab removes its lab

- **Fork commits:** "Bases: Destroying a lab removes its lab"
- **Scope:** `Base::destroyFacility` erased `state.research.labs` by the id of a reference it had
  just cleared, so the lab stayed; it now erases first and clears the staff list.
- **Spec file:** none (an OpenApoc bug); doc/vanilla-audit/bases.md 2.10
- **Test:** tests/test_og_destroy_lab.cpp (upstream: add to TEST_LIST or a test_serialize-style
  block until ci/auto-register-tests merges)
- **Upstream code:** same (upstream base.cpp has the identical two lines).
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-landing-pads-destructible: Landing pads can be destroyed

- **Fork commits:** "City: Landing pads can be destroyed"
- **Scope:** `Scenery::applyDamage` no longer makes pads immune; new
  `Building::hasIntactLandingPad` used where a flyer's building is chosen (fork vehicle AI) and
  for the Airtaxi call.
- **Spec file:** doc/city-rules-spec.md section 14 (tile damage)
- **Test:** tests/test_og_tile_damage.cpp, checkLandingPads (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** the scenery.cpp change and the helper are the same; the two callers are
  fork-only (vehicle AI, people travel). Upstream's landing code already skips destroyed pads.
- **Depends on:** pr/og-tile-damage-threshold (same test file).
- **Status:** candidate, not opened.

### pr/og-city-speed-scale: Craft and projectiles move at the original's speed

- **Fork commits:** "City: Craft and projectiles move at the original's speed"
- **Scope:** flying and ground movers: each tile step lasts 1536 / (3 x speed) ticks, 1536 /
  (2 x speed) on a diagonal (`cityVelocity`, `VEHICLE_STEP_PROGRESS`, turbo tiles per tick).
  City projectiles: `Projectile::cityVelocity` (S / 8 fine units a tick along the longest axis),
  `Projectile::cityAge` (the original's step costs, expiry when age > lifetime), speed kept along
  the longest axis after a guided turn; fire, Multi-Bomb fragments, aiming leads and point defence
  use the helper; the weapon range test takes the longest axis.
- **Spec file:** doc/city-speed-spec.md, from doc/city-rules-spec.md section 8
- **Test:** tests/test_og_vehicle_speed.cpp (upstream: add to TEST_LIST or a test_serialize-style
  block until ci/auto-register-tests merges)
- **Upstream code:** the projectile parts are the same (projectile.cpp/.h, vequipment.cpp, the
  lead in vehicle.cpp, city.cpp's split if pr/og-multi-bomb is in). The movers differ: upstream
  uses `getSpeed()` where the fork has `getMoveSpeed()` and the ramp; the factor goes in the same
  lines. The point-defence aim (vehicleai.cpp) is fork-only.
- **Depends on:** pr/og-vehicle-acceleration (mover lines), pr/og-multi-bomb (city.cpp split).
- **Status:** candidate, not opened.

### pr/og-people-travel-leftovers: Top-speed arrival, tube dead ends and no route step limit

- **Fork commits:** "City: People arrive at once at the top speed and stay stuck in the tubes as
  in the original"
- **Scope:** `GameState::updateTurbo` puts agents going to a building (or waiting for a taxi),
  not aboard a vehicle, into their target in the human city. `AgentMission::start` in the field
  with no route: the first building whose footprint holds the agent, else a new saved
  `AgentMission::stuck` that stops it. `setPathTo` searches without the 2000-step limit.
- **Spec file:** doc/people-travel-spec.md, from doc/city-rules-spec.md section 10
- **Test:** tests/test_og_people_travel.cpp, checkLeftovers and checkLongRoute (upstream: add to
  TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** the turbo and limit parts are the same; the dead-end part replaces code that
  pr/og-people-travel changes.
- **Depends on:** pr/og-people-travel.
- **Status:** candidate, not opened.

### pr/og-guided-turn-rate: Guided city projectiles turn at the original's rate

- **Fork commits:** "City: Guided projectiles turn at the original's rate"
- **Scope:** `CITY_PROJECTILE_TURN_PER_TICK` (0.45 degrees a rate point every 8 ticks, 8.1 x
  rate degrees a game second) for city projectiles in `Projectile::update`; battle projectiles
  keep `PROJECTILE_TURN_PER_TICK`.
- **Spec file:** doc/city-speed-spec.md, from doc/city-rules-spec.md section 8
- **Test:** tests/test_og_vehicle_speed.cpp, checkTurn (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same (projectile.cpp/.h).
- **Depends on:** pr/og-city-speed-scale (same test file and constants block).
- **Status:** candidate, not opened.

### pr/og-flyer-crash-glide: Human-built craft glide down when crashed

- **Fork commits:** "City: Crashed craft glide down and stop giving up"
- **Scope:** `FlyingVehicleMover::update` no longer sends crashed Flying craft to `updateCrashed`
  (they follow their Crash mission like UFOs); `Vehicle::crash` clears `givingUp` for every owner.
- **Spec file:** doc/city-rules-spec.md sections 8 (falling) and 9
- **Test:** tests/test_og_crash.cpp, goDown (upstream: add to TEST_LIST or a test_serialize-style
  block until ci/auto-register-tests merges)
- **Upstream code:** differs: upstream's `crash()` makes Flying craft fall, the glide is
  pr/og-crash-landing; `givingUp` is fork-only.
- **Depends on:** pr/og-crash-landing.
- **Status:** candidate, not opened.

### pr/og-turbo-vehicle-arrival: Vehicles on their way to a building arrive at once at the top speed

- **Fork commits:** "City: Vehicles arrive at once at the top speed"
- **Scope:** `GameState::updateTurbo` (human city): every vehicle out whose next order (behind
  GotoLocation, TakeOff, Land, Snooze, RestartNextMission) is GotoBuilding or InvestigateBuilding
  enters its target at once; flyers only when `Building::hasIntactLandingPad`.
- **Spec file:** doc/city-rules-spec.md section 10
- **Test:** tests/test_og_turbo_vehicles.cpp (upstream: add to TEST_LIST or a
  test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same (`updateTurbo` is upstream's); needs the pad helper.
- **Depends on:** pr/og-landing-pads-destructible (`hasIntactLandingPad`).
- **Status:** candidate, not opened.

## Bases

<!-- lane: bases. Entries below this line. -->

### fix/alien-containment-sizes: Extractor: Read alien containment sizes from the original's table

- **Fork commits:** 39d0d417 Extractor: Read alien containment sizes from the original's table
- **Scope:** Reads the 15-entry containment size table from UFO2P.EXE instead of hard-coded live/dead sizes; only a dead Multiworm takes 1.
- **Spec file:** doc/bases-spec.md section 1 ("Alien containment"), sizes table only
- **Test:** tests/test_og_containment_sizes.cpp (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (the extractor block and DataChunk code are unchanged upstream).
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/lab-workshop-cap: Bases: Cap labs and workshops at 6 small and 4 large

- **Fork commits:** 26c423c1 Bases: Cap labs and workshops at 6 small and 4 large
- **Scope:** New BuildError TooManyLabs in Base::canBuildFacility and the "Building Regulations" refusal in the base screen.
- **Spec file:** doc/bases-spec.md section 2 ("Facilities"), lab cap paragraph
- **Test:** tests/test_og_lab_cap.cpp (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** differs: upstream's base.cpp has makeCorridors/fitsInCorridors around canBuildFacility; re-apply the cap check in upstream's non-free branch.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/facility-funds-strict: Bases: A facility costs less than the balance, not as much

- **Fork commits:** b04cde26 Bases: A facility costs less than the balance, not as much
- **Scope:** Base::canBuildFacility refuses when the balance equals the cost.
- **Spec file:** doc/bases-spec.md section 2, "Funds"
- **Test:** tests/test_og_facility_funds.cpp (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** differs only in surrounding lines (makeCorridors refactor); one-line change.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/workshop-storage-halt: Workshops: Stop manufacturing when the stores are full

- **Fork commits:** 21fe13f8 Workshops: Stop manufacturing when the stores are full
- **Scope:** Lab::update halts before a unit that would not fit (ResearchTopic::fitsInStores) with the original's storage text; the order screen refuses a first unit that does not fit.
- **Spec file:** doc/bases-spec.md section 3 ("Manufacturing")
- **Test:** tests/test_og_workshop_storage.cpp (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** differs: upstream's Lab::update differs from the fork's (funds check); rewrite the hunk against upstream; GameManufactureEvent::storageFull and the cityview text switch apply as is.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/stores-in-transit: Bases: Count goods in transit against the stores

- **Fork commits:** e7d3dcac Bases: Count goods in transit against the stores
- **Scope:** Base::getCapacityUsed(Stores) adds non-bio cargo bound for the base, in buildings and in vehicles.
- **Spec file:** doc/bases-spec.md section 4 ("Stores")
- **Test:** tests/test_og_stores_in_transit.cpp (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (upstream also keeps GameState::buildings, with per-city StateRef lists).
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/part-clip-storage: Bases: A part clip takes no stores space

- **Fork commits:** 254ede5c Bases: A part clip takes no stores space
- **Scope:** Clips count store_space x (rounds / max_ammo), rounded down.
- **Spec file:** doc/bases-spec.md section 4, clips paragraph
- **Test:** tests/test_og_stores_clips.cpp (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's apart from context lines.
- **Depends on:** none
- **Status:** candidate, not opened.

### feat/containment-overflow: Bases: Ask what to do with specimens that overfill the containment

- **Fork commits:** 8f22d8ad Bases: Ask what to do with specimens that overfill the containment
- **Scope:** Base::checkAlienArrival raises a new AlienContainmentExceeded event on arrival by craft, transfer or base defence; the city view offers Destroy or the containment screen (forced).
- **Spec file:** doc/bases-spec.md section 1, "Arrival"
- **Test:** tests/test_og_containment_overflow.cpp (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** differs: touches shared lists (gameeventtypes.h enum and gamestate_serialize.xml values; append at the end upstream), vehicle.cpp getServiceDestination, building.cpp updateCargo and battle.cpp base-defence loot, all different upstream; re-apply each hook by hand.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/destroy-facility-texts: Bases: Use the original's destroy refusal and containment texts

- **Fork commits:** 3739965f Bases: Use the original's destroy refusal and containment texts
- **Scope:** Per-facility "Can't destroy" texts, and "Alien Containment is not in use at this base." whenever no specimens are held.
- **Spec file:** doc/bases-spec.md sections 1 (containment button) and 2 (destroying)
- **Test:** tests/test_og_containment_empty.cpp (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (basescreen.cpp is unchanged upstream; alienContainmentIsEmpty is a few lines in base.cpp).
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/base-purchase-price: City: Buy a base at the original's price and with its refusals

- **Fork commits:** dba0bba0 City: Buy a base at the original's price and with its refusals
- **Scope:** Base::getPurchasePrice (2000 per basement column under the 8x8 window) and Base::canPurchase (destroyed, not for sale, 16 bases, price not below balance) used by the buy-base screen.
- **Spec file:** doc/bases-spec.md section 5 ("Buying a base"); also the game-sequence-spec note on group 24
- **Test:** tests/test_og_base_purchase.cpp (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** differs: needs Building::isAtLeastTenPercentIntact and originalStructure, which upstream lacks (fork's first-infestation work); bring them or use upstream's isAlive as a stand-in. basebuyscreen.cpp is the same.
- **Depends on:** the PR that brings isAtLeastTenPercentIntact, if any; otherwise none
- **Status:** candidate, not opened.

### fix/purchase-delivery: Purchases: Deliver from the seller's nearest factory in its own Airtrans

- **Fork commits:** e43821aa Purchases: Deliver from the seller's nearest factory in its own Airtrans
- **Scope:** Organisation::getPurchaseBuilding picks the nearest factory, else the nearest building; the spawned carrier for a purchase is the seller's own; a seller with no building takes no order and the buy screen shows "Industrial Action" or "Vehicle Licensing Problem".
- **Spec file:** doc/bases-spec.md section 6, "Purchases"
- **Test:** tests/test_og_purchase_delivery.cpp (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** differs: uses Building::getOriginalCentre (fork-only; inline it), upstream's organisation.cpp and building.cpp differ around the changed blocks; transactioncontrol/buyandsellscreen/transactionscreen are the same. Only meaningful with CallExistingFerry off.
- **Depends on:** none (behaviour assumes CallExistingFerry off, the options lane's default candidate)
- **Status:** candidate, not opened.

### fix/transfer-hostile-row: Transfers: Refuse goods as the row is raised and recall transferred craft

- **Fork commits:** f32bcba8 Transfers: Refuse goods as the row is raised and recall transferred craft
- **Scope:** Transfer screen refuses goods/specimen rows while every transport company is hostile (Base::getHostileTransportCompany); people and craft are not checked; Base::transferVehicle sends a transferred craft home whatever it does. Could be split in two PRs (refusal, recall).
- **Spec file:** doc/bases-spec.md section 6, "Transfers"
- **Test:** tests/test_og_transfers.cpp (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's in transferscreen.cpp and transactioncontrol; base.cpp additions are new functions.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/vehicle-equipment-slots: Vehicle equipment: Whole engine and weapon slots, no pick-up of alien items

- **Fork commits:** 3182ce4b Vehicle equipment: Whole engine and weapon slots, no pick-up of alien items
- **Scope:** Vehicle::canAddEquipment accepts an engine/weapon no larger than its slot wherever dropped; VEquipment::equipFromBase loads without the out-of-ammo event; unresearched alien items cannot be picked up. Could be split in three PRs.
- **Spec file:** doc/bases-spec.md section 7 ("Vehicle equipment")
- **Test:** tests/test_og_vehicle_slots.cpp (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** differs: vehicle.cpp and vequipment.cpp differ upstream elsewhere; the changed functions are the same, so the hunks should apply; vequipscreen.cpp is the same.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/first-base-site: New game: Start in a site as large as the original requires

- **Fork commits:** 26d62796 New game: Start in a site as large as the original requires
- **Scope:** fillPlayerStartingProperty draws as the original (random building, walk to the next site, retry unless 4x4 and 20 layout cells); Base::canBeFirstBase.
- **Spec file:** doc/bases-spec.md section 8 ("The first base")
- **Test:** tests/test_og_first_base.cpp (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** differs: upstream's gamestate.cpp is far apart from the fork's, but fillPlayerStartingProperty's site choice is the same block; city->buildings is the same file-ordered vector.
- **Depends on:** none
- **Status:** candidate, not opened.

## Data and battle maps

<!-- lane: data and maps. Entries below this line. -->

### fix/power-station-map: Extractor: Power Station battles use the Power Station map

- **Fork commits:** 4e6a847d Extractor: Power Station battles use the Power Station map
- **Scope:** one index in `extract_buildings.cpp`: the Space Ship map substitution was on function 31
  (Power Station) instead of 30.
- **Spec file:** doc/power-station-map-spec.md, from doc/battle-maps-spec.md section 1
- **Test:** tests/test_og_power_station_map.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (upstream has the same `case 31:` line).
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/recruit-stamina-strength: X-COM recruits get the original's stamina and strength

- **Fork commits:** 1761bafc X-COM recruits get the original's stamina and strength
- **Scope:** stamina and strength ranges of the human, hybrid and android agent types in
  `data/common_patch/gamestate/agent_types.xml`.
- **Spec file:** doc/recruit-stats-spec.md, from doc/extracted-data-spec.md section 1
- **Test:** tests/test_og_recruit_stats.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (the patch file does not differ).
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/airguard-burst: Airguard Anti-Air Cannon fires one projectile per shot

- **Fork commits:** b741c234 Airguard Anti-Air Cannon fires one projectile per shot
- **Scope:** the cannon's burst in `data/common_patch/gamestate/vehicle_equipment.xml` from 2 to 1.
- **Spec file:** doc/vehicle-weapon-burst-spec.md, from doc/extracted-data-spec.md section 2
- **Test:** tests/test_og_vehicle_weapon_burst.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/projectile-trail-rows: Extractor: projectile trail rows start with their length

- **Fork commits:** ca9ed75c Extractor: projectile trail rows start with their length
- **Scope:** the trail sprite row struct and its two readers: byte 0 is the length, not a sprite.
- **Spec file:** doc/projectile-trails-spec.md, from doc/extracted-data-spec.md section 3
- **Test:** tests/test_og_projectile_trails.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** same reader code upstream; the fork's `extract_agent_equipment.cpp` differs elsewhere (other
  lanes), so apply the hunk by hand.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/equipment-set-empty-rows: Equipment sets keep their empty rows

- **Fork commits:** d7a8a08a Equipment sets keep their empty rows
- **Scope:** the extractor keeps the empty rows of the score-based equipment sets and
  `EquipmentSet::generateEquipmentList` gives nothing for an empty row.
- **Spec file:** doc/equipment-sets-spec.md, from doc/extracted-data-spec.md section 4
- **Test:** tests/test_og_equipment_sets.cpp; the fork also adjusted tests/test_battle_ai.cpp, which
  upstream does not have (drop that hunk) (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** same `generateEquipmentList` upstream; `extract_agent_equipment.cpp` differs elsewhere.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/android-damage-row: X-COM androids take damage by the human row

- **Fork commits:** 0f7fc191 X-COM androids take damage by the human row
- **Scope:** the android agent type's damage modifier in `data/common_patch/gamestate/agent_types.xml`.
- **Spec file:** doc/android-damage-spec.md, from doc/extracted-data-spec.md section 5
- **Test:** tests/test_og_android_damage.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/takeover-equipment-tier: Taken-over organisations arm their people three tiers higher

- **Fork commits:** 5365a984 Taken-over organisations arm their people three tiers higher
- **Scope:** `Agent` creation adds 3 to the equipment tier of an organisation with `takenOver` set.
- **Spec file:** doc/takeover-tier-spec.md, from doc/extracted-data-spec.md section 6
- **Test:** tests/test_og_takeover_tier.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** same code at upstream `agent.cpp:171`; the file differs elsewhere, apply by hand.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/base-defence-defenders: Base defence takes the original's defenders

- **Fork commits:** 3b00d624 Base defence takes the original's defenders
- **Scope:** `BattleMap::getBaseDefenders`: agents in the base (and soldiers in vehicles parked there)
  take part, each role cut in proportion when they exceed the places left by the turrets.
- **Spec file:** doc/base-defenders-spec.md, from doc/battle-maps-spec.md section 2
- **Test:** tests/test_og_base_defenders.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** differs: the fork's `battlemap.cpp` has 300 other changed lines; rewrite the caller in
  upstream's `createBattle` base-defence branch.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/base-turrets: Base turrets carry the original's weapons and armour

- **Fork commits:** 3e93a377 Base turrets carry the original's weapons and armour
- **Scope:** the two turret agent types (plasma gun with a spare pod, disruptor gun; armour 35), the
  removal of the made-up turret weapons, the map code to type mapping, and the spare pod in
  the turret's left hand.
- **Spec file:** doc/base-turrets-spec.md, from doc/battle-maps-spec.md section 3
- **Test:** tests/test_og_base_turrets.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** differs: `agent_equipment.xml` and `battlemap.cpp` differ upstream; redo the guardian loop
  hunk by hand.
- **Depends on:** fix/base-defence-defenders (shares the turret place count)
- **Status:** candidate, not opened.

### fix/alien-filler-sectors: Extractor: alien dimension maps take their filler sectors

- **Fork commits:** 49e425dc Extractor: alien dimension maps take their filler sectors
- **Scope:** `extract_battlescape_map.cpp` adds the 59alien1 or 60alien2 sectors to the nine alien
  building maps, as the original does.
- **Spec file:** doc/alien-filler-sectors-spec.md, from doc/battle-maps-spec.md section 4
- **Test:** tests/test_og_alien_maps.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** differs by 28 lines elsewhere in the file; the helpers are new and apply cleanly.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/map-generator: Battle maps: place sectors by the original's rules

- **Fork commits:** 56d3689d Battle maps: place sectors by the original's rules
- **Scope:** new `BattleMap::generateOriginalMap`: mandatory sectors largest first, optional ones
  by copies left, random origin then first fit; `createBattle` uses it.
- **Spec file:** doc/battle-map-generator-spec.md, from doc/battle-maps-spec.md section 5
- **Test:** tests/test_og_map_generator.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** differs: `battlemap.cpp` and `generateMap`'s signature differ upstream; rewrite the call site.
- **Depends on:** fix/alien-filler-sectors (the test uses an alien map)
- **Status:** candidate, not opened.

### fix/alien-big-room-entrances: Alien dimension: a big room closes the map edges it touches

- **Fork commits:** 8a71b50f Alien dimension: a big room closes the map edges it touches
- **Scope:** new saved `Battle::closedEntrances`, set by `fillMap` for 2x2 alien sectors and used by the
  spawn and reinforcement checks.
- **Spec file:** doc/alien-entrances-spec.md, from doc/battle-maps-spec.md section 6
- **Test:** tests/test_og_alien_maps.cpp (the entrance part) (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** differs: `battle.cpp` (1300 lines) and `gamestate_serialize.xml` differ; the reinforcement
  code the mask feeds is fork-only, so upstream gets the spawn check only.
- **Depends on:** fix/alien-filler-sectors, fix/map-generator
- **Status:** candidate, not opened.

### fix/vehicle-ammo-capacity: Ufopaedia: vehicle weapons show the original's ammo capacity

- **Fork commits:** 149a90a7 Ufopaedia: vehicle weapons show the original's ammo capacity
- **Scope:** extract the vehicle weapon record's divisor into saved `VEquipmentType::ammo_capacity_divisor`
  and show `getShownAmmoCapacity()` on the Ufopaedia page; combat unchanged.
- **Spec file:** doc/vehicle-ammo-capacity-spec.md, from doc/extracted-data-spec.md section 7
- **Test:** tests/test_og_vehicle_ammo_capacity.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** state code the same; `ufopaediacategoryview.cpp` differs by 145 lines, redo the page hunk.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/base-defence-map: Base defence: the map is the used part of the base

- **Fork commits:** 47292960 Base defence: the map is the used part of the base
- **Scope:** `generateBase` uses the bounding box of the used cells cut to 36, construction sites for
  facilities being built, and a zero-initialised corridor array.
- **Spec file:** doc/base-defence-map-spec.md, from doc/battle-maps-spec.md section 7
- **Test:** tests/test_og_base_defence_map.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** differs: `battlemap.cpp` differs upstream; `generateBase` itself is close, apply by hand.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/vehicle-armour-sides: Extractor: vehicle armour by the original's side order

- **Fork commits:** 3b57ec07 Extractor: vehicle armour by the original's side order
- **Scope:** the order of the six armour words in `tools/extractors/common/vehicle.h`.
- **Spec file:** doc/vehicle-armour-spec.md, from doc/extracted-data-spec.md section 8
- **Test:** tests/test_og_vehicle_armour.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** differs by 4 lines elsewhere in the struct; the field order change applies by hand.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/doodad-frames: Extractor: doodads take the original's frames and timing

- **Fork commits:** 168d4d22 Extractor: doodads take the original's frames and timing
- **Scope:** read the city and battle doodad frame tables from the executables and show each frame for 2
  ticks.
- **Spec file:** doc/doodad-animations-spec.md, from doc/extracted-data-spec.md section 9
- **Test:** tests/test_og_doodads.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** `extract_doodads.cpp` is the same; `ufo2p.*` and `tacp.*` differ elsewhere, add the two chunks
  by hand.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/base-minimap-cells: Base minimap: mark only the cells of a base's building

- **Fork commits:** 4eda11ed Base minimap: mark only the cells of a base's building
- **Scope:** `BaseGraphics::drawMinimap` marks the base buildings' basement cells only.
- **Spec file:** doc/base-minimap-spec.md, from doc/extracted-data-spec.md section 10
- **Test:** tests/test_og_base_minimap.cpp, which links `OpenApoc_GameUI` (one `if` in the test
  CMake loop) (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** differs by 18 lines elsewhere in the file; apply by hand.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/stage-commands: Framework: carry out stage commands queued while commands run

- **Fork commits:** 2065fddf Framework: carry out stage commands queued while commands run
- **Scope:** `Framework::run` hands the stage queue to a new `processStageCommands()`, which takes
  commands from the front until the queue is empty, so a command queued by a stage's `begin()`
  or `resume()` (Skirmish queues REPLACEALL to the briefing when the equip screen pops) is
  carried out instead of dropped. Fixes OK on the skirmish equip screen never starting the battle.
- **Spec file:** doc/stage-commands-spec.md
- **Test:** tests/test_og_stage_commands.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** upstream has the same copy-then-clear loop (from its commit 240bb71f); the
  fork's `framework.cpp` differs elsewhere, so apply the hunk by hand.
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/equipment-zero-clips: Extractor: an equipment cell with no clips gives none

- **Fork commits:** 1c4397e5 Extractor: an equipment cell with no clips gives none
- **Scope:** `extract_agent_equipment.cpp` takes the clip count as it is instead of
  `std::max(count, 1)` (two places, alien and human tables); the one human cell with a count of 0
  (tier 4, row 10) then gives the gun alone, as in the original.
- **Spec file:** doc/equipment-zero-clips-spec.md, from doc/extracted-data-spec.md section 4
- **Test:** the zero-count check in tests/test_og_equipment_sets.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** upstream has the same `std::max` lines, but its extractor still drops the
  empty rows, so the test's row index needs fix/equipment-set-empty-rows (or check the cell by
  weapon and clip instead).
- **Depends on:** fix/equipment-set-empty-rows (for the test only).
- **Status:** candidate, not opened.

### fix/vehicle-hit-side: Vehicles: the armour side comes from the hit voxel

- **Fork commits:** adc54cbb Vehicles: the armour side comes from the hit voxel
- **Scope:** new `Vehicle::hitSide(point)`: the hit voxel's direction from the model's centre in
  eighths less the facing, halved to front / right / rear / left; top or bottom when the hit is
  on the model's top or bottom layer and the voxel one step further out is part of the model.
  `Vehicle::handleCollision` uses it in place of the projectile-direction sum, which gave the
  left armour for a shot from the north-east on the front of a craft facing north.
- **Spec file:** doc/vehicle-hit-side-spec.md, from doc/extracted-data-spec.md section 8
- **Test:** tests/test_og_vehicle_hit_side.cpp (upstream: add to TEST_LIST or a test_serialize-style block
  until ci/auto-register-tests merges)
- **Upstream code:** upstream has the same direction code in `handleCollision`; the file
  differs a lot elsewhere (stasis, damage), so apply by hand.
- **Depends on:** fix/vehicle-armour-sides, for the armour values the sides map to.
- **Status:** candidate, not opened.

### pr/og-ai-spare-clip: Battle AI: a spare clip that adds nothing is no item option

- **Fork commits:** a8ce0eee Battle AI: a spare clip that adds nothing is no item option
- **Scope:** fork only as it stands: `BattleAIOriginal::valueItem` counts a carried clip only
  when a gun in a hand takes it and holds other ammo or fewer rounds; new
  `valueCarriedItem` for the test; tests/test_battle_ai.cpp no longer removes the Anthropods'
  spare clips (it now gives each a full one for a full gun).
- **Spec file:** doc/battle-ai-spec.md section 8 (an original bug, not copied).
- **Test:** tests/test_og_ai_spare_clip.cpp, and the cloaking field check in
  tests/test_battle_ai.cpp.
- **Upstream code:** differs: upstream has no `BattleAIOriginal`.
- **Depends on:** the fork's battle AI (upstream PR #1740).
- **Status:** candidate, not opened.

## Ufopaedia and agent screens

<!-- lane: ufopaedia. Entries below this line. -->

### pr/og-ufopaedia-order: Ufopaedia: sections and entries in the original's order

- **Fork commits:** c632d245
- **Scope:** `UfopaediaCategory::getSectionOrder` (fixed list of the nine sections); next/previous section in `ufopaediacategoryview.cpp` use it; `data/common_patch/gamestate/ufopaedia.xml` entry lists reordered by the original's data index.
- **Spec file:** doc/ufopaedia-spec.md, sections 1-2 (from the fork's doc/ufopaedia-spec.md)
- **Test:** tests/test_og_ufopaedia.cpp, only checkSections, checkEntries (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/bio-transport-page: Ufopaedia: Bio-Transport Module page open from the start

- **Fork commits:** 6289a3a0
- **Scope:** Remove the research dependency of `PAEDIAENTRY_BIO_TRANSPORT_MODULE` in `data/common_patch/gamestate/ufopaedia_entries.xml`.
- **Spec file:** doc/ufopaedia-spec.md, section 4
- **Test:** tests/test_og_ufopaedia.cpp, only checkBioTransport (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (the fork's file differs from upstream only in an unrelated title)
- **Depends on:** none
- **Status:** candidate, not opened.

### pr/og-ufopaedia-infiltration: Ufopaedia: alien infiltration potential on building pages

- **Fork commits:** 59193bbb
- **Scope:** `UfopaediaEntry::getBuildingFunction` and `getInfiltrationPotential`; the building page shows "Alien infiltration potential: " and Very low .. Very high.
- **Spec file:** doc/ufopaedia-spec.md, section 3.5
- **Test:** tests/test_og_ufopaedia.cpp, only checkBuildings (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's
- **Depends on:** none (context conflicts only with pr/og-ufopaedia-order in ufopaedia.h/.cpp)
- **Status:** candidate, not opened.

### pr/og-ufopaedia-armour: Ufopaedia: armour pages show the set's weight and protection

- **Fork commits:** 47de4f37
- **Scope:** `UfopaediaEntry::getArmourSet`; armour pages show the set's total weight, a Protection line and each piece's armour; equipment pages drop the Storage line.
- **Spec file:** doc/ufopaedia-spec.md, section 3.3
- **Test:** tests/test_og_ufopaedia.cpp, only checkArmour (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's
- **Depends on:** none (context conflicts only with the two candidates above)
- **Status:** candidate, not opened.

### pr/og-ufopaedia-vequipment: Ufopaedia: vehicle equipment lines as in the original

- **Fork commits:** 75cf2d45
- **Scope:** Centred Cloaks Craft / Teleports / Dimension shifts lines, "Aliens Held", no Storage line; `data_id` for the Dimension Shifter entry.
- **Spec file:** doc/ufopaedia-spec.md, section 3.2
- **Test:** tests/test_og_ufopaedia.cpp, only checkVehicleEquipment (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's
- **Depends on:** none
- **Status:** candidate, not opened.

### pr/og-ufopaedia-layout: Ufopaedia: stat lines at the original's height

- **Fork commits:** e91c9ba9
- **Scope:** First stat line at y 72 (vehicles) or 80 (facilities, equipment), values ending at x 600 (`data/forms/ufopaedia.form`), text one empty line below.
- **Spec file:** doc/ufopaedia-spec.md, section 3 (table)
- **Test:** none: layout only, checked with screenshots
- **Upstream code:** same as the fork's
- **Depends on:** none
- **Status:** candidate, not opened.

### pr/og-service-improvement: Service record: Improvement percentage

- **Fork commits:** a84d07ab
- **Scope:** `Agent::getImprovement`; `AgentSheet::displayHistory` shows Days service / Missions / Kills / Improvement and centres the medals (`data/forms/sheet_agent_history.form`).
- **Spec file:** doc/agent-screens-spec.md, section 1
- **Test:** tests/test_og_ufopaedia.cpp, only checkImprovement (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's (agent.h/.cpp differ from upstream elsewhere; the added function is self-contained)
- **Depends on:** none
- **Status:** candidate, not opened.

### fix/overloaded-agents-move: Battle: overloaded agents can still move

- **Fork commits:** c2cdb83e (code and test only)
- **Scope:** Drop the `overEncumbred` check from `BattleUnit::canMove`.
- **Spec file:** doc/agent-screens-spec.md, section 2
- **Test:** tests/test_og_encumbrance.cpp (upstream: add to TEST_LIST or a test_serialize-style block until ci/auto-register-tests merges)
- **Upstream code:** same as the fork's
- **Depends on:** none
- **Status:** candidate, not opened.

### pr/og-assign-colours: Assign screen: show selection by name colour, not boxes

- **Fork commits:** 046d3d71
- **Scope:** `AgentAssignment` draws agent and craft names in the original's selected / not
  selected colours and base and building names in its header colour (copies of the font palette),
  and no longer draws boxes; `Label::setPalette` added. Closes upstream issue #1201.
- **Spec file:** doc/agent-screens-spec.md, section 5
- **Test:** none: drawing only, checked with screenshots
- **Upstream code:** same as the fork's
- **Depends on:** none
- **Status:** candidate, not opened.

### pr/og-equipment-panel: Equipment screen: the original's item panel and armour slots

- **Fork commits:** fb1e8e68
- **Scope:** `AEquipmentSheet` shows the original's lines (no Storage, type armour, fire rate
  1000 / reload, range / 16, rounds left, clip lines, researched clips, turn rate); the FULL
  layout's armour slots take the original's rectangles. Could be split into the panel and the
  slots.
- **Spec file:** doc/agent-screens-spec.md, section 6
- **Test:** tests/test_og_agent_slots.cpp (upstream: add to TEST_LIST or a test_serialize-style
  block until ci/auto-register-tests merges); the panel is checked with screenshots
- **Upstream code:** same for the sheet; upstream's `extract_agent_types.cpp` differs elsewhere
  but has the same slot code
- **Depends on:** none
- **Status:** candidate, not opened.

## Explosions, fire, smoke and gas

<!-- lane: hazards. Entries below this line. -->

### pr/og-item-fire-resist: Extract the item fire resistance

- **Fork commits:** 9813cd27 (fields), a8e3f365 (its use: items lying in fire)
- **Scope:** the extractor's `AgentEquipmentData::unknown01` (item field +0x0E) is renamed
  `fire_resist` and stored as `AEquipmentType::fire_resist`, with its serializer entry.
- **Spec file:** none of its own; section 5 of `doc/explosions-and-hazards-spec.md` explains the
  field.
- **Test:** `tests/test_og_hazards.cpp` `checkItemsInFire` reads the values (Megapol armour 0,
  Marsec 50, X-COM 100, disruptor shield 200); upstream: a small `test_og_item_fire_resist.cpp`
  with just those checks, in `TEST_LIST` until ci/auto-register-tests merges.
- **Upstream code:** the same; upstream's `aequipmenttype.h` lacks the fork's `bioOffspring`
  member, which does not touch these lines.
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-map-part-damage: Damage map parts by the original's constitution rule

- **Fork commits:** a8e3f365 (`BattleMapPart::applyDamageDirect` and its use in `applyDamage`)
- **Scope:** a part of constitution 255 is never damaged; damage at or above the constitution
  breaks it (OpenApoc needed more than); what is left over breaks the damaged part in the same hit.
- **Spec file:** `doc/map-part-damage-spec.md`, from section 6.1 of
  `doc/explosions-and-hazards-spec.md`.
- **Test:** the `applyDamageDirect` checks of `checkTerrainDamage` in
  `tests/test_og_explosions.cpp`, moved to `test_og_map_part_damage.cpp` (same small fixed map).
- **Upstream code:** the same, without the fork's `mapPartsDamaged` counter in `die()`.
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-explosions-and-hazards: Explosions, fire, smoke and gas as in the original

- **Fork commits:** a8e3f365, 59b8a1fe (test)
- **Scope:** replaces the flood-fill `BattleExplosion` with the original's ray grid, delay,
  thresholds and effects by kind; replaces the lifetime-based `BattleHazard` with the original's
  hazard byte map (fire ageing, fire and gas spread, crash-site smoke, sight costs); unit effects
  (burning counter, smoke, both gases, fire tiles, turn-based applications on time unit spending);
  items in fire; the tile hazard cleared when its last ground and feature go. Old saves are
  converted (`Battle::hazardModel`).
- **Spec file:** `doc/explosions-and-hazards-spec.md` as it is (sections 1-5, 6.2, 7-9).
- **Test:** `tests/test_og_explosions.cpp` and `tests/test_og_hazards.cpp` (minus the parts moved
  to the other candidates); upstream: both in `TEST_LIST` until ci/auto-register-tests merges.
- **Upstream code:** `battleexplosion.*`, `battlehazard.*` and the tile objects are the same as the
  fork's before this change, so they apply as they are. `battle.cpp`, `battleunit.cpp` and
  `battlemap.cpp` differ a lot from upstream: the hunks (initBattle, update, updateTBEnd, endTurn,
  addExplosion; applyDamage, spendTU, the hazard functions; the crash-site AutoConvert) must be
  re-applied by hand. Upstream's `applyDamage` has no battle AI `unitHit` call.
- **Depends on:** pr/og-item-fire-resist, pr/og-map-part-damage.
- **Status:** candidate, not opened.

### pr/og-falling-debris: Falling debris damage as in the original

- **Fork commits:** a8e3f365 (`BattleMapPart::getDebrisDamage`, landing in `updateFalling`)
- **Scope:** debris hits units for fall speed x weight x 4 x 80..120% (OpenApoc: a flat 50),
  damages the ground and feature it lands on, and leaves smoke of 5 x weight + 0..10 unless it
  explodes.
- **Spec file:** `doc/falling-debris-spec.md`, from section 6.3 of
  `doc/explosions-and-hazards-spec.md`.
- **Test:** `checkDebris` in `tests/test_og_hazards.cpp`, moved to `test_og_falling_debris.cpp`.
- **Upstream code:** the same; without the hazard candidate the landing smoke would use
  upstream's `placeHazard` instead of `BattleHazardMap::addSmoke`.
- **Depends on:** pr/og-map-part-damage; pr/og-explosions-and-hazards for the smoke rule.
- **Status:** candidate, not opened. Fork commit 64b80f91 adds the original's fall law and speed
  unit to it (see pr/og-falling-law below; they can go up together).

### pr/og-destroyed-items: Destroyed items go off as in the original

- **Fork commits:** 94f27074
- **Scope:** an item destroyed by a blast, fire, the entropy enzyme or a used-up shield follows the
  original's item removal: grenades and mines go off one time in three at full and one time in
  three with doubled falloff; each round of a gun or clip fires a stray shot (no firer) one time
  in nine; six items have a blast of their own, extracted from item fields +0x0F / +0x10
  (`destroyed_blast_power`, `destroyed_blast_depletion`). This is what `PayloadExplosion` turns
  on. Projectiles with no firer are made safe (`Projectile` constructor, `handleProjectileHit`,
  the interrupt chance).
- **Spec file:** `doc/destroyed-items-spec.md`, from section 5.1 and bug 7.10 of
  `doc/explosions-and-hazards-spec.md`; the PayloadExplosion entry of `doc/openapoc-extras.md`.
- **Test:** `checkDestroyedItems` in `tests/test_og_hazards.cpp`, moved to
  `test_og_destroyed_items.cpp`.
- **Upstream code:** `AEquipment::explode` and `BattleItem::applyDamage` are the same as the fork's
  before this change; the callers in `battleexplosion.cpp` and `battlehazard.cpp` only exist with
  pr/og-explosions-and-hazards (upstream: the item loops of `BattleExplosion::damage` and
  `BattleHazard::applyEffect`). The enzyme and shield hunks of `battleunit.cpp` apply by hand.
- **Depends on:** pr/og-item-fire-resist (same extractor struct); none for the rule itself.
- **Status:** candidate, not opened.

### pr/og-instant-explosion-default: InstantExplosionDamage off by default

- **Fork commits:** f0e86388
- **Scope:** the option's default goes from on to off; with the original's blast model it only
  skips the original's delay of (P / D) / 2 x 2 + 11 ticks.
- **Spec file:** none; the InstantExplosionDamage entry of `doc/openapoc-extras.md`.
- **Test:** the option line of `tests/test_og_option_defaults.cpp`.
- **Upstream code:** one line in `framework/options.cpp`. Without
  pr/og-explosions-and-hazards the option still chooses between OpenApoc's two growing blasts, so
  upstream should only take it after that candidate.
- **Depends on:** pr/og-explosions-and-hazards.
- **Status:** candidate, not opened.

### pr/og-hazard-flicker: Hazard pictures flicker in turn-based play

- **Fork commits:** e6fbd140
- **Scope:** in turn-based play a hazard frame above 0 is drawn one lower half of the time, a new
  choice per tile every 72 original ticks (display only, no save change).
- **Spec file:** section 3.7 and bug 7.11 of `doc/explosions-and-hazards-spec.md`.
- **Test:** `checkFlicker` in `tests/test_og_hazards.cpp`.
- **Upstream code:** upstream's `BattleHazard::getFrame` picks frames by lifetime; the flicker
  would go into it the same way, keyed on `Battle::mode`.
- **Depends on:** pr/og-explosions-and-hazards (the frame rule it modifies).
- **Status:** candidate, not opened.

### pr/og-popper-trail: The popper's smoke trail

- **Fork commits:** adbd2c08
- **Scope:** a popper leaves 3 x its speed (speed stat / 8 rounded, 5..14; a half walking, a
  third prone) + random(10) smoke per tile, only while the player sees it; on the tile left in
  real time and on the tile entered in turn-based play.
- **Spec file:** section 3.8 and questions 8.7 / 8.8 of `doc/explosions-and-hazards-spec.md`.
- **Test:** the trail checks at the end of `checkUnits` in `tests/test_og_hazards.cpp`.
- **Upstream code:** `BattleUnit::setPosition`'s hazard spread is the same as the fork's before;
  upstream places a `BattleHazard` with a TTL there instead of `BattleHazardMap::addSmoke`.
- **Depends on:** pr/og-explosions-and-hazards (smoke rule).
- **Status:** candidate, not opened.

### pr/og-body-part-order: Body part numbers and natural armour order

- **Fork commits:** 7404e4ea
- **Scope:** the extractor reads agent type natural armour in the original's order (legs, body,
  left arm, right arm, head, sixth), which swaps the head and legs values and the arms for aliens;
  hazards and blasts pick random parts in that numbering; debris hits the body, or the head of a
  prone unit.
- **Spec file:** section 4.4 of `doc/explosions-and-hazards-spec.md`; also answers
  `doc/damage-spec.md` question 2.
- **Test:** `checkBodyParts` in `tests/test_og_hazards.cpp`, moved to `test_og_body_parts.cpp`.
- **Upstream code:** the extractor lines are the same as the fork's before; the debris line is
  upstream's flat-50 hit on the helmet (part of pr/og-falling-debris).
- **Depends on:** none for the armour order; pr/og-falling-debris for the debris part.
- **Status:** candidate, not opened.

### pr/og-falling-law: Falling parts fall and hit as in the original

- **Fork commits:** 64b80f91
- **Scope:** falling map parts accelerate by the original's 248 / 2048 voxels per tick per tick
  (OpenApoc's fell 22% faster); the debris damage speed is round(0.242 x the ticks fallen).
- **Spec file:** section 6.3 of `doc/explosions-and-hazards-spec.md`.
- **Test:** `checkDebris` in `tests/test_og_hazards.cpp`.
- **Upstream code:** `BattleMapPart::updateFalling` is the same; the debris speed needs
  pr/og-falling-debris.
- **Depends on:** pr/og-falling-debris.
- **Status:** candidate, not opened.

### pr/og-burning-picture: The burning picture on units

- **Fork commits:** 405ccea6
- **Scope:** a burning unit shows frame 3 - burning / 25 (0..3) of the burning picture; OpenApoc
  drew 4 x burning / 256.
- **Spec file:** section 4.2 of `doc/explosions-and-hazards-spec.md`.
- **Test:** the burning frame checks in `checkUnits` of `tests/test_og_hazards.cpp`.
- **Upstream code:** `TileObjectBattleUnit::draw` is the same, but upstream draws by
  `fireDebuffTicksRemaining`, a time counter, not the original's burning value, so this needs
  pr/og-explosions-and-hazards.
- **Depends on:** pr/og-explosions-and-hazards.
- **Status:** candidate, not opened.

## Option defaults and extras

<!-- lane: options. Entries below this line. -->

### pr/og-raid-attitude: Raiding a building makes its owner hostile, as in the original

- **Fork commits:** b266b9d2 Raids drop the owner's attitude to -60, as in the original
- **Scope:** when X-COM starts a raid, the owner's attitude to X-COM drops to -60 if it was
  higher, without ripple, and X-COM's own row follows; the `RaidHostileAction` mod (-100) is
  unchanged.
- **Spec file:** doc/raid-attitude-spec.md, from organisations-spec.md section 4, paragraph "X-COM's
  raid (settled 2026-12-24)".
- **Test:** tests/test_og_raid_attitude.cpp (upstream: a test_serialize-style block until
  ci/auto-register-tests merges)
- **Upstream code:** differs: upstream has no `Organisation::mirrorPlayerRelations`; it mirrors X-COM's
  row inside `adjustRelationTo`. Write `raidedByPlayer` to set the owner's relation and copy it into
  X-COM's row directly. `buildingscreen.cpp`'s raid block is the same.
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/og-vanilla-defaults: Default the rule-changing options to the original's behaviour

- **Fork commits:** b0a1cd0e Options: rule-changing options default to the original
- **Scope:** `framework/options.cpp` only: 22 `OpenApoc.NewFeature` defaults from on to off
  (everything the fork changed except the fork-only `ATVUFOMission`), and the comment above them.
- **Spec file:** doc/openapoc-extras.md as is (one entry per option: what it does, what the
  original does, the question to ask); drop the city-extras section, which is fork work.
- **Test:** tests/test_og_option_defaults.cpp without the `ATVUFOMission` line and the reset part
  (upstream: add to `TEST_LIST`; it needs no game state).
- **Upstream code:** the same defaults as the fork had. Likely debated: upstream may prefer its
  own defaults. Fallback: offer the same values as a "vanilla" preset button in More Options (where
  upstream still has the "TODO: Implement vanilla mode" list), built on pr/options-reset-defaults.
- **Depends on:** none.
- **Status:** candidate, not opened.

### pr/options-reset-defaults: More Options "Reset to defaults" button

- **Fork commits:** 48d2c54a More Options: reset to defaults
- **Scope:** `ConfigFile::resetToDefault(key)`; a "Reset to defaults" button in More Options that
  resets every option on the screen except the mouse grab; removes the unused vanilla-mode list and
  the commented-out toggle in `moreoptions.form`.
- **Spec file:** none; the description explains that options shown in More Options are written to
  the settings file when it closes, so default changes never reach existing players without it.
- **Test:** the reset part of tests/test_og_option_defaults.cpp as its own test_config_reset.cpp
  (add to `TEST_LIST`).
- **Upstream code:** differs in `framework/configfile.cpp`: upstream still parses with
  boost::program_options; `resetToDefault` must read the default from the option description
  (`po::option_description::semantic()->apply_default`) or keep its own map of defaults filled in
  `addOptionTyped`. `moreoptions.cpp` and the form are the same.
- **Depends on:** none.
- **Status:** candidate, not opened.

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
  rank, `BattleUnit::getValue()`) instead of adding 1; `BattleUnit::recordKill` passes it.
- **Spec file:** doc/commendations-spec.md, from doc/screens-and-periodic-steps-spec.md section 5
  (the +0x2C and victim's value bullets).
- **Test:** tests/test_og_commendations.cpp (upstream: add to a test_serialize-style block until
  ci/auto-register-tests merges).
- **Upstream code:** same as the fork's (`victoryPoints` and medals are upstream, 3177db69).
  `getValue()` comes from the battle end lane's unit value candidate; without it, add the one-line
  value function with this change.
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
  body damage. Destroyed pieces go through `AEquipment::destroyedByDamage` (pr/og-destroyed-items).
- **Spec file:** doc/entropy-spec.md.
- **Test:** tests/test_og_entropy.cpp.
- **Upstream code:** same as the fork's. Uses `getShieldPoints` / `drainShields` from
  pr/og-disruptor-shield and `TICKS_SIMULATED_PER_TB_ROUND` from pr/og-bleeding.
- **Depends on:** pr/og-disruptor-shield, pr/og-bleeding, pr/og-destroyed-items.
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

### pr/og-entropy-gas: Entropy gas only on the Entropy steps

- **Fork commits:** "Entropy gas comes from the Entropy steps only"
- **Scope:** `BattleUnit::setPosition` no longer calls `spawnEnzymeSmoke` when an infected unit
  moves; the call in `applyEnzymeEffect` stays.
- **Spec file:** doc/entropy-spec.md section 2.
- **Test:** `checkGas` in tests/test_og_entropy.cpp.
- **Upstream code:** same as the fork's.
- **Depends on:** pr/og-entropy (same test file).
- **Status:** candidate, not opened.

### pr/og-morale-states: Low morale states act as in the original

- **Fork commits:** "Low morale states act as in the original"
- **Scope:** `BattleUnit::setMoraleState` (substitutions, saved settings, messages),
  `applyMoraleState` (settings and real-time actions at each check), `getPanicRunDestination`,
  `getBerserkTarget`, `getLowMoraleTarget`, `actLowMoraleTurnBased`; `endLowMorale` restores the
  settings and resumes a frozen unit's move; `UnitAILowMorale` rewritten (shooting between checks,
  the turn-based action); new saved members in `gamestate_serialize.xml`.
- **Spec file:** doc/morale-spec.md section 4.
- **Test:** tests/test_og_morale_states.cpp.
- **Upstream code:** differs: upstream's `checkMorale`/`startLowMorale` are the old ones; this
  needs pr/og-morale-check first.
- **Depends on:** pr/og-morale-check.
- **Status:** candidate, not opened.

### pr/og-player-popper: A Popper set off by the player has no death morale

- **Fork commits:** "A Popper under the player's control follows the original"
- **Scope:** `BattleUnit::useItem` for the Popper's bomb calls `die(state, nullptr, true, false)`.
- **Spec file:** doc/alien-specials-spec.md section 3.
- **Test:** `checkPlayerPopper` in tests/test_og_alien_specials.cpp (its first half needs the
  fork's original battle AI; upstream keeps only the hand use).
- **Upstream code:** `die` has no `deathMorale` parameter upstream; it comes with
  pr/og-popper-blast.
- **Depends on:** pr/og-popper-blast for the parameter.
- **Status:** candidate, not opened.

### pr/og-proximity-fuse-tb: Proximity fuses run in game ticks in both modes

- **Fork commits:** "Proximity fuses run in game ticks in turn-based play too"
- **Scope:** `BattleItem::proximityFuseTicks`, counted down in `BattleItem::update` in both modes;
  `triggerProximity` sets it instead of a Timed trigger.
- **Spec file:** doc/alien-specials-spec.md section 4.
- **Test:** `checkProximity` in tests/test_og_alien_specials.cpp.
- **Upstream code:** same as the fork's after pr/og-proximity-fuse.
- **Depends on:** pr/og-proximity-fuse.
- **Status:** candidate, not opened.

### pr/og-boomeroid-chase: A Boomeroid chases the nearest unit that moved

- **Fork commits:** "A Boomeroid chases the nearest unit that moved"
- **Scope:** `BattleItem::boomeroidTarget` / `boomeroidDistance` (original map distance, start
  30); `triggerProximity` remembers the nearer unit; `BattleItem::update` hops and resets;
  `BOOMEROID_RANGE` removed.
- **Spec file:** doc/alien-specials-spec.md section 4.
- **Test:** `checkBoomeroid` in tests/test_og_alien_specials.cpp.
- **Upstream code:** same as the fork's after pr/og-proximity-fuse.
- **Depends on:** pr/og-proximity-fuse; the distance helper comes with pr/og-morale-states (or
  move it with this change).
- **Status:** candidate, not opened.

### pr/og-psi-links-tb: Turn-based psionic links step between rounds

- **Fork commits:** "Turn-based psionic links step between rounds"
- **Scope:** `applyPsiAttack` no longer repeats in turn-based play (8 a step in both modes);
  `startAttackPsi` keeps the link; `updatePsi` steps with `TICKS_SIMULATED_PER_TB_ROUND` from
  `updateTB`.
- **Spec file:** doc/morale-spec.md section 5.
- **Test:** `checkTurnBased` in tests/test_og_psi_panic.cpp.
- **Upstream code:** same as the fork's; upstream lacks `TICKS_SIMULATED_PER_TB_ROUND`
  (pr/og-bleeding adds it).
- **Depends on:** pr/og-psi-link-rate, pr/og-bleeding.
- **Status:** candidate, not opened.

### pr/og-morale-recovery-uncapped: Back to normal adds 20 morale with no cap

- **Fork commits:** "Back to normal adds 20 morale with no cap, as in the original"
- **Scope:** `BattleUnit::endLowMorale` adds 20 to morale directly instead of `gainMorale`.
- **Spec file:** doc/morale-spec.md section 4.5 ("Morale limits").
- **Test:** `checkPanic` in tests/test_og_morale_states.cpp.
- **Upstream code:** upstream's `endLowMorale` has no +20 at all; this rides on
  pr/og-morale-check.
- **Depends on:** pr/og-morale-check, pr/og-morale-states.
- **Status:** candidate, not opened.

## Upstream PR #1812 (Jarskih, turn-based rules) compared with the fork

Opened upstream 2026-12-24 by another author. It covers ground the fork's units and morale lanes
already changed, so **no rival candidate** is opened for those rules. What #1812 changes and where
the fork stands (the PR's addresses are the v1.0 disc `TACP.EXE`; the fork's specs use GOG):

| #1812 rule | Fork |
|---|---|
| Sides not to move start the battle with a quarter of their TUs | **Taken** (was missing): `Battle::initBattle`; checked in both builds (v1.0 `0xB8C50`, GOG `0xB6E50`); battle-rules-spec.md 3.6 |
| A unit that is shot at reacts to the shooter | **Taken, the original's way**: the unit fired at gets its chance when the shot is fired (`giveInterruptChanceToUnits` target), not when it is hit; battle-behaviour-spec.md 1 |
| `Options.Misc.AutoExecute` runs remaining orders at end of turn | **Taken** (the fork stored the option but never read it) |
| A click on the map takes back control during end of turn | Not taken: not traced in the original (the PR says so too) |
| Costs a share of full TUs, at least 1; stance 10% a step; fire cost F x 1/2/4 quarter percent | Already in the fork (battle-rules-spec.md 3.2, 3.3) |
| Turn-based morale check (30, roll 0-40, +10 calm, +20 broken), kind of panic | Already in the fork (morale-spec.md 3, 4) |
| Stamina back in proportion to the TUs left | Already in the fork (`getTurnStaminaRecovery`) |
| Wounds bleed 4 times a round | Already in the fork (`TICKS_SIMULATED_PER_TB_ROUND`, wounds-spec.md 1) |
| Psi: 22 upkeeps at once, panic -4 morale a step, controlled victim's TUs in proportion | **Different in the fork**: the GOG build runs 400 ticks of link steps between rounds (about 21), panic -8 a step, and a side change halves the TUs (morale-spec.md 5, 6) |
| Medikit +5 health per wound, capped, in turn-based play | **Different in the fork**: GOG's turn-based medikit gives no health (wounds-spec.md 3). The PR's address `0xA5498` (v1.0) is the real-time healing routine, where the fork already caps +5 |
| `enemiesThatSeenUsBefore` fix, 1/8 cry chance | Not applicable: the fork's battle AI and cries were rewritten (battle-ai-spec.md, music-spec.md) |

Fork commit: "Turn-based battle start, shot reactions and auto-execute as in the original".
Test: tests/test_og_tb_start.cpp. If comments are left on #1812, the psi and medikit rows are the
points to raise (ask the user first).

## Crashes and hangs found by the end-to-end runs (2026-12-25)

From [end-to-end-gaps.md](end-to-end-gaps.md). Each is in code the fork shares with upstream,
so each is a candidate on its own; none depends on another.

### pr/support-relink-loop: Re-linking map part supports always ends

- **Fork commits:** "Fix a battle hang, gate order crashes, an off-road route crash and a lost battle result"
- **Scope:** `SupportedMapPart::attemptReLinkSupports` stops when the set repeats one of the last
  two passes, 1000 passes at most.
- **Test:** tests/test_og_support_relink.cpp (stand-in parts, no game data needed).
- **Upstream code:** same loop.
- **Status:** candidate, not opened.

### pr/gate-craft-orders: Orders to a craft inside a dimension gate wait until it comes out

- **Fork commits:** as above.
- **Scope:** `Vehicle::clearMissions` keeps `ArriveFromDimensionGate`, `addMission` queues behind
  it as behind a landing or take-off; the arrival skips its default flight when an order waits.
- **Test:** tests/test_og_gate_orders.cpp (`checkOrder`).
- **Upstream code:** same; the fork's arrival also sends craft to the raid target
  (city-rules-spec.md 11), so the hunk there differs.
- **Status:** candidate, not opened.

### pr/offroad-route: No road route from or to a tile off the road network

- **Fork commits:** as above.
- **Scope:** `City::findShortestPath` returns the origin when either road segment ID is negative.
- **Test:** tests/test_og_gate_orders.cpp (`checkOffRoad`).
- **Upstream code:** same.
- **Status:** candidate, not opened.

### pr/battle-result-midnight: A battle that crosses midnight keeps its result

- **Fork commits:** as above.
- **Scope:** `CityView::update` compares with the battle's first day after a battle and does not
  switch city in that frame (`dayEndedAfterBattle` carries a real midnight to the next frame).
- **Test:** none (needs the city screen).
- **Upstream code:** upstream switches only on a day change, same comparison.
- **Status:** candidate, not opened.

### pr/unit-outside-map: A unit outside the map does not stop the battle

- **Fork commits:** as above.
- **Scope:** `BattleUnit::refreshUnitVision` skips a unit outside the map with an error that names
  it; `Battle::getLosBlockID` clamps and logs.
- **Test:** none (the cause was not reproduced).
- **Upstream code:** same.
- **Status:** candidate, not opened.

### pr/city-last-base-lost: The city survives losing its last base until the game ends

Found by the renderer soak runs (sdl-gpu-renderer-plan.md, phase 4).

- **Fork commits:** "Phase 4 checks: soak and timing runs, and two crashes they found"
- **Scope:** `Base::die` clears `current_base` when the last base goes and queues `GameLost`, but
  the same `CityView::update` then calls `refreshBaseView`, which reads `current_base->name` and
  crashes before the event is handled. `refreshBaseView` (and the base name in `resume`) skip
  the base panel when no base is left.
- **Test:** the fork's `city_base_lost` scene in tests/test_render_scenes.cpp (a new game loses
  its base, then the city updates); upstream has no scene suite, so a headless test would need
  a `CityView`, which needs the UI data.
- **Upstream code:** same `refreshBaseView` and `resume`; upstream's `Base::die` clears
  `current_base` the same way.
- **Status:** candidate, not opened.

### pr/headless-cursor: Headless runs don't call the missing cursor

- **Fork commits:** as above.
- **Scope:** `Framework::processEvents` calls `cursor->eventOccured` for every event; headless
  runs have no cursor, so tests that queue game events call through a null pointer
  (UndefinedBehaviorSanitizer reports it in `test_og_ufo_intercept`).
- **Test:** an UndefinedBehaviorSanitizer build of the tests.
- **Upstream code:** same line.
- **Status:** candidate, not opened.

## Renderers (2026-12-26)

From [sdl-gpu-renderer-plan.md](sdl-gpu-renderer-plan.md). Order matters: each builds on the one
before.

### render/gpu-test-suites: Renderer conformance and scene suites, and a GPU CI job

- **Fork commits:** 4aed6b83, e204d052 (and the read-back fixes in both GL renderers there).
- **Scope:** `test_render_conformance`, `test_render_scenes`, `test_render_compare`, the known
  differences list, `Framework.FrameTimeLog`, and `.github/workflows/gpu.yml` (Mesa under Xvfb).
- **Test:** the suites themselves.
- **Upstream code:** same renderers; upstream lacks the fork's scenes that depend on fork
  rules only through the game screens they build.
- **Status:** candidate, not opened.

### render/renderer-seam: Renderer factories get the window; renderers present

- **Fork commits:** 6df1723e, c7a01221 (the swap interval set once the context is current).
- **Scope:** `RendererFactory::needsGLContext()` / `create(SDL_Window *)`, `Renderer::present()`,
  and the display falling back across window kinds. No visible change.
- **Status:** candidate, not opened.

### render/sdl-gpu: The SDL_GPU renderer, made the default

- **Fork commits:** 942623d6, a6ee97c2 (sheet page reuse, soak and timing tools), the default
  switch commit.
- **Scope:** `framework/render/sdlgpu/` (renderer, shaders, compiled headers),
  `tools/shaders/compile_shaders.sh`, doc/renderers.md, the default list
  `SDL_GPU:GLES_3_0:GL_2_0`.
- **Test:** the GPU suites with `SDL_GPU` in the renderer list.
- **Depends on:** the two candidates above. Upstream's GLES renderer has the same sprite sheet
  page growth across battles that `SDL_GPU` fixed; that could be its own small PR.
- **Status:** candidate, not opened.

### render/present-scaling: Scale filters, integer scaling and HiDPI for SDL_GPU

- **Scope:** `Renderer::presentScaled` and `presentArea`, the SDL_GPU present pass (filter
  uniform, viewport, black bars), `Framework.Screen.ScaleFilter` / `IntegerScale` / `HighDPI`, the
  mouse following the shown frame. All off by default.
- **Test:** test_present_area; the GPU scene suite (scaled scenes).
- **Depends on:** render/sdl-gpu.
- **Status:** candidate, not opened.

### render/present-options-ui: Scanlines and the display options in the game

- **Scope:** the `scanlines` filter (OpenApoc's own shader), `Framework::applyPresentOptions`,
  three controls on the More Options screen, the `more_options` render scene.
- **Depends on:** render/present-scaling.
- **Status:** candidate, not opened.

### render/gl20-line-centres: GL_2_0 draws lines through pixel centres

- **Scope:** one line in `ogl_2_0_renderer.cpp` (`drawLine` adds 0.5, as GLES_3_0 does); three
  conformance and one scene entry leave `tests/render_known_differences.txt`.
- **Depends on:** render/gpu-test-suites for the test; the fix alone stands on its own.
- **Status:** candidate, not opened.

### render/crt-scale2x: two more present filters

- **Scope:** `crt` and `scale2x` modes in `present.frag` (and the compiled headers),
  `Renderer::PresentFilter::Crt`/`Scale2x`, the `Framework.Screen.ScaleFilter` values.
- **Depends on:** render/scale-filters.
- **Licence:** both shaders are the fork's own; Scale2x is written from the published rules.
- **Later change:** the CRT's aperture grille was dropped for a soft beam (horizontal spread,
  both nearest rows in linear light, darker edges); take the later version.
- **Status:** candidate, not opened.

### ui/more-options-pages: OpenApoc's settings in pages

- **Scope:** `forms/textradiobutton.{h,cpp}` (a radio button drawn as a menu text button,
  `<textradiobutton>` in form files), the rewritten `moreoptions.form`/`moreoptions.cpp` (tabs,
  list pages with headings and short names, a description line, per-page reset, frame
  interpolation and vsync on the Display page), the `more_options_*` render scenes; the Cheats
  screen in the same layout (`cheatoptions.form`/`cheatoptions.cpp`: headed sections, a
  description line, a reset for its settings; scene `cheat_options`).
- **Depends on:** the display options (render/live-display-size) and the option list as it is in
  the fork; upstream's list differs, so the page tables would need rebasing.
- **Status:** candidate, not opened.

### render/remove-opengl: SDL_GPU only

- **Scope:** removes `framework/render/gl20` and `gles30_v2`, the OpenGL window and context code
  in `framework.cpp`, OpenGL linking, the renderer comparison tests and
  `tests/render_known_differences.txt`; `stb_rect_pack.h` moves to `render/sdlgpu`.
- **Depends on:** render/sdl-gpu (the renderer itself). Upstream would likely want this much
  later, if at all, since it drops machines without Metal or Vulkan.
- **Status:** candidate, not opened.

### render/live-display-size: Resizable window, live full screen and scale, map zoom

- **Scope:** `Framework::updateDisplaySize`/`applyScreenMode`/`displayGeneration`, root forms
  re-aligning from their form files (`Control::followDisplaySize`), `TileView` zoom
  (`renderZoomed`, `viewPosition`), edge scrolling stopping when the mouse leaves, More Options
  full screen and scale, the `city_zoom` and `ground_arena_zoom` scenes.
- **Depends on:** render/present-scaling (needs a renderer that scales the frame itself).
- **Status:** candidate, not opened.

## Original rules and fixes from the end-to-end work (2026-12-25)

Implemented in five lanes, merged on fork master (merges `36d1f9cb`, `469ae9a7`, `f18b8697`,
`f57e0fb7`, `359b92d8`). Most depend on fork work that upstream does not have; each entry says
which.

### pr/og-known-bases: Bases known to the aliens and the attack-base wave

- **Fork commits:** `865631f1`, `85e0ad55`, the code-8 part of `4dbbcaf9`.
- **Scope:** `Base::knownToAliens` and `slot` (saved), `Base::startDefence` / `hasDefenders`,
  `Building::checkDestroyed`, the movement rolls, the code-8 target and arrival, removal of
  `micronoidRainChance`.
- **Spec:** [wave-targets-spec.md](wave-targets-spec.md) 2, S1.
- **Test:** tests/test_og_wave_targets.cpp (needs a TEST_LIST entry upstream).
- **Upstream code:** vehiclemission.cpp `InfiltrateSubvert`, building.cpp, base.cpp.
- **Depends on:** the fork's infiltration and deposit work (first-infestation plan 2.3),
  `pickInfiltrationTarget`.
- **Status:** candidate, not opened.

### pr/og-gate-attack-targets: Attack waves score a building per gate

- **Fork commits:** the gate part of `4dbbcaf9`.
- **Scope:** `GameState::scoreAlienAttackTarget` / `alienAttackTarget`, scored at wave choice
  before the gates move; the original's carry-over bug is not copied.
- **Spec:** [wave-targets-spec.md](wave-targets-spec.md) 3. **Test:** test_og_wave_targets
  (`checkGateTargets`).
- **Depends on:** pr/og-gate-placement and the all-out attack (#1810), for the invasion split.
- **Status:** candidate, not opened.

### pr/og-base-raid-queue: Organisation raids on a base start at the next minute

- **Fork commits:** `69021d78`.
- **Spec:** [organisations-spec.md](organisations-spec.md) 1.2. **Test:** test_og_wave_targets
  (`checkRaid`).
- **Depends on:** pr/og-known-bases (`startDefence`) and the fork's raid planner (`119bc98d`).
- **Status:** candidate, not opened.

### pr/og-fire-timer: Per-hand fire timers, "no shot" and the automatic target

- **Fork commits:** `6f6a3eb5`, `cd4f2c47`, `3044673a`, `a9985981`, the doc part of `387101b0`.
- **Scope:** fire timers on the unit (never restarted by a mode change), priming, the new-target
  delay, "no shot" as in the original, the fire mode radio group, the target choice fixes.
- **Spec:** [aim-and-cap-spec.md](aim-and-cap-spec.md) A, C. **Tests:** test_og_fire_timer,
  test_og_fire_rate.
- **Upstream code:** aequipment.*, battleunit.*, battleview.cpp, unitaidefault.cpp,
  gamestate_serialize.xml.
- **Depends on:** the fork's UnitAIBehavior, BattleAIOriginal and fire-rate fix.
- **Status:** candidate, not opened.

### pr/og-limb-cap-wounds: Limb cap, one wound per part, natural armour wear

- **Fork commits:** `79577b5d`, the doc part of `387101b0`.
- **Scope:** the max health / 3 limb cap, one wound per part, natural armour wear, the unit's own
  modifier after armour, falls on the body.
- **Spec:** [aim-and-cap-spec.md](aim-and-cap-spec.md) B, D, [damage-spec.md](damage-spec.md).
  **Test:** test_og_limb_cap.
- **Depends on:** the fork's armour wear fix (2026-12-03) and fall damage.
- **Status:** candidate, not opened.

### pr/ufo-doors-empty-open: An open door with no open part leaves an empty doorway (#1351)

- **Fork commits:** `06f7a86c`. **Spec:** [battle-maps-spec.md](battle-maps-spec.md) 8.
  **Test:** test_og_ufo_doors. **Upstream code:** battlemappart.*, tileobject_battlemappart.cpp,
  battlehazard.cpp. **Depends on:** nothing. **Status:** candidate, not opened.

### pr/lift-column: Lift steps follow the original's lift column rule (#1696, #1558)

- **Fork commits:** `bf55b0cb`. **Spec:** [battle-maps-spec.md](battle-maps-spec.md) 9.
  **Test:** test_og_lift_column. **Upstream code:** battleunitmission.cpp. **Depends on:**
  nothing; compare with upstream PR #1697. **Status:** candidate, not opened.

### pr/covered-landing-pad: Craft skip a landing pad with something built over it (#1800)

- **Fork commits:** `4172bc5f` (PR #1801's approach, its test extended).
  **Spec:** [city-rules-spec.md](city-rules-spec.md) 14. **Test:** test_og_covered_landing_pad.
  **Depends on:** nothing; overlaps upstream PR #1801. **Status:** candidate, not opened.

### pr/map-reveal: The original's map reveal (#1348, #356)

- **Fork commits:** `0ae4fd2f`. **Scope:** the block target tile in the extractor and state,
  `hitOnTileEntry`, the terrain pass, block reveal for seen units, the all-round look at the
  start. **Spec:** [battle-vision-spec.md](battle-vision-spec.md) 4. **Test:**
  test_og_map_reveal. **Depends on:** the fork's view cone and sight distance (battle-vision-spec
  1-2). **Status:** candidate, not opened.

### pr/unit-hit-shapes and pr/aim-eye-line-of-fire: Hit shapes, aim point, line of fire (#1713, #1403)

- **Fork commits:** `0a0305f1`, `3d0b30e5` (shapes from UNITLOFT); `99b48940`, `fa6b9ae8` (aim at
  the eye, the first thing met decides). **Spec:** [extracted-data-spec.md](extracted-data-spec.md)
  12, [battle-vision-spec.md](battle-vision-spec.md) 5. **Tests:** test_og_unit_shapes,
  test_og_aim_large_unit, test_og_aim_body_first. **Depends on:** the second needs the first and
  the fork's `getEyeHeight`. **Status:** candidate, not opened.

### pr/og-combat-experience: Experience gains as in the original

- **Fork commits:** `fd4a2861`, `29b2f2a7`. **Spec:** [combat-experience-spec.md](combat-experience-spec.md).
  **Test:** test_og_combat_experience. **Depends on:** pr/og-fire-timer (`setAutoTarget`).
  **Status:** candidate, not opened.

### pr/og-base-defence-deployment, pr/og-civilian-types, pr/og-alien-dimension-units

- **Fork commits:** `a09f78a7` (base defence placement, extractor base spawn blocks),
  `7e140526` (`BattleMap::pickCivilianType`), `cdbe2a84` (Greys, species order, Spawning Chamber
  placement, the 40spawn extractor hacks removed).
- **Spec:** [battle-maps-spec.md](battle-maps-spec.md) 10, 11, 12. **Tests:**
  test_og_base_defence_deployment, test_og_civilian_types, test_og_alien_dimension_units.
- **Depends on:** the fork's `initialUnitSpawnOriginal` and `pickBattleAliens` (civilian types:
  nothing).
- **Status:** candidate, not opened.

### pr/og-review-briefing: The battle's "Review briefing" button

- **Fork commits:** `9d444762`. **Spec:** [briefings-and-front-end-spec.md](briefings-and-front-end-spec.md)
  1. **Test:** test_og_review_briefing. **Depends on:** the fork's briefing texts and chooser
  (`3dd6ff41`). **Status:** candidate, not opened.

### pr/og-save-fields, pr/og-org-building-lists, pr/og-battle-ai-save: Saves

- **Fork commits:** `6ee4ca9a` (city log, low-morale flag, `AIAction::targetLocation`);
  `9f560e3f`, `b9543b74` (organisation building lists, mission source by id); `e01cdff6` (the
  battle AI's state).
- **Tests:** test_og_save_fields; test_og_org_buildings, test_og_org_mission_order;
  test_og_battle_ai_save.
- **Depends on:** nothing for the first two (the `Base::die` hunk needs the fork's base loss
  work); the AI save needs the fork's battle AI (upstream PR #1740).
- **Status:** candidate, not opened.

### pr/og-starting-base, pr/og-rescue-dispatch-cost

- **Fork commits:** `95a7e083` (starting facilities in the original's order, [bases-spec.md](bases-spec.md)
  8, test_og_starting_base); `19bbcfe4` (`Organisation::updateMissions` cost,
  test_og_rescue_dispatch, which uses the fork's RescueWreckTowing option).
- **Depends on:** nothing (adapt the second test upstream).
- **Status:** candidate, not opened.

### pr/og-autosave: Autosave, off by default

- **Fork commits:** `b0e70bcc`. **Spec:** [openapoc-extras.md](openapoc-extras.md). **Test:**
  test_og_autosave. **Depends on:** the fork's options pattern. **Status:** candidate, not opened.

### pr/og-road-traffic: Road vehicles keep behind the one ahead

- **Spec:** [city-rules-spec.md](city-rules-spec.md) 15. **Test:** test_og_road_traffic.
- **Depends on:** the fork's speed ramp (`Vehicle::currentSpeed`, city-rules-spec.md 8) and the
  original's speed scale. **Status:** candidate, not opened.

### pr/og-brainsucker-attack: Brainsuckers finish their attack

- **Spec:** [brainsucker-attack-spec.md](brainsucker-attack-spec.md) 9. **Tests:** the ground
  arena with unarmed soldiers against brainsuckers, test_og_brainsucker. **Depends on:** the
  fork's test harness for the test (the arena part, `spawn_walking_units`, is fork only).
  **Status:** candidate, not opened. A separate one-line candidate inside it: upstream never saves
  `AgentType::immuneToBrainsuckers` (missing from `gamestate_serialize.xml`), so its patch's
  android immunity has no effect.

### pr/og-vehicle-order-end: Craft go home when the last UFO is down

- **Spec:** [vehicle-order-end-spec.md](vehicle-order-end-spec.md) 7, vehicle-ai-spec.md 12.
  **Tests:** test_vehicle_ai, test_city_dimension_gate, test_og_ufo_intercept. **Depends on:** the
  fork's vehicle AI (`VehicleAI`, vehicle-ai-plan.md). **Status:** candidate, not opened.

### pr/og-battle-projectile-range: Battle projectiles fly the original's range

- **Spec:** [combat-experience-spec.md](combat-experience-spec.md), side finding. **Test:**
  test_og_combat_experience (`checkFlightAge`). **Depends on:** the fork's combat experience rules
  for `getAccuracyExperience` (the age change alone has none). **Status:** candidate, not opened.

### pr/og-door-open-swap: Doors stop blocking when they start to open

- **Spec:** [battle-maps-spec.md](battle-maps-spec.md) 8. **Test:** test_og_ufo_doors.
  **Depends on:** the fork's #1351 fix (`isOpenDoorWithoutPart`). **Status:** candidate, not
  opened.

### pr/fix-unit-jump-bounds: Jumps and falls stay inside the battle map

- **Spec:** [end-to-end-gaps.md](end-to-end-gaps.md) R5. **Test:** test_og_unit_bounds. **Depends
  on:** nothing (the launcher lead-point fallback and the two quieter logs can go with it).
  **Status:** candidate, not opened.

### pr/og-unit-eye: Units see and fire from the original's eye

- **Spec:** [battle-vision-spec.md](battle-vision-spec.md) 6.1, 6.2, 6.7. **Test:**
  test_og_unit_eye. **Scope:** the eye at the unit's real height and footprint middle, shifted by
  the held weapon from the original's table (extracted into `AEquipmentType::eyeOffsets`);
  shots leave from it. **Depends on:** the fork's aim point (`getVoxelCentrePosition`, #1713
  work) and brainsucker head point (`getHeadLocation`). **Status:** candidate, not opened.

### pr/og-sight-jobs: The map revealed for the player only, on the original's schedule

- **Spec:** [battle-vision-spec.md](battle-vision-spec.md) 6.4, 6.5, 6.7. **Test:**
  test_og_sight_jobs. **Scope:** `Battle::updateSightJobs` and `sightClock`, the player-only
  reveal, `BattleItem::seenBy`. **Depends on:** the fork's original AI (`BattleAIOriginal`, for
  the body and item sightings) and the map reveal rules (test_og_map_reveal). **Status:**
  candidate, not opened.

### pr/fix-jump-overshoot: A jump ends at its goal in a long update

- **Spec:** [end-to-end-gaps.md](end-to-end-gaps.md). **Test:** test_og_unit_bounds. **Scope:**
  the jump stops at its goal's height; a move to a tile outside the map is cancelled. **Depends
  on:** pr/fix-unit-jump-bounds. **Status:** candidate, not opened.

### pr/og-hiring-and-tile-deaths: Recruits take a taxi; a destroyed tile kills the people on it

- **Spec:** [hiring-and-ufo-recovery-spec.md](hiring-and-ufo-recovery-spec.md) A1, B4, D10a.
  **Test:** test_og_hiring. **Scope:** `Agent::hire` waits for a Transtellar taxi at once and
  walks only as the fallback; `City::killPeopleAt`, called from `Scenery::die` and
  `Scenery::collapse`, kills everyone in a building whose road-terminal tile is destroyed and
  every walker on the destroyed tile or stepping into it; the walker's death for standing on an
  empty tile (`Agent::updateMovement`, upstream's "Everybody dies!") and the crew-quarters kill in
  `Building::buildingPartChange` (upstream: always on; fork: the removed option
  `CrewQuartersCollapseKills`) go. **Depends on:** the fork's taxi fallback (`callTaxi`,
  `taxiRefused`, vanilla-audit city C1-C3). **Status:** candidate, not opened.

### pr/og-vertical-shots, pr/og-sight-every-second, pr/og-end-delay, pr/fix-vehicle-offsets

- **Spec:** [upstream-pr-review.md](upstream-pr-review.md) (#1754, #1769, #1767, #1816). **Test:**
  test_og_upstream_fixes. **Scope:** the fork's own answers to four open upstream PRs by others,
  one PR each. The rest of that review is upstream's own code. **Status:** candidates, not opened.

Not candidates: the settings upgrade (`c1c637ce`, fork only: upstream never changed these
defaults), the UFO intercept test (`275ea9f4`, fork city rules), the seeded tests (`e553efc4`,
`e722bbb4`, fork tests).
