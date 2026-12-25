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

What remains is a few crashes and hangs, one bug that can lose a battle's result, and one alien
campaign behaviour that differs from the original.

## Crashes and hangs (seen in runs)

| # | What | Where | How often | Status |
|---|---|---|---|---|
| R1 | Hang: Maintenance Factory battle, endless loop relinking supports after an explosion destroys `47maint_GD_6` (the AI's own fire) | `SupportedMapPart::attemptReLinkSupports` `do/while(listChanged)`, game/state/rules/supportedmappart.cpp:36-177, from `BattleMapPart::ceaseSupportProvision` / `die` / `applyDamageDirect`, `BattleExplosion::applyEffect` | 2 of 8 Maintenance Factory battles; on the victory path | open |
| R2 | Crash: ordering a craft waiting inside a gate (between dimensions, no tile object) to go to a building or home | `VehicleMission` goto building, game/state/city/vehiclemission.cpp:2134 and :2158 use `v.tileObject` unchecked; the city's vehicle list shows such craft | always, when done | open |
| R3 | Stuck: the same waiting craft given a gate or location order logs "Take off before pathfinding!" and never leaves the gate | vehiclemission.cpp, take-off check | always, when done | open |
| R4 | Crash: a vehicle off the road network chasing a target; the road segment ID is -1 or -2 and is used as an index | `City::findShortestPath`, game/state/tilemap/pathfinding.cpp:1141, from `VehicleAI::updateChase` (vehicleai.cpp:1555) | once, week 2 of a campaign | open |
| R5 | Abort: `std::out_of_range` from a unit outside the map in a Senate battle | `Battle::getLosBlockID` (battle.cpp:2272), from `BattleUnit::calculateVisionToTerrain`; related logs "fell off the end of the world", "Incorrect tile coordinates 16,6,-1" | once | open |

## Bugs found in the code (not yet seen in a run)

- **A battle that crosses midnight can lose its result.** `CityView::update` takes the day before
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
   infiltration UFO happens to pick a base building. Needs reverse engineering first: how a base
   becomes known, the rest of `0x702E4`, and what a code-8 UFO does when no base is known.
2. **Attack waves (code 5)** pick buildings by OpenApoc's rule; the original picks one building
   per gate (`0xD5072`, `0x6CFB4`).
3. **AI units that aim and do not fire.** A firing gun restarts its delay whenever its fire mode
   changes (aequipment.cpp:583-597), and the AI cycles fire modes, "no shot" included. This may
   explain the first mission's anthropod that aimed but never fired (README "Battle AI");
   whether the original restarts its aim is not known.
4. **No damage cap.** The original caps a hit on three body parts of humanoid units at max
   health / 3 ([damage-spec.md](damage-spec.md)); OpenApoc has none, so soldiers die to single
   hits more often. Which OpenApoc body parts these are still needs mapping.
5. **Engine bugs reported upstream, not checked on the fork**, the likeliest way a single battle
   becomes unwinnable: UFO doors and grav lifts, an impassable lift, a teleporter to the wrong
   floor (#1351, #633, #1696, #1558), and line-of-sight and shooting errors (#356, #1348, #1713,
   #1403). Roofed landing pads leave craft hovering and taxis waiting (#1800; upstream PR #1801
   not on the fork).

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
