# What a full campaign still lacks

A check, done 2026-12-25 on fork master `5b1eb771`, of whether a player can go from New Game to
the end of the game (victory or defeat) and have it play like the original (GOG build). Three
sweeps were made: every spec's open items, the code for unfinished features, and headless runs of
whole campaigns and of every kind of battle. [vanilla-gaps.md](vanilla-gaps.md) covers the
rules; this file covers what stands between the player and the end of a campaign.

## Summary

No missing piece stops a campaign. Each stage has been run headless: New Game, the first mission,
incursions, infestations and takeovers, the gates, the alien dimension and its ten buildings in
order, the Control Chamber's all-out attack, the Dimension Gate Generator's victory, both defeats
(bad debts, no bases left), and the end screens and videos (on the CD).

In one run (forced research and a gate craft placed at the base, everything else natural) the
campaign went from a new game to `GameWon`. All 8 UFO crash maps, 8 kinds of human building, all
10 alien buildings, base defence won and lost, an organisation raid and a turn-based battle ran
and ended with loot, score and the right after-battle event. Saves made in the city or mid-battle
load and play on.

What remained was a few crashes and hangs and one bug that can lose a battle's result, all fixed
on 2026-12-25, and some differences from the original, now settled by reverse engineering but not
yet implemented (wave targets and base attacks, the firing timer, the limb damage cap) or checked
on the fork with proposed fixes (engine bugs).

## Crashes and hangs (seen in runs)

| # | What | Where | How often | Status |
|---|---|---|---|---|
| R1 | Hang: Maintenance Factory battle, endless loop relinking supports after an explosion destroys `47maint_GD_6` (the AI's own fire) | `SupportedMapPart::attemptReLinkSupports` `do/while(listChanged)`, game/state/rules/supportedmappart.cpp:36-177, from `BattleMapPart::ceaseSupportProvision` / `die` / `applyDamageDirect`, `BattleExplosion::applyEffect` | 2 of 8 Maintenance Factory battles; on the victory path | **fixed**: re-linking ends when the set repeats one of the last two passes (1000 passes at most); the parts left fall and their dependants re-link when they do. Test: test_og_support_relink (stand-in parts; loops for ever without the fix) |
| R2 | Crash: ordering a craft waiting inside a gate (between dimensions, no tile object) to go to a building or home | `VehicleMission` goto building, game/state/city/vehiclemission.cpp:2134 and :2158 use `v.tileObject` unchecked; the city's vehicle list shows such craft | always, when done | **fixed**: an arrival from a gate stays first, like a landing or take-off, and the order waits behind it and replaces the default flight when the craft comes out. Test: test_og_gate_orders |
| R3 | Stuck: the same waiting craft given a gate or location order logs "Take off before pathfinding!" and never leaves the gate | vehiclemission.cpp, take-off check | always, when done | **fixed** with R2 |
| R4 | Crash: a vehicle off the road network chasing a target; the road segment ID is -1 or -2 and is used as an index | `City::findShortestPath`, game/state/tilemap/pathfinding.cpp:1141, from `VehicleAI::updateChase` (vehicleai.cpp:1555) | once, week 2 of a campaign | **fixed**: a route from or to a tile off the road network finds no road. Test: test_og_gate_orders, `checkOffRoad` |
| R5 | Abort: `std::out_of_range` from a unit outside the map in a Senate battle | `Battle::getLosBlockID` (battle.cpp:2272), from `BattleUnit::calculateVisionToTerrain`; related logs "fell off the end of the world", "Incorrect tile coordinates 16,6,-1" | once | **guarded**: a unit outside the map sees nothing and an error logs its type, position and state (cause still unknown); `Battle::getLosBlockID` clamps to the map and logs |

## Bugs found in the code (not yet seen in a run)

- **Fixed (2026-12-25): a battle that crossed midnight could lose its result.** `CityView::update`
  now compares with the battle's first day on the first update after a battle and never switches
  city in that frame (a real midnight in that frame switches in the next one). Not run-tested: the
  check needs the city screen, which the headless harness does not drive. The original report: `CityView::update` takes the day before
  `state->update()` (game/ui/tileview/cityview.cpp:2085). On the first tick after a battle,
  `updateAfterBattle` winds the clock back to before the battle and posts the result (`GameWon`,
  `GameLost`, `MissionCompleted*`, `BaseDestroyed`, gamestate.cpp:1748-1753, 2787-2829). The
  day then seems to have changed. In the alien dimension, or with an X-COM craft in the other
  city, this starts the city switch, which replaces every stage in the same frame
  (cityview.cpp:2144-2208), and `CitySwitchScreen` drops the event (cityswitchscreen.cpp:38).
  Winning the Dimension Gate Generator would then show no end screen. `setCityClock` also puts the
  human city a day back (gamestate.cpp:2635-2652), so daily and weekly steps run again. It needs
  a long or turn-based battle late in the day; worth a test, as it is on the path to victory.

## Plays differently from the original

1. **Subversion waves (the original's code 8) take over organisations, and the aliens never
   attack known X-COM bases.** In the original these waves attack an X-COM base the aliens know
   about ([first-infestation-spec.md](first-infestation-spec.md) 2, `0x702E4`). OpenApoc sends
   them to any building in range (gamestate.cpp:1440-1445, vehiclemission.cpp:3137-3165) and,
   with a chance of 10-60% by difficulty (`micronoidRainChance`, data/difficulty*_patch), sets
   the owner's infiltration to 200. That leads to a takeover within about 5 hours. Bases have no
   "known to the aliens" flag and there is no attack-base mission. Base defences only come when an
   infiltration UFO happens to pick a base building. **Settled** in
   [wave-targets-spec.md](wave-targets-spec.md) (GOG `0x70350`, v1.0 `0x702E4`): a base becomes
   known when aliens move into its building (5% per alien moved, hourly and after a battle) or when
   a code-8 UFO arrives at it; one code-8 UFO per wave goes for a known base and starts a base
   defence there, the others pick a random building and mark any base in it as known; none of
   them infiltrates. Not implemented yet.
2. **Attack waves (code 5)** pick buildings by OpenApoc's rule; the original scores one building
   per gate when the wave is chosen (`200 - distance - relation + random(100)`, so X-COM's bases,
   at relation -100, are favoured), with a bug that carries the best score from gate to gate
   ([wave-targets-spec.md](wave-targets-spec.md) 3). Not implemented yet.
3. **AI units that aim and do not fire.** A firing gun restarts its delay whenever its fire mode
   changes (aequipment.cpp:583-597), and the AI cycles fire modes, "no shot" included. This may
   explain the first mission's anthropod that aimed but never fired (README "Battle AI").
   **Settled** in [aim-and-cap-spec.md](aim-and-cap-spec.md) A: the original never touches a
   hand's fire timer on a mode change, the timer runs down all the time and is set only after a
   shot (from the mode then), by an attack order (interval - 6) and by a new automatic target
   (`(100 - reactions) / 3`); "no shot" stops firing at once, even an attack in progress. The
   fork's restart, its timer reset when firing stops, and its cease fire that does not stop a
   running attack all differ. Not implemented yet.
4. **No damage cap.** The original caps a hit on three body parts of humanoid units at max
   health / 3 ([damage-spec.md](damage-spec.md)); OpenApoc has none, so soldiers die to single
   hits more often. **Settled** in [aim-and-cap-spec.md](aim-and-cap-spec.md) B: legs and both
   arms (not body or head) of body kinds 0 and 1, after armour and the unit's damage modifier,
   after the wound roll, stun damage excluded. Not implemented yet.
5. **Engine bugs reported upstream, not checked on the fork**, the likeliest way a single battle
   becomes unwinnable: UFO doors and grav lifts, an impassable lift, a teleporter to the wrong
   floor (#1351, #633, #1696, #1558), and line-of-sight and shooting errors (#356, #1348, #1713,
   #1403). Roofed landing pads leave craft hovering and taxis waiting (#1800; upstream PR #1801
   not on the fork). **Checked on the fork 2026-12-25** (headless, each case): still happening are
   #1351 (the Bomber's and Escort's door records have no open part, so an open door still blocks
   sight and fire), #1696 (a plain floor in a lift tile: 45 steps instead of 4 on Luxury
   Apartments, also Shops and Rescue), #1348 (a soldier by a closed UFO door sees 2-36 tiles
   behind it), #1713 (Megaspawn and Psimorph hit 0-2% from the side: the aim point falls between
   two thin body slabs), #1403 (a worm across a doorway: the aim point grazes the door frame),
   #1800 (no taxi lands on a roofed pad; upstream PR #1801 was closed unmerged, its check picks
   exactly the roofed pads). #1558 probably still happens (a unit can step down from a lift tile
   into one with no lift); #356 is partly fixed (unit sight follows the original, revealing the
   map is still OpenApoc's block method); #633 did not reproduce. Proposed fixes and their risks:
   see "Engine bugs" below.

## Engine bugs: proposed fixes

| Issue | Fix | Risk | Original known? |
|---|---|---|---|
| #1800 roofed pads | PR #1801's check (vehiclemission.cpp:2194), drop the "above the pad" block | low | partly (the original looks for a standing pad) |
| #1351 UFO doors | Extractor: link the closed door record with no alternative to the open one in the same table (tools/extractors/extract_battlescape_map_parts.cpp:83-87); data must be extracted again | low | no |
| #1696 lift floor | Ignore ground-type floors in lift tiles (narrower than upstream PR #1697, which would also open Office lift tiles shared with full-height features) | low | no (PR argues from the map data) |
| #1558 lift step down | Refuse a step straight down from a lift tile into a tile with no lift (battleunitmission.cpp:387-406) | medium | no: reverse engineering first |
| #1348 UFO wall sight | Move the collision point back towards the eye before the block test, drop the last tile when the ray hit a map part (battleunit.cpp:654, 712) | medium: needs a visual check | no |
| #1713, #1403 aim point | Aim at and test the line to each occupied cell of the target, first clear one wins (hasLineToUnit, battleunit.cpp:1140 and the aim sites) | medium: the AI uses the same calls | no |

## Smaller items

- **No autosave or quicksave.** The save types exist, but nothing calls
  `SaveManager::specialSaveGame` (savemanager.cpp:239). The original has neither; with the crashes
  above, a crash loses progress since the last manual save.
- **Battle screen:** "Review briefing" has no handler (data/forms/battle/battle.form:78); the
  Alien Detector, Structure Probe and Vortex Analyzer do nothing in battle
  (battleview.cpp:2765-2775).
- **Save/load:** battle AI memory is not saved (known, harmless); the city message log is lost
  when loading a save made in battle; panic can run twice after loading a mid-turn save;
  `AIAction::targetLocation` is not in gamestate_serialize.xml. A loaded game drifts from the
  uninterrupted one within 2 game hours (vehicle positions), so some runtime state is not saved.
- **Rules still different** (from the specs): alien natural armour wears only from Entropy; three
  experience rules (accuracy, bravery, speed gains, [combat-experience-spec.md](combat-experience-spec.md));
  base defence unit placement; the engine's automatic-fire target choice (players auto-fire at
  chrysalises and eggs); who takes part in alien dimension battles (`0xAEAB0`); civilian types
  in building battles.
- **Options:** an existing settings file keeps OpenApoc's old rule options until "Reset to
  defaults" is pressed in More Options.
- **Noise:** a new game logs 52 "Base::destroyFacility ... OutOfBounds" warnings; after the last
  base is lost, city updates without turbo slow down (`Organisation::updateMissions`,
  organisation.cpp:487-536; the real game shows the end screen first).
- **Not seen in runs:** no UFO was shot down in any run, even with interceptors sent; worth
  checking in play before assuming it works.
- **Flaky test:** `test_og_behaviour`'s "two aliens placed in sight of a soldier with a cover
  tile" depends on the random map and fails now and then.

## Not covered

Every UI screen (briefing, squad assignment, debriefing, alerts, weekly screens, the end screens
and videos), manufacturing, purchases, transfers, a second base, recovering a UFO shot down in
play, difficulty above 0, and real-time pacing. These need a play test on screen.

## Docs out of date

Found in the sweep, to correct:

- README "Battle AI": panic and berserk are no longer OpenApoc's (the morale lane replaced them).
- README "Vehicle AI": acceleration and the Overspawn are in.
- README: the after-battle cost D is applied (battle.cpp:4046); map sector placement and the
  UFO stock question are settled; the empty-base attack rule is known (game-sequence-spec.md 9).
- game-sequence-plan.md: music fades, walk sounds and cry timing, "days in service" and the
  "Building under attack" cooldown are done.
- vanilla-audit/known-issues.md: fall damage and instant vehicle reload are fixed.
- city.cpp:399: the alien gate FIXME is stale.

## How it was checked

A scratch headless harness (not committed) loaded a new game, ran the city with turbo where
possible, forced research and placement where needed, generated and ran each kind of battle with
the AI, and saved and loaded in the city and mid-battle. It ran 3 seeds of 8-13 weeks and 4
progression runs.
