# Original game behaviour

Notes on how the original X-COM: Apocalypse (CD v1.0, June 1997, and the patched GOG build, which
behaves the same) behaves, for making OpenApoc match it.

These are reverse-engineered write-ups: behaviour, rules, constants and timings described in our own
words. They contain no original code, decompiler output, disassembly or game data files, and none of
that should ever be added here. The reverse engineering behind them happens in a separate private
workspace.

## Specs

| File | Covers |
|---|---|
| [first-infestation-spec.md](first-infestation-spec.md) | The alien campaign in the city and its battles: the building seeded at new game (the first mission), UFO stock and incursions, infiltration targets and deposits, hourly growth and movement, detection, organisation takeover, battle set-up (who takes part, map size, deployment), what happens after a battle, known bases, and every use of difficulty. Starts with a one-page summary of the rules |
| [combat-experience-spec.md](combat-experience-spec.md) | How agents gain stats from combat |
| [battle-ai-spec.md](battle-ai-spec.md) | The battle AI of aliens, humans and civilians: a learning model (`BRAIN`, `EXPERIEN`, `WEAPEXP` files kept per save), squad and unit decision layers, outcome grading, enemy memory and danger map. First pass; starts with a summary |
| [battle-ai-beta-comparison.md](battle-ai-beta-comparison.md) | The pre-release "Second Beta" battle AI against the release: same model and squad AI; the release added real-time-only psionics and teleporters, the Alien Dimension's short stage list, per-campaign AI files, a longer pause after orders and target checks. OpenApoc follows the beta on all but the target checks |
| [damage-spec.md](damage-spec.md) | How a hit damages a battle unit: the damage roll, shields, worn and natural armour (armour wears on every hit), and how OpenApoc differs |
| [city-view-spec.md](city-view-spec.md) | City view: the size and placement of the vehicle selection brackets, and the camera mode that follows the selected vehicle |
| [vehicle-ai-spec.md](vehicle-ai-spec.md) | City vehicle AI for every owner: the 15 behaviour profiles (X-COM's attack modes are four of them), target choice, keeping distance, evasion, chasing, speed, firing, accuracy, cloaking, stasis, retreat, emergency teleport, shields, building defence and the Overspawn. Complete; starts with a summary |
| [research-spec.md](research-spec.md) | The research tree: the topic record (item and topic rules), when a topic is available, the research list, items used up at the start, hourly progress, manufacturing requirements, topics opened by events, the alien building chain, and how OpenApoc differs. Starts with a summary |
| [game-sequence-spec.md](game-sequence-spec.md) | The whole campaign from launch to its end: the launcher and its videos, main menu and new game, the clock and every periodic step, funding, score, wages, organisations, bribes, recruits and market, city messages and their toggles, the screens that interrupt play, the city switch, the three ways a campaign ends with their screens and videos, music, and the CD files OpenApoc does not use. Ends with a numbered list of differences in OpenApoc |
| [organisations-spec.md](organisations-spec.md) | Companion of game-sequence-spec.md: the organisations' relations and their ripple, every cause of a relation change, bribes, settlements and alliances, the daily event planner and its events, the after-battle damage measure, vehicle purchases, police replacement, recruits, the market and the Mutant Alliance release |
| [hiring-and-ufo-recovery-spec.md](hiring-and-ufo-recovery-spec.md) | Hiring (fee, where recruits start, the taxi first), living quarters, every way staff die or leave (people on a building's road-terminal tile, walkers in destroyed tubes, base defence), UFO recovery (who can start it, Probe and Scout without a battle, the wreck window, what a win gives), and how OpenApoc compares |
| [screens-and-periodic-steps-spec.md](screens-and-periodic-steps-spec.md) | Companion of game-sequence-spec.md: how the city program draws text, the end, city switch and takeover screens, score category 7, healing, training and repair, and how music groups are chosen in the city and in battle |
| [music-spec.md](music-spec.md) | The original's music groups, how it changes group and picks tracks, and its alien, explosion and button sounds |
| [vanilla-gaps.md](vanilla-gaps.md) | What OpenApoc lacked to play like the original, across bases, the city, battle rules and effects, maps, agents, the Ufopaedia and the extracted data: the 30 most noticeable gaps ranked with the commit that fixed each, the rest by area, and the decisions. Full findings in [vanilla-audit/](vanilla-audit/), the second audit in [vanilla-audit/second-audit.md](vanilla-audit/second-audit.md) |
| [end-to-end-gaps.md](end-to-end-gaps.md) | What stood between New Game and the end of a campaign (2026-12-25), all fixed that day: crashes and hangs seen in headless campaign runs, a bug that can lose a battle's result, wave targets and base attacks, the firing timer and damage rules, engine bugs, smaller items, what was not covered |
| [wave-targets-spec.md](wave-targets-spec.md) | How each kind of UFO in an incursion wave picks its target (per-gate attack building, known X-COM bases, infiltration), what it does on arrival and when it leaves |
| [aim-and-cap-spec.md](aim-and-cap-spec.md) | The real-time firing timer and fire mode changes ("no shot"), and the cap of max health / 3 on hits to the limbs |
| [briefings-and-front-end-spec.md](briefings-and-front-end-spec.md) | Companion of game-sequence-spec.md: the 23 battle briefings and how the kind is chosen, the main and difficulty menus, the loading picture, the battle options, message and save screens, and the per-map palettes (unused) |
| [bases-spec.md](bases-spec.md) | Bases: facilities and their costs, the lab and workshop cap, stores and goods in transit, alien containment and its sizes, manufacturing when stores are full, buying a base, purchases and transfers, losing a base |
| [city-rules-spec.md](city-rules-spec.md) | The city outside the vehicle AI: fuel, beam weapons, base loss, investigate and raid refusals, the city damage score, the infiltration graph, tiles, workforce, crashes and wrecks, people and taxis, dimension gates, the Multi-Bomb, acceleration and the speed scale |
| [battle-rules-spec.md](battle-rules-spec.md) | Battle rules: aiming, the real-time fire rate, time unit costs and reserves, stamina, throwing, falls, lifts and jumps, cloaking, the motion scanner and their messages |
| [battle-behaviour-spec.md](battle-behaviour-spec.md) | The behaviour buttons (safe, cautious, aggressive) and turn-based reactions |
| [battle-vision-spec.md](battle-vision-spec.md) | How far a unit sees |
| [battle-end-spec.md](battle-end-spec.md) | How a battle ends: win and loss in each kind of battle, abort, unconscious agents, recovery of items and armour, the rating, promotions, relations after kills, reinforcements |
| [morale-spec.md](morale-spec.md) | Morale, panic and psionics in battle: wound and death losses, the break check, states and recovery, psionic attacks and the link, mind control, the Mind Shield, medal points |
| [wounds-spec.md](wounds-spec.md) | Fatal wounds, bleeding and the medikit |
| [entropy-spec.md](entropy-spec.md) | The Entropy enzyme: its gas, what it eats and in which order |
| [brainsucker-pod-spec.md](brainsucker-pod-spec.md) | Brainsucker pods and when they hatch |
| [alien-specials-spec.md](alien-specials-spec.md) | Multiworm births, the Popper, proximity mines and the Boomeroid |
| [explosions-and-hazards-spec.md](explosions-and-hazards-spec.md) | Explosions, fire, smoke, gas and terrain damage: the blast model and its delay, hazards and how they spread and hurt, destroyed items, falling parts and debris, body part numbers; with the original's bugs that are not copied |
| [battle-maps-spec.md](battle-maps-spec.md) | How a battle map is picked and built: sector placement, alien dimension fillers and closed edges, the base defence map, the Power Station map |
| [extracted-data-spec.md](extracted-data-spec.md) | The data tables whose extraction or patches were corrected: recruits, weapons, trails, equipment sets, damage rows, takeover tiers, base turrets, vehicle armour, doodads, the base minimap, and the tables that were checked and match |
| [ufopaedia-spec.md](ufopaedia-spec.md) | The Ufopaedia: sections, entry order and the stat pages |
| [agent-screens-spec.md](agent-screens-spec.md) | The service record, the assign screen and the equipment screen |
| [stage-commands-spec.md](stage-commands-spec.md) | How OpenApoc carries out queued screen changes, and the upstream regression that stopped a skirmish from starting |
| [openapoc-extras.md](openapoc-extras.md) | The options OpenApoc adds that change play: what each does, what the original does, the defaults (off in the fork) and the question to ask others about it |

## Plans

| File | Covers |
|---|---|
| [first-mission-plan.md](first-mission-plan.md) | Steps to make the first and later missions match the original: missing reverse engineering first, then city changes, then checks |
| [battle-ai-plan.md](battle-ai-plan.md) | Steps to replace OpenApoc's battle AI with the original's: the reverse engineering still needed (model inputs first), then implementation in order |
| [vehicle-ai-plan.md](vehicle-ai-plan.md) | Steps to replace OpenApoc's city vehicle AI with the original's: two decisions first (movement model, which original bugs to copy), then 14 implementation steps, then the Overspawn |
| [game-sequence-plan.md](game-sequence-plan.md) | Nine milestones to fix the 29 differences in game-sequence-spec.md, bugs first, each with the upstream PRs it produces, the reverse engineering it needs and its tests; six decisions agreed 2026-12-23 |
| [vanilla-plan.md](vanilla-plan.md) | Twelve milestones to close the gaps in vanilla-gaps.md, run as parallel lanes on the fork: check the original first, then one commit per rule or bug with its own spec and test; four decisions agreed 2026-12-24 (no copied bugs, extras off, the original's hazard models, upstream PRs held back) |
| [upstream-pr-candidates.md](upstream-pr-candidates.md) | Every fork change that could go upstream, mapped to its fork commits, cut into isolated PRs with their dependencies, while upstream PRs are held back |
| [upstream-pr-review.md](upstream-pr-review.md) | Other people's upstream pull requests (#1725 to #1816) checked against the fork on 2026-12-28: the bugs fixed and extras taken over from them, what was left out and why, and what was already covered |

## Tools

| File | Covers |
|---|---|
| [test-arenas.md](test-arenas.md) | The ground and vehicle combat arenas (Debug Menu, or `--Game.Arena` on the command line), the `data/arena.json` format, and OpenApoc details found while building them |
| [graphics-evaluation.md](graphics-evaluation.md) | How a frame was drawn by the OpenGL renderers (removed since), palettes, scaling, and what shader filters, high-DPI output and similar improvements would take |
| [sdl-gpu-renderer-plan.md](sdl-gpu-renderer-plan.md) | Plan for a renderer on SDL3's GPU API (Metal, Vulkan): the contract it must keep, its design, the regression safety net, phases with gates, risks |
| [renderers.md](renderers.md) | The `SDL_GPU` renderer (the OpenGL ones were removed on 2026-12-26): troubleshooting, scaling, full screen and resizing, filters, the shader tools and the GPU tests |
| [frame-interpolation-plan.md](frame-interpolation-plan.md) | Plan for smooth motion at 60, 120 Hz and above: why the frame rate is the game speed today, fixed 60 Hz updates with interpolated drawing, what is smoothed, tests, phases |

## Reverse engineering

[reverse-engineering/](reverse-engineering/README.md) explains how these specs are produced: workspace
setup from scratch, our tools, recipes that worked, pitfalls, and address maps of the city and battle
programs. Start there to continue the work.

## Known differences in OpenApoc

Found while writing the specs; not fixed yet unless marked **Fixed** (with the plan step from
[first-mission-plan.md](first-mission-plan.md)).

### Alien infestation (see first-infestation-spec.md)

- **Fixed (plan step 2.1, corrected 2026-12-02).** The first mission: the original seeds one
  building, picked after the first base among those whose owner is not hostile to X-COM, with
  1..difficulty/2+2 brainsuckers and 1..difficulty/2+3 anthropods, and its day-one detection boost
  gets it found within the hour. OpenApoc's seeding had the right idea but too few aliens (its
  upper bounds were exclusive and one too low: 1 brainsucker and 1 anthropod at the two easiest
  levels) and forced the first detection instead. `GameState::seedFirstAliens` now uses the
  original's counts. (An earlier fix removed the seeding altogether, wrongly.)
- **Fixed (plan step 2.2).** Infiltration target: the original picks, at spawn, a random building
  near the UFO's gate within an octagon (30 tiles along an axis, 20 diagonally) that is at least 10%
  intact, whoever owns it. OpenApoc picked within a diamond (|dx| + |dy| <= 30) and accepted any
  building with an intact tile; it now follows the original (`VehicleMission::pickInfiltrationTarget`,
  chosen right after the UFO leaves the gate). Remaining approximation: "10% intact" counts building
  tiles (`Building::isAtLeastTenPercentIntact`), where the original sums structure points. Attack
  and attack-base targets: **fixed** (2026-12-25, [wave-targets-spec.md](wave-targets-spec.md)).
- **Fixed (plan step 2.6).** Hourly movement: the original needs at least 3 aliens moving, uses one
  shared bonus roll for all species, picks among the first 15 intact buildings within +/-14 tiles,
  and gives the +20 bonus when the owner of the building the aliens leave is taken over or Allied
  (relation >= 75) with the aliens. OpenApoc moved groups of 1-2, rolled per species, used a
  diamond-shaped area without the intact check, and checked the target's owner (also at Friendly).
  `Building::alienMovement` and `Building::pickAlienMovementTarget` now follow the original.
- **Fixed (plan steps 2.5, 2.7).** Micronoids: the original turns them into brainsuckers at 20%
  per hour and spawns them as brainsuckers in battle. OpenApoc never changed them.
- **Fixed (plan step 2.5).** Queenspawn: in the original each lays one egg per hour. OpenApoc did
  not model it.
- **Fixed (plan step 2.1, code removed).** `GameState::startGame` building pick: the retry loop's
  give-up condition was inverted, so it never ended if it kept hitting hostile owners.
- **Fixed (plan step 2.3).** Infiltration deposit: the original adds the crew species by species,
  caps each count at 100 and runs movement after each species; OpenApoc added everything at once,
  uncapped, and ran movement once. On the player's base building the original deposits nothing
  and starts a base defence; OpenApoc deposited and then started the defence. Both now follow the
  original (`VehicleMission::depositAliens`). With nobody to defend it (nobody in the building, no
  agent in a craft parked there) the base is lost at once, as in the original
  (`Base::startDefence`).
- **Fixed (plan step 2.3).** Base defence started by a UFO: the original's attackers are the UFO
  type's deposit crew without eggs, chrysalises and queenspawn (10 aliens for a Scout), and the
  building's aliens are left alone. OpenApoc fought the building's whole alien count; it now passes
  the UFO's crew to the battle (`VehicleMission::getBaseAttackers`, `GameDefenseEvent::attackers`).
- Aliens moving into the player's base building: the original adds them and may mark the base as
  known to the aliens (`random(100) < 5 x moved`), which makes it a target for later attack UFOs.
  It never starts a base defence. **Base defence part fixed (plan step 2.6):** OpenApoc no longer
  starts a base defence (or destroys an empty base) on such a move. **Known flag fixed
  (2026-12-25):** such a move, and the after-battle move, may mark the base known
  (`Base::knownToAliens`).
- **Fixed (plan step 2.5).** Hourly order: the original grows aliens in every building, then moves
  them, and only while the human city is the one being played. OpenApoc moved first, then grew,
  building by building, in every city.
- **Fixed (plan step 2.5).** Growth within one hour: the original updates counts species by
  species as it goes, so a multiworm hatched from an egg can grow again in the same hour (down to
  chrysalis and its products). OpenApoc applied all changes at the end. Not copied: the original
  lets counts wrap past 255 here; OpenApoc's counts are ints.
- **Fixed (plan step 2.5).** Chrysalis growth roll: `random(100)` is 0..100 in the original; OpenApoc
  rolled 0..99 (popper odds 21/101 vs 20/100).
- **Fixed (plan step 2.7).** After a battle: the original never puts surviving or retreated aliens
  back anywhere, after any battle, and after a battle at a human-city building it moves every
  alien left there to one neighbouring building, whatever the result, and clears the building's
  detection state (`Building::moveAllAliensAway`). OpenApoc put survivors back into the building
  and retreated aliens into the closest building. The original also charges the owner 50 x D
  funds for the battle value D; that is applied too ([organisations-spec.md](organisations-spec.md)
  2, `Battle::exitBattle`).
- **Fixed (plan step 2.7).** Battle spawn from a building: the original converts micronoids,
  spawns species by species in its order while there are fewer than 60 units and 36 aliens, and
  leaves the rest in the building. OpenApoc emptied the building and spawned up to 36 in agent-type
  id order, losing the rest (`BattleMap::pickBattleAliens`). UFO crash battles still spawn their
  crew the old way.
- **Fixed (plan step 2.9).** Incursion timer after each attempt: original 24 h + `random(2820)` min
  + `random(3600)` s (24 to about 72 h); OpenApoc used 24 h + 0..72 h (24-96 h). The first timer
  already matched.
- **Fixed (plan step 2.9).** UFO data (checked with `reverse-engineering/tools/ufo_tables.py`, which
  now reports no difference). `ufo_mission_preference.xml` had no week 13 (it fell back to the
  week-20 mix) and 3 Infiltration + 3 Overspawn in week 14 where the original has 4 + 2.
  `ufo_incursions.xml` had 1 assault ship in I9 (original 2), 2 bombers in A5 (3), 3 fast attack
  escorts in A7 (2) and 2 probes in S8 (3), and tried wave 2 after waves 3 and 4; I3..I5 are now
  waves 2..4 in order. None of this affected weeks 1-3.
- **Fixed (plan step 2.8).** Organisation takeover: the original checks one organisation slot every
  5 minutes in the human city (each organisation every 5 hours) with
  `random(100) < infiltration - 100`, so nothing below 101 is taken over. OpenApoc checked every
  organisation every 125 minutes with `random(0..199) < infiltration`, taking organisations over
  well below 100 (`GameState::updateTakeOverCheck`, `Organisation::takeOver`). The effects of a
  takeover already matched (OpenApoc also sets `militarized`).
- **Fixed (plan step 2.4).** Detection of infested buildings (spec section 9). OpenApoc had its
  own rule: a per-species spotting roll (50% for a lone alien), forced detection for the first
  detection of a game and for player-owned buildings (with a base defence for a base building),
  double halving for relations, a 0..99 final roll, micronoid weight 1 and per-building timers.
  It now follows the original: `GameState::updateAlienDetection` examines the next 5 human-city
  buildings every 5 minutes and stops after a detection, `Building::getDetectionValue` and
  `Building::detect` apply the value, halving, reported-species and final-roll rules, and the
  extractor gives micronoids weight 0 (needs re-extraction). Remaining differences: the alert
  does not show the reported species (OpenApoc's alert screen has no field for it), and a
  building's `detected` flag now stays set until a battle there or until its aliens are gone,
  like the original's per-building state, instead of clearing when the 6-hour cooldown ends.

- **Fixed (2026-12-02, spec 7 "Battle set-up").** Building battles: the map size comes from the
  original's per-map table by unit count (non-civilians + civilians / 2: below 15, below 30,
  otherwise) instead of growing until there is room; guards come when either side's relation is
  <= -50 (OpenApoc: only the owner's, < -50); civilians follow the original's hour / size /
  function / unit-count rule instead of a random share of an average, whoever owns the building;
  raids set the owner's relation to -60 and bring no aliens and no civilians; units are deployed
  by the original's rules (placement groups, spawn types, entrance edges, the margin that keeps
  defenders away from the attacker's edge, occupied blocks) and units that find no spot are left
  out (lost, apart from X-COM agents, who stay where they were). Exterminating in an empty
  building still fights the guards when the owner is hostile. UFO crash crews now use the
  building rule (species order, 36 aliens, 60 units).
- **Fixed (2026-12-09, spec 7 "Standable").** Deployment used OpenApoc's "can stand" test, which
  counts the top of crates and other features as ground, so aliens could start on top of boxes.
  It now also applies the original's test: a floor and no feature in every tile under the unit
  (flyers may start where there is no ground at all).
- **Fixed (2026-12-02, spec 4).** "10% intact" uses the original's structure total (the value of
  the general scenery over the footprint, levels 0..9, computed at new game) instead of counting
  building tiles. The original's footprint includes x1 and y1, which OpenApoc's bounds already do;
  building centres now use the original's x0 + (x1 - x0) / 2 (OpenApoc's was one tile off for
  odd widths).
- **Fixed (2026-12-02, spec 12).** Difficulty: battle units the original creates (aliens, guards,
  civilians, map turrets, units spawned during a battle; not the Corporate Boss) get its stat and
  natural-armour scaling; infiltration rises by S / (42 - difficulty) without OpenApoc's extra
  subtraction of difficulty. Already matching: the empty-building penalty, the UFO equipment
  score gates.

Not fixed yet (also listed in the plan's Phase 3):

- OpenApoc has no overspawn alien type, so the original's species 12 is skipped wherever species are
  iterated (`AgentType::getAlienSpeciesOrder`). No first-mission rule involves overspawns.
- The alert screen does not show the species the detection reported.
- Attack waves (code 5) and the attack-base waves OpenApoc calls Subversion (code 8) pick targets
  as in the original (fixed 2026-12-25, [wave-targets-spec.md](wave-targets-spec.md)).
  The per-gate targets are saved, as in the original. Difference left: the hover point over the
  target is OpenApoc's.
- Alien UFO stock: OpenApoc uses the UFOs physically present in the alien city, the original a
  counter; a returning UFO goes back into the stock in both (vanilla-audit/second-audit.md C10).
- Battle deployment (`Battle::initialUnitSpawnOriginal`) follows the original, with these
  approximations:
  - the original's per-block neighbour lists are not extracted; blocks that touch are used;
  - the original's clearing of the walker flag on blocks without a walkable neighbour (TACP
    0xA4310) and its retry with another entrance edge for the player (0xA40B0) are not copied;
  - with more than four attacking sides the original also uses map corners; OpenApoc never has
    more than one;
  - if no X-COM unit fits, the original calls the battle off; OpenApoc falls back to its own
    placement.
  Base defence is placed as the original does too (fixed 2026-12-25): defenders in the base
  map's civilian blocks, attackers in its player blocks.
- Civilians in a building battle are counted and typed as the original does (class by the
  building's investment value, fixed 2026-12-25).
- Alien-dimension battles follow the original's participants (GOG 0xAEAB0) and the Spawning
  Chamber's egg and Queenspawn blocks (TACP 0xA4E20); the eggs and Queenspawn are never taken
  along as squadmates, because OpenApoc's alien squads are its own.

Open questions that still need reverse engineering are listed at the end of each spec.

### Battle AI (see battle-ai-spec.md)

Branch `feat/og-battle-ai` implements the original's AI (`BattleAIOriginal`, `BrainModel`): the
learned model read from `BRAIN0.DAT` / rebuilt from experiences, enemy memory, enemy groups, the
danger map, danger-weighted routes, the squad layer (11 actions) and the unit layer (12 actions),
grading and learning that carries over between battles and games. What still differs:

- **Item and psionic layers** (spec section 8) are implemented in `BattleAIOriginal::itemStep`
  and `psiStep`; OpenApoc's attack AI is reduced to the brainsucker's and popper's own attacks,
  and its weapon and gadget handling in `UnitAIVanilla::routine` is removed. AI sides fire
  automatically on their own turn-based turn too (`UnitAIDefault`), as the original's units do.
  Differences:
  - The pass values one unit per tick (not up to 100 items per tick); the speed factor (new speed
    / old speed for the item's weight) is left out; the space in use counts the equipment
    screen size of everything carried but armour, against the original's 38.
  - Which kinds use items is a list of OpenApoc agent types (spec section 8, "Who takes part").
  - Units whose agent type has no inventory (civilians; OpenApoc gives them no equipment
    slots) never use items. The original counts every human, civilians included; whether its
    civilians pick items up was not checked. Before this (fixed 2026-12-03) a civilian in the
    first mission walked to an item and failed to put it in a hand, which raised an error dialog.
  - Payload classes come from the damage type: smoke (smoke effect), gas (gas or fire block type),
    explosive (physical with a depletion rate); the quality factor uses OpenApoc's damage-type
    weapon table (see "Weapon tables" below).
  - Blast evaluation: the damage at a unit is damage - depletion x the largest axis distance in
    tiles (the original simulates the explosion, `0x7BCA0`, open); gas and fire skip a unit whose
    damage modifier gives 0 or less for it (armour is not looked at); enemies count only while
    the organisation sees them.
  - Best targets left out: the opening on the unit's route, the proximity mine on an enemy's
    path, and the boomeroid's open block below. Smoke is aimed one blast radius from the unit
    towards the nearest seen enemy; a proximity charge at a random tile of the block of the
    unit's order target.
  - Aiming error is 100 - OpenApoc's accuracy (as for the unit layer). Up to three ammo kinds are
    taken in the order of the weapon's ammo list.
  - A carried clip is an option only when it adds rounds or another ammo kind to a gun in hand
    (an original bug not copied: the original moves a useless full clip about and never uses its
    other items).
  - `UnitAIVanilla::routine` still reloads every gun that needs it and sets the turn-based
    reserve settings, as OpenApoc did; the original reloads only through the item layer.
  - Acting: an item goes into the right hand (the left when only it is free) with OpenApoc's
    `ensureItemInSlot`; hands are not swapped separately (command 7). Grenades are primed as
    OpenApoc's AI did before (impact, or boomeroid), not with a fuse for the distance. Taking an
    item from the ground or a squad member is instant once within 1 tile on the same level (TUs
    for a pick-up in turn-based), into a free hand the item fits, else the first place it fits
    (nothing is taken when there is none); the unit then resumes its order. Primed or falling
    items on the ground are not considered. Attacking an enemy's holder uses `canAttackUnit` /
    `startAttacking`.
  - Teleporter value: the walking time is OpenApoc's travel time to the order's target, without
    the recharge time taken off.
  - Teleporting follows the pre-release beta (battle-ai-beta-comparison.md), not the release:
    `teleportStep` runs every tick in both modes; every unit may jump except a squad member
    exploring, when the charge (less 64 for a squad member) covers the distance to where it is
    walking (its goto mission's target). It lands there or on the first free tile around it, by
    OpenApoc's teleport checks; the 8 directions are OpenApoc's order (the original's table was not
    read). For everyone, the player included, a jump uses charge equal to its distance in tiles
    (the beta's rule) instead of needing and emptying a full charge; the TU cost is OpenApoc's.
  - Psionics: chance is `getPsiChanceForEquipment` (OpenApoc's formula and checks), energy is the
    agent's psi energy; the cost and upkeep figures are the original's table. As in the
    pre-release beta, the psionic layer runs in turn-based play too, on the side's own turn (the
    release runs it in real time only).
- **Fire mode changes and OpenApoc's firing delay.** **Fixed (2026-12-25).** The original never
  touches a hand's fire timer on a mode change; the fork restarted it, so an AI unit cycling modes
  (actions 108/109) aimed and never fired (seen in the first mission, 2026-12-02). Timers now
  follow the original ([aim-and-cap-spec.md](aim-and-cap-spec.md) A). Fire mode buttons are one
  choice as in the original; a unit in cease fire does not raise its weapon at new enemies on its
  own; the fork's mouse (right click focus, left click continuous attack) and its 9-tick retry
  delay are kept.
- **Pause after an order**: as in the beta, a move or attack order starts a pause of
  (behaviour + 1) x 40 ticks during which the unit does not turn on its own (`UnitAIDefault`
  turning to an attacker, or to an enemy it cannot fire at). The release adds 20 ticks. Only the
  AI's own orders start it; the original pauses the player's units too, sets it only when the unit
  is in contact, and never lets a unit under individual control make those turns at all.
- **Morale**: the morale states and their moves follow the original
  ([morale-spec.md](morale-spec.md) 8); `UnitAILowMorale` only fires between morale checks.
  OpenApoc's movement AI (patrols, cover, fallback, pursuit, retreat) is removed.
- **Per-battle AI state is saved** with a battle, as the original's tactical save does
  (2026-12-25, [battle-ai-spec.md](battle-ai-spec.md) "Saving in a battle"); the block graph and
  any pass under way are rebuilt on load.
- **What the AI learns persists**, as in the pre-release beta and as the manual describes (players
  exchanging AI files): experiences and weapon tables live in `experiences.txt` and `weapons.txt`
  in the battle AI directory (option `Game.BattleAI.Directory`, default `./battleai`), are read
  when a battle starts and written when it ends. They are not in saved games, and a new game does
  not reset them (the release copies the factory files at a new game and keeps them per save).
  Without the files the factory `EXPER0.DAT` / `BRAIN0.DAT` are used. The files are OpenApoc's
  own text format, not the original's `EXPERIEN.DAT` / `WEAPEXP.DAT`.
- **Weapon tables** are keyed by damage type instead of the original's 44 weapon types (OpenApoc's
  projectiles do not carry their weapon), armour classes come from the armour value (worn armour
  1..15 by value / 10, natural armour 16..20), target classes from a hash of the damage modifier;
  they start at 50 everywhere, where the factory `WEAPEXP0.DAT` differs from 50 in 63 entries.
- **Blocks and distances**: OpenApoc's line-of-sight blocks and link costs are its own; link costs
  are halved to approximate the original's distance figure. The route's per-block weight and
  slope term are left out, and the danger weight is 100 (the original's is a scenario value that
  is not identified). Danger spreads to blocks within 16 tiles without the original's visibility
  test.
- **Moves**: the formation move is OpenApoc's group move; the routed move sends each member
  straight to the target with OpenApoc's path-finding; the spread move uses rings of 1 tile per 8
  members. "Move into range" does not check line of sight to the enemy; "step out of sight" picks
  the neighbouring block farthest from the enemy rather than a random tile hidden from it.
- **Intercept** (actions 9, 10) is a simplified version of the original's simulation: blocks the
  squad reaches before the enemies could, coverage = such blocks / blocks the enemies can reach.
- **Row 1 of unit orders** is graded by damage like row 0, not by the original's travel-time
  measure; the game-speed factor in the give-up chance is 1. The short stage list is not used, as
  in the beta (the release uses it in battles in alien-owned buildings, i.e. the Alien Dimension:
  no withdraw or intercept there); the give-up check is skipped in those battles, as in both
  builds (battle-ai-beta-comparison.md).
- **Turn-based**: each squad and unit decides once per turn; running orders are re-issued at the
  start of the side's turn.
- **Time**: the AI counts the original's ticks as 4 OpenApoc ticks (36 per second).
- **Unit figures**: speed (+0x100) is `getActualSpeedValue()`; max health and health are the
  agent's health stats; the aiming error (input 11, move into range) is 100 - the weapon's
  accuracy, not the original's `0x63C90` formula; the counters +0x286 / +0x287 are taken to be
  hits made and hits taken (spec says "very likely"); morale for the give-up chance is the agent's
  morale stat.
- **Who takes part**: units count as active when alive, conscious, not retreated and with normal
  morale (panicking or berserk units are left to OpenApoc's low-morale AI, as +0x7C keeps them out
  of the original's AI). The AI runs for every side but the player's
  (in hotseat only for civilians), like OpenApoc's AI before it.
- **Squads**: only the squad number is used; the original's second squad number (+0x412, swapped
  evaluations, "change squad" commands) is not implemented (spec open question 4). Lone units
  join the nearest squad by distance to its first member, not the squad centre.
- **Enemy memory**: the movement figure is the unit's speed while it moves and 0 when it stands
  (the original copies its current movement value +0xF8). Noise is checked every 9 ticks from
  units that are moving or attacking (no separate projectile-origin noise), and idle listeners do
  not turn towards it. Bodies are known dead when the death happens on a tile the organisation
  sees, not by the original's later 1200-unit sighting check.
- **Enemy groups**: two entries may merge when their levels differ by at most 1.5, instead of the
  original's same-level-or-`0x4C5C0` test.
- **Danger map**: kept per organisation, not per side through the original's organisation-to-side
  table; one organisation's map is recomputed in full every 60 ticks instead of one unit per tick;
  a flood's share is value / blocks covered (the original's extra count divisor is not
  identified). The block graph is rebuilt every 10 seconds.
- **Unit layer**: with no enemy group known the unit does nothing (the original's "stand by",
  `0x91410`, is not analysed); the order state +0x475 is not modelled. Orders that do not move get
  a deadline of 1 second (36 ticks), an OpenApoc choice so the unit is not re-scored every tick.
- **Fixed routine**: brainsuckers skip targets that already carry one or are immune
  (`immuneToBrainsuckers`), not by the original's +0x2A / `0x6BEE0` tests; hyperworms do not skip
  units with +0x2BD set (not identified); a running squad order's deadline is not extended.
- **Action 11** always moves when the slowest member is outside the centre block (the original's
  "no move" case for long routes depends on an unidentified scenario value).
- **Grading**: knocking out or killing a unit adds its max health to the attacker's squad order
  (the original adds the victim's health at that moment). Graded experiences are kept in memory and
  written to the battle AI directory when the battle ends, instead of being appended to a file
  every 500 ticks; quitting the game during a battle loses them. The model is marked for
  rebuilding after every battle that graded anything (the original also requires single player
  and no `DEMO` switch); the rebuild itself runs at the start of the next battle.
- **Fire mode values** (0 no shot, 1 auto, 2 snap, 3 aimed) are confirmed by the panel's buttons
  ([aim-and-cap-spec.md](aim-and-cap-spec.md) A.6).
- **Repeatability**: with a fixed seed (`tests/test_battle_ai.cpp`) two runs of the same raid still
  differ (number of decisions, item actions, units moved). The AI's own containers are ordered by
  id, so the cause is elsewhere in the battle code (not investigated); it makes a given fight hard
  to replay exactly.

### Damage (see damage-spec.md)

- **Fixed (2026-12-03).** Worn armour now wears on every hit (`damage x 3 / armour value`), not
  only on hits that get through. Before, a soldier in full Megapol armour could not be hurt by the
  Megapol laser sniper gun or the M4000, so a brainsucked soldier left the first mission
  unwinnable.
- **Fixed (2026-12-25).** The unit's own damage modifier after armour, natural armour wear, the
  max health / 3 limb cap and one wound per part from hits
  ([aim-and-cap-spec.md](aim-and-cap-spec.md) B, D). Still different: shield collapse (on
  purpose). See the spec's "Comparison with OpenApoc".

### City view (see city-view-spec.md)

- **Fixed (2026-12-03).** Vehicle selection brackets: OpenApoc sized them from the vehicle's voxel
  size, much bigger than the vehicle. They now hug the drawn sprite, as in the original (its PCK
  clip rectangle grown by one pixel, corners 5 pixels in).
- **Fixed (2026-12-03).** Camera follow: the original starts in the mode that centres on the
  selected vehicle; OpenApoc's follow started off. It now starts on.
- **Fixed (2026-12-03).** A followed vehicle shook by a pixel in some directions, because OpenApoc
  drew city objects at fractional screen positions. They are now drawn in whole pixels, as in the
  original.
- Still different: the camera mode is not saved, and target brackets are drawn for every selected
  vehicle's target. See the spec's section 3.

### Vehicle AI (see vehicle-ai-spec.md)

Phases 2 and 3 of [vehicle-ai-plan.md](vehicle-ai-plan.md) are done (steps 1-18, see its
"Progress"). Aliens with nothing to do wander as the original's default flight does (around their
position within the wave slot's radius, kept to the map's edge, a ring or the centre) until their
legs run out, instead of leaving at once. Overspawn waves drop the Overspawn (vehicle type 33, a
walker drawn from its own animation): it walks on the ground to the foot of a building, smashes its
way in tile by tile and moves on to the next building when one is brought down. Every vehicle now carries one
of the original's 15 behaviour profiles, set as the original sets it (attack-mode buttons, type
default, organisation purchases, UFO waves), and picks its target the original's way every half
second: the ordered vehicle, the best-scored hostile within the profile's detection range, or only
its last attacker; parked Megapol vehicles scramble (only Megapol's parked vehicles decide, as in
the original). Profiles that chase (organisation fighters, UFO escorts) pursue their target above
their standing order; attack orders fly to the target's tile; each vehicle sets its speed as the
original does (matching the target's around the keep distance, 2/3 of top speed with no target);
vehicles keep their distance from threats and from the target they attack by re-planning towards
the best of 8 points 4-5 tiles away (road vehicles along the roads), with the original's
exceptions (X-COM heading home or for a gate, weapons not yet bearing on the target) and damaged
aliens fleeing from every hostile nearby. Under fire from a type their profile evades (every
type but for Aggressive), moving vehicles jink among their 5 best next steps at 2/3 to full
speed, as the original does; OpenApoc's per-projectile dodge rolls are gone. Each weapon picks its
own target as the original's do: building missions split their fire between the building (a
random solid part) and the target vehicle, the Stasis Bomb Launcher never fires at buildings,
only the aliens ignore firing arcs (guided weapons no longer fire outside theirs), and reloads
vary between half and one and a half times the delay. Organisation vehicles that run dry go
home to one of their buildings as Evasive, and chasers with no usable weapon turn Evasive; X-COM
gets the "weapon out of ammo" message. Aim follows the original's spread: worse at speed, better
stopped, seven times worse at a cloaked target, with targeting modules combined as
p1 + p2 / 2 + p3 / 3; the cloak returns half a second after firing; stasis lasts one second
and does not add up. Below the profile's retreat health (75 / 50 / 25 / 15% for X-COM's
Evasive / Defensive / Standard / Aggressive, the wave slot's 10-50% for UFOs) a vehicle gives up
and flies at top speed from then on: X-COM craft in the human city are sent home with "returning
to base as damaged" (again at every decision while the health stays low), UFOs head for the
nearest gate, organisations fight on. Attack UFOs circle their target building 0-4 tiles outside
it and leave after the wave slot's number of passes (9-12 in attack waves). A vehicle with a
teleporter that loses more than 15% of its health in half a second jumps up to 25 tiles away.
A building hit by a hostile launches its owner's parked flyers (per type, the stock divided over
the owner's buildings, at most 5) as fighters that hunt within 15 tiles and then return; X-COM's
bases never launch by themselves. Organisation vehicle raids send two armed flyers that circle
the target ten times and go home.
Taxis, transports,
civilian cars and the Blazer bike act Evasive, the original's default for them.
No group-mode shared target (OpenApoc has no group leader). Speed changes follow the original's
acceleration (`Vehicle::updateSpeed`). Road vehicles keep behind the one ahead going the same way:
they slow to its speed, creep up behind it when it stops and wait at the edge of their tile
(`Vehicle::updateTraffic`, [city-rules-spec.md](city-rules-spec.md) 15; OpenApoc's cars drove through
one another). Not copied yet: the original's lanes, junction give-way and turn speed limits. An
attacking road vehicle that is not re-planning stops at the keep
distance and faces its target (OpenApoc's). Point defence picks the
nearest hostile guided missile at each decision and fires half its flight time ahead, with the
original's coarse scatter.

OpenApoc-only: turbo (the 5-minute speed) is still blocked by any fight or shot that involves
X-COM or the aliens, but not by fights between organisations, which the original's AI makes
frequent (Megapol chasing gang vehicles); those fights advance coarsely during a turbo jump.

Deliberate differences, kept on purpose (decision 2 in [vehicle-ai-plan.md](vehicle-ai-plan.md)):
the original's point defence only targets allied missiles, OpenApoc's targets hostile ones; the
original's targeting modules add scatter (no module means no scatter), OpenApoc's will reduce it
as the equipment screen shows. Full table in the spec's "Comparison with OpenApoc".

### Game sequence (see game-sequence-spec.md)

Found on 2026-12-23; the spec's last section lists them, most important first. Fixed (milestones
1-3 of [game-sequence-plan.md](game-sequence-plan.md)): the funding tiers, the stopped-funding
texts, the bribe relation, the no-containment Destroy loop, the takeover notification throw, the
missing weekly finance screen; the bad debts defeat, both end screens and videos, score category 7;
the weekly funding order and the new game. Milestone 4: the alien dimension's day model (each
date's alien part first, then the whole date in the human city), gates moved per incursion, and
the city switch screens. Milestone 5: the message log, toggles, texts and the damage, fuel and rearm
messages. Milestone 6: healing, training and repair. Milestone 7: the organisations' relations,
bribes, events, purchases, police, recruits, market and after-battle costs. Milestone 8: the
takeover screen, the battle briefings, the menus, the loading picture and the battle's own screens.
Milestone 9: the music groups and track choice, and the alien cries, the Stun Grapple and button
sounds. All nine milestones are done; what is left is listed in game-sequence-plan.md.

Deliberate differences (plan decision 2): the score screen shows the alien buildings destroyed row,
which the original hides.

### Research tree (see research-spec.md)

The 16 differences found on 2026-12-23 are fixed (5d072486): the table's "any" and "never" rules,
the bigger disruptor beams accepted, equipment used up and remains (with the Multiworm's four
Hyperworms) given when a scientist starts work, alien building research paired by function,
Probe and Scout wrecks and lost UFO battles no longer opening the alien craft topics, The Alien
Life Cycle and Advanced Biochemistry Lab needs, Dimension Shifter research and manufacture,
Overspawn Autopsy opened by destroying the Overspawn, both Dimension Missile topics needed to
make them, no research in the alien dimension, and wounded scientists not working. Still to
compare, outside the research tree: the per-item "unknown" flags. (The other hourly work the
original skips in the alien dimension is now in game-sequence-spec.md, section 4, with the day
loop that plays the human city's date in full afterwards.)

### Combat experience (see combat-experience-spec.md)

- See the spec's "Comparison with OpenApoc" section (`BattleUnit::processExperience`).

### Vanilla plan (see vanilla-gaps.md and vanilla-plan.md)

The 30 ranked gaps of the 2026-12-24 audit and the second audit's items are fixed on the fork;
vanilla-gaps.md gives the commit for each. OpenApoc's extras that change play are off by default
and listed in [openapoc-extras.md](openapoc-extras.md). What still differs from the original, on
purpose:

**The original's bugs, not copied** (decision 1; each spec gives the original's behaviour so it
can be discussed):

- City: a hit that breaks a craft's shield carries on with only the excess (the original lets the
  whole hit through); the Dimension Shifter grants gate passage (it does nothing in the original).
  [city-rules-spec.md](city-rules-spec.md).
- Battle: a hit that breaks a unit's shields carries on with only what is left over (the original
  lets the whole hit through). [damage-spec.md](damage-spec.md).
- Bases: the original's tables of 80 vehicles and 256 cargo entries are not a limit; stale cargo
  entries, the slot 86 overwrite and the Airtrans dropping specimens are not copied.
  [bases-spec.md](bases-spec.md).
- Battle end: when both sides are down the battle is a loss (the original can wait for ever); a
  reinforcement whose pad is taken uses the next free pad, as OpenApoc allows one unit a tile.
  [battle-end-spec.md](battle-end-spec.md).
- Explosions and hazards: the original bugs listed in section 7 of
  [explosions-and-hazards-spec.md](explosions-and-hazards-spec.md), among them stray shots from a
  destroyed clip leaning one way (OpenApoc centres them) and the turn-based flicker reseeding the
  game's random numbers while drawing.
- Battle maps: the map generator's double weight on the first candidate sector.
- Framework: stage commands queued while other stage commands run are carried out (upstream
  240bb71f dropped them, so a skirmish never left the equip screen); not an original rule, an
  OpenApoc regression, fixed in 2065fddf. [stage-commands-spec.md](stage-commands-spec.md).
  [battle-maps-spec.md](battle-maps-spec.md).
- City: an agent whose destination is cut off from a large part of the tube network calls a taxi
  (the original can wander for ever); an agent that enters its destination by the footprint rule
  finishes its mission normally (the original skips the investigation arrival check on that
  path). [city-rules-spec.md](city-rules-spec.md).
- City, top time speed: the original also puts flyers with a location order straight onto
  their goal, puts X-COM craft bound for a wreck above it and cuts wreck timers; OpenApoc plays
  those out over the leap instead, which ends the same way ([city-rules-spec.md](city-rules-spec.md)
  section 10).
- Battle: the turn-based motion scanner's centre, one tile off in the original.
  [battle-rules-spec.md](battle-rules-spec.md).
- Found on 2026-12-25: the attack waves' best score carried from one gate to the next
  ([wave-targets-spec.md](wave-targets-spec.md) 3.1); a craft picking a landing pad with
  something built over it and hovering beside it ([city-rules-spec.md](city-rules-spec.md) 14);
  speed experience lost to a working copy that is never saved
  ([combat-experience-spec.md](combat-experience-spec.md)); the stretched multiworm's hit shape
  one eighth of a turn off its facing, and a reveal ray revealing a feature's tile only in some
  directions ([battle-vision-spec.md](battle-vision-spec.md) 4, 5); the 2x2 starting facility
  test with no bounds check ([bases-spec.md](bases-spec.md) 8).

**Kept from OpenApoc:**

- Units of the original's body kind 2 have a sixth body part that OpenApoc does not model; only
  the Multiworm is affected, slightly ([explosions-and-hazards-spec.md](explosions-and-hazards-spec.md) 4.4).
- Behaviour and cover ([battle-behaviour-spec.md](battle-behaviour-spec.md) sections 2-6): OpenApoc
  keeps no record of who last shot at a unit, who it last saw, the under-fire flags or the order
  pause, so those target score bonuses are left out; a cover move keeps the unit's pace (OpenApoc
  has one pace setting); an explosive's reach for the line-of-fire check is damage / depletion
  rather than the original's fill through the map; cover tiles are worked out when needed rather
  than in a background cycle; stance changes and order following stay with OpenApoc's missions.
- Found on 2026-12-25 ([battle-vision-spec.md](battle-vision-spec.md) 4, 5): a multiworm or
  chrysalis is aimed at at its full height (with the stance height the aim point fell into the
  floor). The map reveal now runs as in the original: every 1.5 s and for the player only (fixed
  2026-12-26, section 6.5).
- Autosave (`OpenApoc.NewFeature.Autosave`, off by default): the original has none
  ([openapoc-extras.md](openapoc-extras.md)).
- Two unused fields stay in saves: `BattleUnit::moraleStateTicksRemaining` and
  `AgentType::spreadHazardMinPower` / `spreadHazardMaxPower`.
