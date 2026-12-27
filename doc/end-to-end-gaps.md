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

What remained was a few crashes and hangs and one bug that can lose a battle's result, and a
set of differences from the original. All were fixed on 2026-12-25: the crashes and the midnight
bug first, then the differences, settled by reverse engineering and implemented (wave targets and
base attacks, the firing timer and "no shot", the limb damage cap and the damage rules, the engine
bugs, and the smaller items below). What is still open is listed in each item and in the specs.

## Crashes and hangs (seen in runs)

| # | What | Where | How often | Status |
|---|---|---|---|---|
| R1 | Hang: Maintenance Factory battle, endless loop relinking supports after an explosion destroys `47maint_GD_6` (the AI's own fire) | `SupportedMapPart::attemptReLinkSupports` `do/while(listChanged)`, game/state/rules/supportedmappart.cpp:36-177, from `BattleMapPart::ceaseSupportProvision` / `die` / `applyDamageDirect`, `BattleExplosion::applyEffect` | 2 of 8 Maintenance Factory battles; on the victory path | **fixed**: re-linking ends when the set repeats one of the last two passes (1000 passes at most); the parts left fall and their dependants re-link when they do. Test: test_og_support_relink (stand-in parts; loops for ever without the fix) |
| R2 | Crash: ordering a craft waiting inside a gate (between dimensions, no tile object) to go to a building or home | `VehicleMission` goto building, game/state/city/vehiclemission.cpp:2134 and :2158 use `v.tileObject` unchecked; the city's vehicle list shows such craft | always, when done | **fixed**: an arrival from a gate stays first, like a landing or take-off, and the order waits behind it and replaces the default flight when the craft comes out. Test: test_og_gate_orders |
| R3 | Stuck: the same waiting craft given a gate or location order logs "Take off before pathfinding!" and never leaves the gate | vehiclemission.cpp, take-off check | always, when done | **fixed** with R2 |
| R4 | Crash: a vehicle off the road network chasing a target; the road segment ID is -1 or -2 and is used as an index | `City::findShortestPath`, game/state/tilemap/pathfinding.cpp:1141, from `VehicleAI::updateChase` (vehicleai.cpp:1555) | once, week 2 of a campaign | **fixed**: a route from or to a tile off the road network finds no road. Test: test_og_gate_orders, `checkOffRoad` |
| R5 | Abort: `std::out_of_range` from a unit outside the map in a Senate battle | `Battle::getLosBlockID` (battle.cpp:2272), from `BattleUnit::calculateVisionToTerrain`; related logs "fell off the end of the world", "Incorrect tile coordinates 16,6,-1" | once | **guarded**: a unit outside the map sees nothing and an error logs its type, position and state; `Battle::getLosBlockID` clamps to the map and logs. **Causes found and fixed (2026-12-26)** from the logs of the 2026-12-25 runs: a jump up a level with the goal nearly straight above got a huge upward speed (the flight time shrank with the distance; one soldier rose to level 13 of 7), now timed as at least half a tile; a jump near the top level arced above the map, now cut at the top; a unit falling through a hole in the lowest level went below 0 for one update before landing, now held at 0. Test: test_og_unit_bounds |

## Bugs found in the code (not yet seen in a run)

- **Fixed (2026-12-25): a battle that crossed midnight could lose its result.** `CityView::update`
  now compares with the battle's first day on the first update after a battle and never switches
  city in that frame (a real midnight in that frame switches in the next one). Tested since
  2026-12-26 by `test_og_battle_midnight`: a won battle from 23:50 to 00:30 in the alien
  dimension keeps the city, winds the clock back and shows the victory screen (all three checks
  fail without the fix). The original report: `CityView::update` takes the day before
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
   them infiltrates. **Fixed** (`865631f1`, `85e0ad55`, `4dbbcaf9`): `Base::knownToAliens`
   (saved) and the base slots; one code-8 UFO per wave goes for a known base, the others mark
   bases known; no infiltration, `micronoidRainChance` removed; the empty-base rule counts agents
   in craft parked there; an organisation's raid on a base starts at the next minute
   (`69021d78`). Test: test_og_wave_targets.
2. **Attack waves (code 5)** pick buildings by OpenApoc's rule; the original scores one building
   per gate when the wave is chosen (`200 - distance - relation + random(100)`, so X-COM's bases,
   at relation -100, are favoured), with a bug that carries the best score from gate to gate
   ([wave-targets-spec.md](wave-targets-spec.md) 3). **Fixed** (`4dbbcaf9`): each gate's
   building is scored when the wave is chosen, before the gates move; the carry-over bug is not
   copied. The per-gate targets are saved, as the original saves them (2026-12-26). Test:
   test_og_wave_targets.
3. **AI units that aim and do not fire.** A firing gun restarts its delay whenever its fire mode
   changes (aequipment.cpp:583-597), and the AI cycles fire modes, "no shot" included. This may
   explain the first mission's anthropod that aimed but never fired (README "Battle AI").
   **Settled** in [aim-and-cap-spec.md](aim-and-cap-spec.md) A: the original never touches a
   hand's fire timer on a mode change, the timer runs down all the time and is set only after a
   shot (from the mode then), by an attack order (interval - 6) and by a new automatic target
   (`(100 - reactions) / 3`); "no shot" stops firing at once, even an attack in progress. The
   fork's restart, its timer reset when firing stops, and its cease fire that does not stop a
   running attack all differ. **Fixed** (`6f6a3eb5`, `3044673a`, `a9985981`): per-hand timers on
   the unit, never restarted by a mode change; priming on orders; the new-target delay (gun,
   grenade and popper hands); "no shot" stops firing at once, an order fires once as a snap shot;
   turn-based reactions fire at once. Test: test_og_fire_timer (an AI anthropod that cycles fire
   modes fires).
4. **No damage cap.** The original caps a hit on three body parts of humanoid units at max
   health / 3 ([damage-spec.md](damage-spec.md)); OpenApoc has none, so soldiers die to single
   hits more often. **Settled** in [aim-and-cap-spec.md](aim-and-cap-spec.md) B: legs and both
   arms (not body or head) of body kinds 0 and 1, after armour and the unit's damage modifier,
   after the wound roll, stun damage excluded. **Fixed** (`79577b5d`): the cap; a wound only on
   a part with none yet; natural armour wears on every hit; the unit's own damage modifier after
   worn armour; falls hit the body with their exact damage. Test: test_og_limb_cap.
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
   map is still OpenApoc's block method); #633 did not reproduce. **Fixed** the original's way
   (2026-12-25), see "Engine bugs" below.

## Engine bugs: how they were fixed

Each fix follows the original's code (GOG build); the specs give the addresses.

| Issue | What the original does, and the fix | Commit | Spec, test |
|---|---|---|---|
| #1351 UFO doors | Opening a door puts its open part in the wall slot, and a door with none leaves the slot empty: no sprite, sight, fire or hazard slot while open | `06f7a86c` | [battle-maps-spec.md](battle-maps-spec.md) 8, test_og_ufo_doors |
| #1696 lift floor, #1558 lift step down | A step straight up or down where both tiles hold a lift part ignores floors and features; off a lift into a tile without one, a walker is refused and a flyer only passes with no floor or feature | `bf55b0cb` | [battle-maps-spec.md](battle-maps-spec.md) 9, test_og_lift_column |
| #1348, #356 map reveal | Each unseen block is tried by a ray to its target tile from the map data, in the view cone (all round at the start); every tile the ray enters reveals its block, except a tile whose wall or ground stops it on entry; a seen unit reveals its block | `0ae4fd2f` | [battle-vision-spec.md](battle-vision-spec.md) 4, test_og_map_reveal |
| #1713, #1403, #1448, #1353 aim and line of fire | Shots aim at the unit's eye; the first thing the line meets decides (the target or a unit of its side overlapping it: clear; anything else: blocked); body shapes from UNITLOFT | `0a0305f1`, `3d0b30e5`, `99b48940`, `fa6b9ae8` | [battle-vision-spec.md](battle-vision-spec.md) 5, [extracted-data-spec.md](extracted-data-spec.md) 12, test_og_unit_shapes, test_og_aim_large_unit, test_og_aim_body_first |
| #1800 covered pads | The original picks a covered pad and its craft hovers beside it (original bug, not copied): a pad with scenery above is skipped (PR #1801's check) | `4172bc5f` | [city-rules-spec.md](city-rules-spec.md) 14, test_og_covered_landing_pad |
| #633 Bomber grav lift | Did not reproduce; no change | | |

Fixed 2026-12-26: the door part swap now happens when the door starts to open, as in the
original ([battle-maps-spec.md](battle-maps-spec.md) 8).

Fixed 2026-12-26 ([battle-vision-spec.md](battle-vision-spec.md) 6.7): the eye and muzzle at the
unit's real height (stairs, mid-step), its footprint's middle and shifted by the held weapon; the
map revealed for the player only, every 1.5 s of a sight clock; the AI's knowledge of bodies and
items from its own units' sightings. The chrysalis now lies as in the original (its facing aside),
and the two stair height rules are kept on purpose (6.7). The last four questions (6.6) were
settled the same day: the sight clock runs through turn-based turns, idle or not, and an item
that leaves a unit is marked as seen by its side and by the sides watching it, both now as in the
original; the clock is saved and destroyed parts work as in the fork already.

The city simulation hang found on 2026-12-26 (two runs stuck for 40 hours, a Rescue Transport
restarting its trip forever) did not come back on 2026-12-26: six 8-week games (four seeds) ran to
the end with a stall watchdog. It was most likely fixed by the vehicle AI work in between.

Also fixed 2026-12-26, found by the battle runs: a jump coming down in a long update went on below
its goal (once below the map, z -1.09), and a move ordered to a tile outside the map crashed in
`BattleUnitMission::setPathTo`; the jump now ends at its goal's height and such a move is
cancelled (test_og_unit_bounds).

## Smaller items

All fixed or settled on 2026-12-25:

- **Autosave:** added as the `OpenApoc.NewFeature.Autosave` extra, off by default (the original
  has none): at the start of each city day and of each battle, one slot (`b0e70bcc`,
  test_og_autosave). No quicksave key.
- **Battle screen:** "Review briefing" pauses a real-time battle and shows the briefing again, as
  the original does (`9d444762`, test_og_review_briefing). The Alien Detector, Structure Probe and
  Vortex Analyzer do nothing in the original's battle either (their item types are never tested
  there); no change ([briefings-and-front-end-spec.md](briefings-and-front-end-spec.md) 4).
- **Save/load:** the city message log, the turn's low-morale flag and `AIAction::targetLocation`
  are saved (`6ee4ca9a`, test_og_save_fields). The drift after loading came from organisation
  state, not vehicles: the organisations' building lists went stale and a recurring mission chose
  its source building by memory address (`9f560e3f`, `b9543b74`, test_og_org_buildings,
  test_og_org_mission_order; no divergence in a week on 4 seeds). The battle AI's per-battle
  state is saved with a battle, as the original's tactical save does (`e01cdff6`,
  test_og_battle_ai_save).
- **Rules:** natural armour wear and the automatic-fire target choice (`6f6a3eb5`,
  `79577b5d`; the original also fires at chrysalises and eggs, so #777 and #778 would be extras);
  the experience rules and the reaction counter (`fd4a2861`, test_og_combat_experience); base
  defence placement (`a09f78a7`, test_og_base_defence_deployment); who takes part in alien
  dimension battles (`cdbe2a84`, test_og_alien_dimension_units); civilian types (`7e140526`,
  test_og_civilian_types).
- **Options:** a settings file from an older OpenApoc has the options whose default changed to
  the original's reset once, and the main menu says so once (`c1c637ce`,
  test_og_settings_upgrade).
- **Noise:** the 52 warnings at a new game came from placing the starting facilities in the wrong
  order; they are placed as the original does (`95a7e083`, test_og_starting_base). The game-over
  path does stop city updates; `Organisation::updateMissions` was slow in normal play too and is
  now cheap (`19bbcfe4`, test_og_rescue_dispatch).
- **UFOs shot down:** the chain works (an interceptor downs a UFO, the wreck lands and can be
  recovered); the harness's craft and steps were the reason none was seen (`275ea9f4`,
  test_og_ufo_intercept).
- **Flaky tests:** `test_og_behaviour` and `test_og_tb_start` seeded the map from the clock; they
  now use fixed seeds (`e553efc4`, `e722bbb4`).

## Log noise

- 2026-12-26: `Tile::getCanStand` logged an error each time a large unit's standing was asked on
  the first row or column, where it cannot fit (240 times at the start of a Dimension Gate
  Generator battle, from the searches for a free tile); it now answers no quietly, as
  `Tile::getPassable` does.
- "Tile at x, y fell through the ground" (about 500 in the 2026-12-25 runs) is a map part
  falling off the lowest level after its ground there was destroyed; it lands at the bottom of
  the map and is removed, as intended, so it is now a warning, not an error (errors can open a
  dialog). Whether the original's falling parts stop there the same way was not checked.
- "Firing a launcher with no valid trajectory?" (11): the shot at a moving unit aims at a lead
  point, and a launcher's throw was not checked for it, so the shot was lost after its sound had
  played. `BattleUnit::updateFiring` now falls back to the unit itself when no throw reaches
  the lead point, as it already did for a lead point out of the arc or the line of fire.

## Not covered

The headless sweep did not cover every UI screen (briefing, squad assignment, debriefing,
alerts, weekly screens, the end screens and videos), manufacturing, purchases, transfers, a
second base, recovering a UFO shot down in play, difficulty above 0, or real-time pacing.

Since then (2026-12-26), all but the screens and the pacing have tests:

- Each part of the economy already had its own test against the original's rules:
  test_og_workshop_storage (manufacturing), test_og_purchase_delivery, test_og_transfers,
  test_og_base_purchase, and test_og_ufo_intercept and test_crashed_vehicle_recovery (a UFO
  shot down, its wreck and its recovery).
- **test_og_second_base** runs them together at a second base with the city running. It buys
  a site and builds stores, living quarters and a workshop, which are paid at once and ready
  after their build days. An engineer moves there, goods bought for it are delivered there, it
  makes two units, and they are shipped to the first base. No errors are logged. Without the
  engineer the test fails: the order never finishes.
- **test_og_difficulty** starts a new game at each of the five difficulties, loaded as the game
  loads them (the base state, then the difficulty's city, buildings and funds). It checks the
  funds and grant (140,000 - 10,000 x d, 92,000 - 3,000 x d), the start date and the first
  base. It then plays a day of city time with no errors logged and checks that a save loads
  back with the same time, funds, bases and agents.

The UI screens and real-time pacing still need a play test on screen.

## Docs out of date

The items found in the sweep were corrected on 2026-12-25: the README's Battle AI, Vehicle AI and
known-differences entries, game-sequence-plan.md, vanilla-audit/known-issues.md and the stale
FIXME in city.cpp.

## How it was checked

A scratch headless harness (not committed) loaded a new game, ran the city with turbo where
possible, forced research and placement where needed, generated and ran each kind of battle with
the AI, and saved and loaded in the city and mid-battle. It ran 3 seeds of 8-13 weeks and 4
progression runs.
