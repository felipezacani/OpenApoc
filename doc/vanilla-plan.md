# Plan: close the gaps between OpenApoc and the original

An implementation plan built on [vanilla-gaps.md](vanilla-gaps.md) and the audit files in
[vanilla-audit/](vanilla-audit/). Follow the rules in
[reverse-engineering/README.md](reverse-engineering/README.md): code is written only from the
write-ups in this directory, never from decompiler output.

Written 2026-12-24 (fork `master` @ `b29f6e73`, upstream `OpenApoc/OpenApoc` @ `f2c6c5e7`).

**References.** Numbers in brackets, like [3], are the ranked gaps in vanilla-gaps.md. Other items
point at their audit section, shortened:

| Short | File |
|---|---|
| bases 2.1 | [vanilla-audit/bases.md](vanilla-audit/bases.md) section 2.1 |
| city A2.4, B2, C5 | [vanilla-audit/city.md](vanilla-audit/city.md), parts A, B and C |
| core 2.2 | [vanilla-audit/battle-core.md](vanilla-audit/battle-core.md) |
| effects 2.3 | [vanilla-audit/battle-effects.md](vanilla-audit/battle-effects.md) |
| maps M2, A1, U2 | [vanilla-audit/maps-agents-ufopaedia.md](vanilla-audit/maps-agents-ufopaedia.md) |
| data 2.3 | [vanilla-audit/data.md](vanilla-audit/data.md) |
| issues 1a | [vanilla-audit/known-issues.md](vanilla-audit/known-issues.md) |

## Where we stand

The audit found about 30 gaps a player would notice and as many smaller ones. Most are rules that
OpenApoc wrote its own way: fuel, aiming, fire rates, morale, promotions, time unit costs, explosions.
A few are plain bugs: a missing `break`, an integer division, an off-by-one in the extractor. A few
are missing pieces: alien building objectives, the alien dimension's filler map sectors, limits in
the base.

Only some of the audit was checked a second time (vanilla-gaps.md, column "Checked"). So **every
step starts by checking the original** (see Ground rules). An audit claim is a lead, not a spec.

Upstream has the same code in almost every place touched here. The fork differs from upstream in
the city vehicle AI, the battle AI, the all-out attack, the game sequence work and SDL3; those files
need their own port for each upstream PR (see "Fork and upstream" in each milestone).

## Decisions

### Agreed earlier (2026-12-23) and still in force

- Follow the original's rules, with no "classic rules" toggles.
- Saves: new state goes into `GameState` and its serialisation XML with defaults, so old saves
  load. Rules data changes reach new games only.
- Original tables are extracted from the executables, never typed in.
- Short texts are written in code with `tr()`; long ones are extracted.

### Agreed 2026-12-24

1. **Original bugs are not copied.**
   - A city shield that breaks lets only the excess through, not the whole hit (city A2.6).
   - Gate passage follows the original's craft-type rule, and the Dimension Shifter also grants
     passage, as its Ufopaedia text promises (city A2.7).
   - Each is listed in [README.md](README.md) as a deliberate difference.
2. **OpenApoc's extras: the fork follows the original, and every extra is documented.**
   - [openapoc-extras.md](openapoc-extras.md) lists each extra that changes play: what it does, what
     the original does, the fork's default, and the question to ask other players and
     developers about it.
   - In the fork every such extra is off by default (nightly building repair, wreck towing, the
     weapon toggle, the rule-changing NewFeature options). Extras stay in the code as options, so
     nothing is lost while the questions are open.
3. **Fire, smoke, gas and explosions use the original's models** (milestone 10).
4. **No upstream PRs for now.** All work happens on the fork. Every change that could go
   upstream is recorded in [upstream-pr-candidates.md](upstream-pr-candidates.md): the fork
   commits, the proposed PR (branch name, title, scope), the spec and test it would carry, what
   differs in upstream's code, and what it depends on. The isolation rules below still decide how
   changes are cut, so that each candidate can become one clean PR later.

## Ground rules

- **Check the original first.** Before writing code for an item:
  - Re-read the routines named in its audit section in the GOG build, with the RE workspace's
    tools.
  - If the audit is right, write the rule in your own words into the spec it belongs to. Start a
    new spec if none covers the area, for example `doc/morale-spec.md`.
  - If the audit is wrong, correct the audit file and vanilla-gaps.md in the same commit, and say
    so in the milestone's log.
  - Anything still unsure is written down as an open question, not guessed in code.
- **Branches and commits (fork):**
  - One fork branch per milestone, `feat/og-vanilla-<n>-<topic>`, one commit per item.
  - Merge to fork `master` when the milestone's checks pass.
  - Concise "why" commit messages, never any AI attribution.
- **Units:** the original's city and battle clocks run at 36 ticks a second, OpenApoc's at 144, so
  one original tick is 4 OpenApoc ticks. The original's `random(n)` is inclusive
  (`randBoundsInclusive(rng, 0, n)`).
- **After each item:**
  - Mark the gap **Fixed** with the commit in vanilla-gaps.md and in its audit section.
  - Update [README.md](README.md) "Known differences" when something is deliberately left.
  - Format the changed lines with clang-format 21 (`git clang-format`, not the whole file).
  - Build, then run `ctest`.
- **Checks:**
  - A unit test in `tests/` for every rule with numbers, and for every bug fix. It must fail
    without the change.
  - Screen checks with the in-game screenshot hooks (OS screen capture comes out black).
  - Battle and city runs where a rule can only be seen in play; say in the commit when an item
    was not seen in play.

## Upstream PR candidates: keep them isolated

Held back for now (decision 4): nothing below is opened upstream. Each "Upstream:" line in the
milestones is a **candidate**, recorded in [upstream-pr-candidates.md](upstream-pr-candidates.md)
when its fork commit lands. The rules below say how fork commits are cut so each candidate becomes
one clean PR later: upstream merges small, focused PRs within days, while large ones wait. Each
candidate must be able to merge in any order with every other candidate and with our open PRs
(#1790-#1811).

1. **One rule or one bug per PR.** No PR fixes two unrelated things, even in the same file.
   When two items change the same lines, they share a PR, and the plan says so.
2. **Branch from `upstream/master`**, never from another of our branches. No stacked PRs. If an
   item truly needs another PR first, it waits until that one merges.
3. **Touch no shared lists.**
   - Each PR's description is its own new file, `doc/<topic>-spec.md`, with a name no other PR
     uses. No PR edits another PR's spec file or a shared index.
   - Each PR's test is its own new file, `tests/test_<topic>.cpp`. PR 0 below registers tests
     automatically, so no PR edits `tests/CMakeLists.txt`. Until PR 0 merges, add the test to
     `TEST_LIST` and expect a one-line rebase.
   - New serialised fields go next to the class's own members in `gamestate_serialize.xml`,
     never at the end of a shared list.
4. **Minimal diff.** No reformatting, renaming or moving of code the rule does not need. Format
   only the changed lines.
5. **Check upstream first.** Search open issues and PRs for the topic. If someone else's open PR
   covers it (for example #1756 and #1781 for alien building objectives), do not open a rival PR.
   Note it in the milestone log, and ask the user before commenting on another author's PR.
6. **Description:** the pattern of #1811:
   - What changes, as a short list.
   - Why, pointing at the PR's spec file: "from reading the original's final (GOG) executable".
   - Testing: the test, what was seen in play, and what was not checked.
   - No fork references, no AI attribution, no decompiler output.
7. **Where:** a worktree per PR, `/Volumes/DATA/Projects/OpenApoc-pr-<topic>`, with its own
   `build/`. Push to `origin` (felipezacani) and open the PR against `OpenApoc/OpenApoc` master with
   `GH_TOKEN=$(gh auth token --user felipezacani)`.
8. **Fork-only code stays out.** When the upstream version of a file differs from the fork's
   (battle.cpp, vehicle.cpp, gamestate.cpp, city.cpp, agent.cpp, research.cpp, the AI files),
   write the fix again on upstream's code rather than porting the fork's diff.

**Candidate 0, `ci/auto-register-tests`** (done on the fork in milestone 0): in `tests/CMakeLists.txt`, add every
`tests/test_*.cpp` that needs no special arguments to the test list with `file(GLOB ...)`, keeping
the special cases (`test_serialize`, `test_lab_assignment`, `test_starting_base`) as they are.
Nothing else. Its description explains that it lets independent PRs add tests without conflicts.

## Milestone 0: sync and set-up

1. **Upstream fixes the fork lacks** (issues 5): cherry-pick to the fork the upstream commits that
   fix rules covered here:
   - 795eb522, only the player's vehicles use fuel [2];
   - the Organic Factory fixes #1730/#1786 (UFO production after the factory is gone).
   Check each against the fork's specs before taking it.
2. **Auto-register tests on the fork** (candidate 0 above), so parallel lanes never edit
   `tests/CMakeLists.txt`.
3. **A status column.** Add a "Status" column to vanilla-gaps.md's main table (open / fixed with
   commit / deliberate difference), so progress is visible.

**Upstream candidates:** 0 only.

## Milestone 1: plain bugs and data fixes

Small, sure fixes. Each is its own commit and its own upstream PR. Check the original only where
the step says so.

1. **Psi panic also stuns [14]** (effects 2.7).
   - Add the missing `break` after the panic case in `BattleUnit::applyPsiAttack`.
   - Test: a panic attack does no stun damage.
   - Upstream: `fix/psi-panic-stun`.
2. **Injury aiming term [3]** (core 2.1).
   - Check the aiming routine `0x63C90` (`0x63E31`-`0x63E48`) for the divisor.
   - The term is health lost / maximum health, not / current health.
   - Test: at a quarter health the term is 0.75.
   - Upstream: `fix/injury-aim-penalty`.
3. **Power Station map [17]** (maps M4).
   - The substitution meant for the unused Space Ship (function 31, index 30) is written as
     `case 31:`, which is the Power Station. Make it `case 30:`.
   - Check the other three substitutions against the original's table `0xDF8A2` and note the
     result in maps M4; change them only if a city building uses those functions.
   - Test: the extracted Power Station building uses the Power Station map.
   - Upstream: `fix/power-station-map`.
4. **Recruit stamina and human strength [10]** (data 2.1, maps A1).
   - Check the agent type table `0xF3ED0` and the stat roll `0x79350`.
   - In `data/common_patch/gamestate/agent_types.xml`, double the six stamina values (human
     80-120, hybrid 100-140, android 120-170) and set human strength to 40-55.
   - Check that every screen showing stamina halves it as the original does (maps, stat bars).
     If OpenApoc shows the stored value, halve it in the display in the same commit.
   - Test: new recruits' stamina falls in the original's ranges.
   - Upstream: `fix/recruit-stamina`.
5. **Containment sizes** (bases 2.5).
   - Live Psimorph takes 12, dead Multiworm 1 (table `0xDEF0D`).
   - Read them from the table in the extractor instead of the hard-coded 5.
   - Upstream: `fix/containment-sizes`.
6. **Commendation points [16]** (maps A3).
   - A kill adds the victim's value (10 a human, the alien's value, +2 per rank), not 1.
   - Test: a kill of a known alien adds its value.
   - Upstream: `fix/commendation-points`.
7. **Mind control and morale [19]** (effects 2.6).
   - Check `0x6C2C0`. On control, reset the morale state and keep morale at 40 or more, instead of
     setting it to 0.
   - Upstream: `fix/mind-control-morale`.
8. **Lab and workshop cap [22]** (bases 2.1).
   - At most 6 small (Bio, Quantum Physics, Workshop together) and 4 large per base.
   - A refusal with the original's title and text: "Building Regulations" and the Regulation
     44(1)(e) message.
   - Test: the seventh small lab is refused.
   - Upstream: `pr/og-lab-cap`.
9. **Airguard Anti-Air Cannon** (data 2.6). Remove the burst of 2 from the patch: one projectile
   per shot. Upstream: `fix/airguard-burst`.
10. **Trail sprite rows** (data 2.8).
    - Byte 0 of each row is the trail length, not a sprite. Shift both extractors by one.
    - Screen check: a laser and a plasma bolt in battle and in the city.
    - Upstream: `fix/projectile-trail-sprites`.

**Fork and upstream:** all ten apply to upstream as they are; only battleunit.cpp (item 1) and
agent.cpp (item 6) differ in other places, so write those again on upstream's code.

## Milestone 2: the city

Needs decisions 1 and 2. Files: `vehicle.cpp`, `vequipment.cpp`, `scenery.cpp`, `city.cpp`,
`building.cpp`, the base buy screen and the infiltration screen.

1. **Fuel [1]** (city A2.1, A2.3).
   - Every 5 game minutes each X-COM craft out in the city burns its weight / 50 from its first
     engine; the tank holds 1000 x the engine's capacity.
   - Weight is the type's plus every item's.
   - Moving or parked makes no difference.
   - At one step or less left it is sent home; refusal to launch at one step.
   - Refuelling at base adds one stores unit (1000 points) per 5 minutes, with the original's
     messages.
   - Correct the fuel line in game-sequence-spec.md (done 2026-12-24) and the fuel parts of
     game-sequence-plan.md.
   - Saves: fuel is now on a 1000-times scale; convert old saves' engine fuel on load.
   - Test: a Hawk with its standard fit flies about 12 hours.
   - Upstream: `pr/og-fuel-rate` (on top of upstream's owner fix, which is merged).
2. **Beam weapons never run dry [27]** (city A2.4). Weapons with no ammo item (the Disruptor
   Beams, the Plasma Defense Array) do not use rounds. Upstream: `fix/beam-weapon-ammo`.
3. **Base lost below 10% intact [12]** (city B2, B8; bases 2.6).
   - Check `0x55EE8` and `0x70B70`. A base is lost when its building falls below 10% intact (the
     test the all-out attack already uses, `isAtLeastTenPercentIntact`).
   - The building goes to the Government. Check whether the people inside die (city B8 open
     question) before changing OpenApoc's "kill and collapse".
   - With other bases left: move the lost base's craft and agents home to another base and cancel
     its transfers and workshop orders (bases 2.6).
   - This also closes vehicle-ai-spec.md's "Not done: losing the base in a destroyed building".
   - Upstream: `pr/og-base-loss` (upstream's version without the all-out attack).
4. **Investigate and Raid below 10% intact** (city B3). Refuse each with its own text. Upstream:
   `pr/og-investigate-refusal`.
5. **"Damage to city" score [13]** (city B5, issues 1a #776).
   - Count X-COM and alien hits on building tiles only, as the original does, not every destroyed
     tile.
   - Upstream: `pr/og-city-damage-score`.
6. **Infiltration graph [18]** (city C5-C6).
   - Scale 0-200, 56 days, curves as in the original.
   - Screen check against the original's layout.
   - Upstream: `pr/og-infiltration-graph`.
7. **Buying a base** (city B4, bases 2.7, data 2.9).
   - Price: 2000 per building tile within an 8x8 window.
   - Four refusals: funds, 16 bases, the for-sale flag, under 10% intact.
   - Correct game-sequence-spec.md, which calls those refusal texts unused.
   - Upstream: `pr/og-base-purchase`.
8. **First base choice** (bases 2.8, data 2.10). A layout of at least 20 cells and a building at
   least 3 or 4 tiles across (settle which). Upstream: `fix/first-base-size`.
9. **Disruptor Multi-Bomb [26]** (data 2.3).
   - Up to 6 fragments, each guided at a different hostile craft within 800, none with no target.
   - Fragment speed 22.
   - Upstream: `pr/og-multi-bomb`.
10. **Acceleration** (city A2.5). From engine power / weight, clamped 1-10. Check how it maps onto
    OpenApoc's movement before starting; it may touch the fork-only vehicle AI movement. Upstream:
    `pr/og-vehicle-acceleration` if it does not need fork-only code.
11. **Crashes and wrecks** (city B6, B7).
    - Crashed non-UFO craft fly to the nearest ground and land.
    - Wrecks last 12-29 game minutes for every type.
    - Upstream: one PR each, `pr/og-crash-landing` and `pr/og-wreck-lifetime`.
12. **People and taxis [23]** (city C1-C3).
    - Agents walk through the people tubes first; a taxi comes only when that fails (an Airtaxi
      for organisation leaders).
    - "Unable to reach destination" only when Transtellar is hostile.
    - Check the tube route routine `0x30540` first (not checked by the audit).
    - Upstream: `pr/og-people-travel`.
13. **Gates** (city C10-C11). Initial gates anywhere on the map; a moved gate redrawn rather than
    clamped; the original's height spread. Upstream: `pr/og-gate-placement`.
14. **Decisions 1 and 2:** shield, Dimension Shifter, building repair, towing, weapon toggle, as
    agreed. Each its own commit and, where it applies upstream, its own PR.
15. **Small items** (city A2.8, B9, B12, C12): tile destroyed at damage equal to its constitution;
    building workforce fixed at new game; altitude levels (low confidence: check first). One
    commit each; upstream only if sure.

**Fork and upstream:** vehicle.cpp and city.cpp differ a lot between the two. Write each upstream
PR on upstream's code. Items 3 and 10 touch fork-only parts; say in the PR how they plug in.

## Milestone 3: battle rules

Files: `battleunit.cpp`, `aequipment.cpp`, `battleview.cpp`, the battle forms. Check each item in
TACP first; several are medium confidence.

1. **Fire rate [4]** (core 2.2).
   - Check `0x61EDC` and `0x63560`, and settle the tick scale: snap F, auto F/2, aimed 2F, with F
     the weapon's fire delay.
   - Test: shots per minute per mode for one weapon.
   - Upstream: `pr/og-fire-rate`.
2. **Time unit costs** (core 2.4-2.6, 2.10).
   - Stance change: 10% of max TU per step.
   - Reserve: auto holds 3 shots, every shot reserve adds 4 TU, kneel reserve 10% of max TU,
     and the "TUs reserved for ..." message that also switches the fire mode.
   - Leg wound: 10 TU per turn; TU floor 10.
   - Throw: 20% of max TU. Percentage costs at least 1 TU.
   - One commit each. Upstream: `pr/og-stance-cost`, `pr/og-tu-reserve`, `pr/og-leg-wound-tu`,
     `fix/throw-tu-cost`.
3. **Stamina** (core 2.5, 2.10, 2.11).
   - Turn-based recovery: max/64 per 9% of TUs left.
   - Running at half TU cost needs stamina 20 on the original's scale; crawling below 5 costs more.
   - Drain by time, not per tile, in turn-based play (medium confidence: check).
   - Upstream: `pr/og-stamina`.
4. **Aiming** (core 2.7, 2.8).
   - Walking at full pace gets the running penalty.
   - The big-item penalty applies when either hand holds one.
   - The `+0x2E` term (probably a Brainsucker on the unit): settle it before coding.
   - Upstream: `pr/og-aim-moving`, `fix/big-item-aim`.
5. **Throw range** (core 2.9). Decode the distance conversion `0x80310` first, then the strength
   and weight formula, x0.9 from the second hand and /4 with a wounded arm. Upstream:
   `pr/og-throw-range`.
6. **Behaviour buttons [8]** (core 2.3).
   - Safe, cautious and aggressive decide the player's units' turn-based reactions (`0xBD3E0`) and
     a per-unit routine every tick (`0x65D70`).
   - Spec first (`doc/battle-behaviour-spec.md`): this is the biggest item in the milestone.
   - The fork's original battle AI may already hold parts of it; upstream's AI does not.
   - Upstream: `pr/og-behaviour-buttons`, written for upstream's AI.
7. **Reactions** (core 2.3, 2.4 part).
   - The reacting unit's organisation must have seen the actor; no random roll; reactions to
     explosions from unseen attackers.
   - Upstream: after item 6, its own PR `pr/og-reactions`.
8. **Hidden movement pause** (core 2.13). The original can pause out-of-turn activity (spacebar).
   Check in the original game first. Upstream: `pr/og-hidden-movement-pause`.
9. **"Not enough TUs" messages** (core 2.10). The throw, wound, use, activate and attempt
   variants. Upstream: `pr/og-tu-messages`.
10. **Vision range** (core 2.12). Low confidence: write the spec (ray budget 1200, 1800 for one
    unit kind, smoke and cloaking) before any code. Code only when the range in tiles is settled.

## Milestone 4: morale, psionics and promotions

Files: `battleunit.cpp`, `battle.cpp` (promotions), `agent.cpp`. After milestone 3's battleunit.cpp
items, or in another worktree with care.

1. **Morale [5]** (effects 2.3-2.5).
   - Spec first: `doc/morale-spec.md` from `0xB1E50` and the routines in effects 2.4-2.5.
   - Wound loss divided by 10, not 100.
   - A death takes morale from the dead unit's whole side, by rank share and the squad's highest
     rank; every hostile unit gains.
   - The check: break only at 30 or less, chance (31 - morale)/31, every 100 ticks; the state
     roll `random(9) - morale`; berserk without a loaded weapon becomes frozen.
   - Recovery: +5 per check while in a state, out above 30, then +20.
   - Tests for each formula.
   - Upstream: one PR per part, `pr/og-morale-wounds`, `pr/og-morale-deaths`, `pr/og-morale-check`.
     The squad-death integer division is fixed by `pr/og-morale-deaths`.
2. **Promotions [15]** (effects 2.14, maps A2).
   - Candidates alive and conscious (any alive if X-COM won; settle flags `0x1ED2C8` and
     `0x1ED32C`), from the highest score down to 5.
   - The original's ratios, rank counts updated in the loop, at most 7 (checked: `0xB29DC`),
     each promotion adds 2 to the unit's value.
   - Test: a known roster and scores give the original's promotions.
   - Upstream: `pr/og-promotions`.
3. **Mind Shield [29]** (effects 2.9). +30 psi defence while held, no stacking, capped at 200,
   fading 1 a second when removed. Upstream: `pr/og-mind-shield`.
4. **Bleeding** (effects 2.10). Every 100 ticks of the original's clock. Upstream:
   `fix/bleeding-rate`.
5. **Medikit** (effects 2.11). Moving resets the heal timer, two medikits heal two parts, no
   turn-based +5. Upstream: `pr/og-medikit`.
6. **Stun damage** (effects 2.12). Does not drain the shield. Upstream: `fix/stun-shield`.
7. **Entropy** (effects 2.19). Worn armour first, then carried items, then the body, so aliens
   are affected. Upstream: `pr/og-entropy`.
8. **Brainsucker pods** (effects 2.20, issues 1a #1746). Pods on the ground hatch by a chance that
   grows with time; pods dropped by a dead carrier hatch too. Upstream: `pr/og-brainsucker-pods`.

## Milestone 5: how a battle ends

Files: `battle.cpp`, `battleview.cpp`, the debriefing screen.

1. **Unconscious agents [6]** (effects 2.1). They die when X-COM did not win (`0x156A0`). Test.
   Upstream: `pr/og-unconscious-agents`.
2. **Abort [6]** (effects 2.2).
   - Every agent unconscious, in contact, seen by an enemy or in an enemy's line of sight dies
     (`0x127F0`); no exit-distance rule.
   - Replace `killStrandedUnits`.
   - Upstream: `pr/og-abort-mission`.
3. **Alien building objectives [7]** (effects 2.13, issues 1a #1065).
   - First check upstream PRs #1756 and #1781. If they are still open, take them into the fork,
     check them against `0x23190`, `0x25590` and the objective lists (`0x281FA8`, `0x25310`), and
     fix what differs on the fork only. Ask the user before commenting upstream. Open our own
     upstream PR only if they are closed unmerged.
   - The rule: killing every alien does not win while the objective remains; a disabled building
     wins even with X-COM down.
4. **Recovery** (effects 2.16). On a win, items carried by surviving civilians and allies go to
   X-COM. Upstream: `pr/og-ally-loot`.
5. **End rating** (effects 2.15). Thresholds by mission, the label "Average", leadership bonus
   clamped at 0. Upstream: `pr/og-mission-rating`.
6. **Worn armour after battle [30]** (issues 1a #717). Check in UFO2P whether the original
   restores worn armour after a battle, or repairs it at base, and at what rate. Implement what it
   does. Upstream: `pr/og-armour-repair`.
7. **From the tracker, check then fix** (issues 1a): armour dropped when stunned (#739), mind
   control ending a mission (#1736), a stunned enemy waking during the end countdown (#1772).
   One commit and one PR each, only when the original's rule is settled.

## Milestone 6: bases

Files: `base.cpp`, `research.cpp` (manufacturing), `vehicle.cpp` (arrival of aliens), base screens.

1. **Manufacturing stops when stores are full [21]** (bases 2.2).
   - Check storage before each next unit; halt and cancel with the original's two messages.
   - Also check storage when the order is placed (not checked by the audit).
   - Upstream: `pr/og-workshop-storage`.
2. **Containment overflow [21]** (bases 2.3).
   - Arriving aliens that do not fit: "Alien Containment space exceeded", with Destroy or the
     containment screen (`0x91AF0`).
   - The same for battle loot.
   - Upstream: `pr/og-containment-overflow`.
3. **Stores in transit** (bases 2.4). Count goods on their way in, so purchases cannot overbook.
   Upstream: `pr/og-stores-in-transit`.
4. **Texts** (bases 2.9). The destroy refusal and the empty containment texts. Upstream: one small
   PR, `fix/base-texts`.
5. **Not checked by the audit:** transfer travel time, delivery logistics, the vehicle equipment
   screen. Check them; add steps here if they differ.

## Milestone 7: battle maps

Files: `tools/extractors` (maps), `battlemap.cpp`.

1. **Alien dimension filler sectors [9]** (maps M2).
   - Extract `59ALIEN1` and `60ALIEN2`.
   - Use their sectors to fill the 3x3 map for the five and four buildings (UFO2P `0xB0FB1`-
     `0xB0FED`).
   - Screen check: each alien building's map.
   - Upstream: `pr/og-alien-dimension-maps`.
2. **Entrances in the alien dimension** (maps M3). A placed 2x2 sector closes the edges it touches
   (`0xB2170`, mask `0x244570`). Upstream: `pr/og-alien-map-entrances`.
3. **Base defence map** (maps M6). Only the bounding box of the used base cells, at most 36
   chunks. Medium confidence: check first. Upstream: `pr/og-base-defence-map`.
4. **Sector placement** (maps M1). Mandatory sectors largest first, then optional ones at random,
   gaps allowed. This replaces OpenApoc's generator: spec first, then code, with screen checks on
   several building kinds. Upstream: `pr/og-map-generator`, after items 1-3.
5. **Open** (maps 4): bytes `0xE6`-`0xED` in city maps become units of type `0x15` in TACP
   (`0x24390`). Settle what they are before coding.

## Milestone 8: data

Files: `tools/extractors`, `data/common_patch`, the equipment generation code.

1. **Equipment sets [11]** (data 2.2).
   - Keep the empty rows. Pick one of 10 rows with `random(9)`, separately for weapon, grenade and
     equipment, and an empty row gives nothing.
   - Test: grenade chance at tier 1 is 30%.
   - Upstream: `pr/og-equipment-sets`.
2. **Personal Disruptor Shield [28]** (data 2.4). +40 up to 120 every 4 s in real time. Medium-low
   confidence: settle when the unit's shield value is re-summed. Upstream: `pr/og-disruptor-shield`.
3. **Android damage row** (data 2.5). Androids use the human row. Check `+0x58` and the unit copy
   first. Upstream: `fix/android-damage-modifier`.
4. **Items in fire** (data 2.7). Extract item fire resistance (`+0x0E`); items on burning tiles
   lose armour by (100 - resistance) and are destroyed at 0. After milestone 10 if it touches the
   hazard code. Upstream: `pr/og-items-in-fire`.
5. **Taken-over organisations** (data 2.11). +3 equipment tier. Upstream: `pr/og-takeover-tier`.
6. **Not checked by the audit** (data 4): doodads, scenery and map parts, minimap colours, crew
   tables, battle map sizes, building infiltration speeds, vehicle equipment layouts, vehicle
   armour directions. Audit them; add steps here.

## Milestone 9: agents and the Ufopaedia

Files: `game/ui/general/ufopaedia*`, the agent screens.

1. **Building pages** (maps U3): "Alien infiltration potential". Upstream:
   `pr/og-ufopaedia-infiltration`.
2. **Armour pages:** weight and protection. Upstream: `pr/og-ufopaedia-armour`.
3. **Vehicle equipment pages** (maps U3b-d): the "Teleports" and "Dimension shifts" lines.
   Upstream: `pr/og-ufopaedia-vequipment`.
4. **Order** (maps U2): sections and entries in the original's order. Upstream:
   `pr/og-ufopaedia-order`.
5. **Bio-Transport Module** (maps U1b): visible from the start. Upstream: `fix/bio-transport-page`.
6. **Service record** (maps A4): the "Improvement" percentage. Upstream:
   `pr/og-service-improvement`.
7. **Not checked by the audit** (maps 4): the equipment and assign screens, the memorial, the
   weight limit of 4 x strength, auto-equip. Audit them; add steps here.

## Milestone 10: explosions, fire, smoke and gas

Needs decision 3. Files: `battleexplosion.cpp`, `battlehazard.cpp`, the map tiles.

1. **Spec first:** `doc/explosions-and-hazards-spec.md`:
   - the ray cast over a 21x21x13 grid, the direction weights 16/22/26/30/34, raw wall values,
     the threshold of 24 (effects 2.17);
   - the one-byte-per-tile fire, smoke and gas model, spread, duration and effect on units once a
     second (effects 2.18);
   - terrain damage and collapse (city B9 has the city side; the battle side is not yet read).
2. **Explosions [25].** Replace the flood fill. Tests on a fixed map: damage per cell. Upstream:
   `pr/og-explosions`.
3. **Hazards.** Replace the hazard model. Battle runs with incendiary, smoke and stun gas.
   Upstream: `pr/og-battle-hazards`, after the explosions PR merges (they share code), or as one
   PR if they cannot be split.

## Milestone 11: vanilla option defaults

Needs decision 2.

1. For each of the ~25 rule-changing NewFeature options on by default (issues 3), check what the
   original does and set the default to match. Record each in a table in
   [README.md](README.md).
2. Building repair, towing and the weapon toggle (from milestone 2) follow the same rule.
3. Upstream: `pr/og-vanilla-defaults`, a defaults-only change. If upstream prefers its own
   defaults, offer the same as a "vanilla" preset in `moreoptions.cpp`, where it is a TODO.

## Milestone 12: what the audit did not reach

Run a second audit, the same way, on the "Not covered yet" list in vanilla-gaps.md: lighting and
destructible map parts, civilian and staff placement, the special items (motion scanner,
multi-tracker, cloaking field, Stun Grapple, Toxigun, Dimension Destabiliser, Vortex Mine, Popper,
Megaspawn), unit falling, costs for doors, lifts, jumping and flying, and the claims from the
tracker (alien dimension reinforcements, base turrets #750, the vehicle number counter #1404, the
bombing raid after the first alien dimension visit, the weekly UFO preview). Add the gaps it finds
to vanilla-gaps.md and new steps here.

## Order and parallel work

Milestone 0 first. After that, milestones touch different files and can run in parallel, each in
its own worktree and fork branch, as long as two agents never edit the same file at once:

| Lane | Milestones, in order | Main files |
|---|---|---|
| Battle units | 1 (items 1, 2, 6, 7), 3, 4 | battleunit.cpp, aequipment.cpp, agent.cpp |
| Battle end | 5 | battle.cpp, debriefing |
| City | 2 | vehicle.cpp, city.cpp, scenery.cpp, building.cpp |
| Bases | 1 (items 5, 8), 6 | base.cpp, research.cpp, base screens |
| Data and maps | 1 (items 3, 4, 9, 10), 8, 7 | tools/extractors, common_patch, battlemap.cpp |
| Ufopaedia | 9 | ufopaedia screens |

Milestones 10, 11 and 12 come last. Milestone 4's promotions touch battle.cpp: coordinate with the
battle end lane.

| Milestone | Gaps | Check the original first | Upstream PRs |
|---|---|---|---|
| 0 Sync | [2] | none | 1 (PR 0) |
| 1 Bugs and data | [3], [10], [14], [16], [17], [19], [22] | 2, 4, 7 | 10 |
| 2 City | [1], [12], [13], [18], [23], [26], [27] | most | about 15 |
| 3 Battle rules | [4], [8], [20] | all | about 14 |
| 4 Morale and promotions | [5], [15], [29] | morale spec | about 10 |
| 5 Battle end | [6], [7], [30] | all | about 6 |
| 6 Bases | [21] | 1, 2 | 4 |
| 7 Maps | [9] | all | 4 |
| 8 Data | [11], [28] | 2, 3 | 5 |
| 9 Ufopaedia | - | small | 6 |
| 10 Explosions and hazards | [25] | spec | 2 |
| 11 Option defaults | - | each option | 1 |
| 12 Second audit | - | all | - |

## Log

- 2026-12-24: plan written. Decisions 1-4 agreed the same day: no copied bugs, extras off and
  documented, original models for hazards, upstream PRs held back as candidates.
- 2026-12-24: milestone 0 done: tests named `tests/test_og_*.cpp` register themselves
  (5386aaba), upstream's fuel fix taken (88dc7bd3), the candidates file and the extras file
  started (b50498bc), and the Status column added to vanilla-gaps.md. Milestone 12, the second
  audit, written to [vanilla-audit/second-audit.md](vanilla-audit/second-audit.md) (8bf11e83) and
  its items handed to the lanes.
- 2026-12-24: the lanes ran in parallel worktrees, one branch each, merged into fork master with
  `--no-ff`:
  - Options (milestone 11), merge 5be8f223: 23 rule-changing options default to the original,
    "Reset to defaults" in More Options, raids drop the owner's attitude to -60.
  - Ufopaedia and agent screens (milestone 9), merges 8a33c140 and 75aa8525; specs
    ufopaedia-spec.md and agent-screens-spec.md; the assign screen shows selection by colour
    (#1201); overloaded agents can move.
  - Bases (milestones 1.5, 1.8, 6), merge d8db423f; spec bases-spec.md.
  - Battle end (milestone 5 and the promotions of 4.2), merges be89b87d and 76e992ea; spec
    battle-end-spec.md.
  - Explosions and hazards (milestone 10), merges 0af43ee2 and fe955e26; spec
    explosions-and-hazards-spec.md. The extractor's alien natural armour order was wrong (head
    and legs, and the arms, swapped) and is fixed.
  - Morale and psionics (milestones 1.1, 1.6, 1.7, 4 and 8.2), merge bf37c022; specs
    morale-spec.md, wounds-spec.md, entropy-spec.md, brainsucker-pod-spec.md,
    alien-specials-spec.md. Step 8.2's "+40 up to 120" was wrong: the shield recharges +1 a
    second.
  - City (milestone 2), merge 3a6e1298; spec city-rules-spec.md. After the merge, new games gave
    the starting craft one hundredth of a tank (fixed in 22ad5921).
  - Data and maps (milestones 1.3, 1.4, 1.9, 1.10, 7, 8), merge 63be9a17; specs
    extracted-data-spec.md and battle-maps-spec.md.
  - Battle units (milestones 1.2 and 3), merge 0ba69ed0; specs battle-rules-spec.md,
    battle-behaviour-spec.md and battle-vision-spec.md.
  Every rule has a `test_og_*` test; 107 tests pass on master 0ba69ed0. Each change is mapped to
  an isolated upstream PR in [upstream-pr-candidates.md](upstream-pr-candidates.md).
- 2026-12-24: city lane, second part (merge after 597e231b): craft and city projectiles move at
  the original's speed (OpenApoc's craft were 2.25 times too slow and its shots flew twice as
  far), landing pads can be destroyed, people travel leftovers (top-speed arrival, no closest
  building fallback, no route search limit), and destroying a lab removes it (a bug upstream has
  too).
- 2026-12-24: morale lane, second part (merge after 2336ae26): the panic, berserk and frozen
  states act as in the original, turn-based psionic links step between rounds, a player's Popper
  never blows itself up, proximity fuses and Boomeroids follow the original, and the +20 at the
  end of a state is not capped.
- 2026-12-24: data lane, second part: the skirmish start regression (an upstream bug from
  240bb71f) fixed in 2065fddf; the AI no longer stalls on a spare clip that adds nothing; an
  equipment cell with no clips gives none; a vehicle's armour side comes from the hit voxel. The
  quit crash was a test hook, not a game bug.
- 2026-12-24: city lane, third part: guided city projectiles turn at the original's rate,
  downed craft glide to their landing spot as an ordinary flight (the original has no falling
  vehicles; two fork bugs that left crashed craft hanging fixed), and at the top time speed
  vehicles bound for a building go straight in.
- 2026-12-24: units lane, second part: the behaviour routines are ported (cover tile, the
  real-time step every 18 original ticks, reactions running at stamina 21 or more, cautious units
  moving instead of firing, line-of-fire thresholds by behaviour), panicked units take cover and
  units in a morale state use the original's target score, the 16-sector view cone and eye height
  apply to every unit, a medikit or scanner switched on in turn-based play stops the other hand's
  firing, the AI item layer acts while firing, and the F1 debug mode needs the new option
  DebugHotkeys (off). Player units set to safe or cautious now take cover by themselves in real
  time, as in the original.
- 2026-12-24: every lane is merged; 115 tests pass on master. What still differs on purpose is
  listed in [README.md](README.md), "Vanilla plan".
