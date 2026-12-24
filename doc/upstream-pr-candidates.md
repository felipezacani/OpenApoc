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
