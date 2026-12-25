# Plan: make the campaign run like the original, from launch to the end

An implementation plan built on [game-sequence-spec.md](game-sequence-spec.md). Follow the rules
in [reverse-engineering/README.md](reverse-engineering/README.md): code is written only from the
specs in this directory.

Written 2026-12-23 (fork `master` @ `3bc43d34`). Numbers in brackets, like [5], are the
spec's "Differences in OpenApoc"; "s4" means spec section 4.

## Where we stand

OpenApoc already has most of the machinery: the clock with its hourly, daily and weekly steps,
the organisations' building economy, the funding and score screens, message toggles and the
notification pop-up, the dimension switch, victory and defeat events, and the intro video. What
differs is how much of the original each piece reproduces:

- The campaign ends wrongly: one of the two defeats is missing, and there are no end screens or
  videos.
- The money is wrong. The funding tiers are broken, the grant timing is off, and the extra
  week at new game hands out free money.
- The human city keeps running its daily and weekly work while X-COM is in the alien dimension.
- Messages, screens, music and organisations are close but differ in many details.

Upstream (`OpenApoc/OpenApoc` @ `f2c6c5e7`) has the same code in every one of these places. The
bugs [5], [6], [10], [21] and [23] are all upstream as well. So almost every milestone can go
upstream, except the parts that sit on code only the fork has (noted per milestone).

## Decisions (agreed 2026-12-23)

The user agreed to all six recommendations: no "classic rules" option, because OpenApoc's own
rules in these areas are simply wrong.

1. **Follow the original's rules, with no toggles.** This changes game balance in places:
   healing and training once a day, the bribe and purchase economy, recruit pools. The
   alternative would be a "classic rules" option per area. Recommended: no options, as with the
   research and AI work.
2. **The original's bugs that are not copied:**
   - Toggle 12, "not enough ammo to rearm", is never used in the original. Both rearm messages
     post as toggle 11 there. OpenApoc keeps toggle 12 for the shortage.
   - Score category 7 counts in every total but is hidden on the original's score screen
     (its flag is never set). OpenApoc shows the row, since it affects the totals the player
     sees.
   - "There has been an explosion." is not added; its trigger is unreachable.

   All three are listed in [README.md](README.md) as deliberate differences.
3. **OpenApoc's extras stay, but stop pausing by default:**
   - Kept as they are: the cargo expiry and seizure messages, vehicle recovered or scrapped, and
     the arenas.
   - The five extra toggles (agent died, agent arrived, transfer, recovery, base destroyed) keep
     their messages and options, but default to off, so a new install pauses exactly where the
     original does [17].
4. **Where texts come from:**
   - Short texts (messages, screen titles, the three end texts) are written in the code with
     `tr()`, as OpenApoc already does for "UFO spotted." and the like.
   - Long texts (the battle briefings) are read from the battle program by the extractor, like
     the other tables taken from the executables, rather than typed into the repository.
5. **Saves:** new state goes into `GameState` and the serialisation XML with defaults, so old
   saves load. Examples: the message log's dates, funding state, per-organisation bribe checks,
   police counters, healing progress. Rules data changes reach new games only (saves are full
   state).
6. **Upstream PRs:**
   - Each milestone ends with one or more small upstream PRs. Upstream has been merging small
     focused fixes within days, while our large PRs (#1738, #1740) wait. So bug fixes go first and
     on their own, and features are split by area.
   - Each PR branches from `upstream/master` and carries the spec sections it implements in
     `doc/game-sequence-spec.md`, without fork references. It has no AI attribution, follows the
     description pattern of #1787 and has a test that fails without the change.
   - The first one adds the spec file; later ones update it.
   - Code that needs fork-only parts (the original battle and vehicle AI, the Overspawn, the
     translation removal) stays out, and the PR says how it would plug in.
   - A PR that needs an open one (#1738, #1787) waits for it or is stacked on it, and says so.

## Ground rules

- **Branches and commits:**
  - One fork branch per milestone (`feat/og-sequence-*`), one commit per rule, merged to fork
    `master` when the milestone's checks pass.
  - Upstream branches are `pr/og-*` or `fix/*`, in their own worktree
    (`/Volumes/DATA/Projects/OpenApoc-pr-*`, with a `build/`).
- **Units:** ticks are converted in one helper (original 36 per second, OpenApoc 144). The
  original's `random(n)` is inclusive (`randBoundsInclusive(rng, 0, n)`).
- **Original data:** tables from the executable are extracted with their file offsets (as the
  research and AI profile tables are), never typed in. For example: the alien building scores,
  the market tables, the organisation purchase shares and caps, the briefing texts.
- **After each step:**
  - Update the spec's "Differences in OpenApoc" (mark **Fixed** with the commit) and
    [README.md](README.md) "Known differences".
  - Check formatting with clang-format 21, then build and run `ctest`.
- **Checks:**
  - **Unit tests** in `tests/` for every rule with numbers: tiers, thresholds, formulas, order of
    steps.
  - **Screen checks** with the in-game screenshot hooks (screen capture from the OS comes out
    black).
  - **A long city run** on turbo for the timing steps, with a debug log of each periodic step.

## Milestone 1: bugs (quick upstream wins)

No reverse engineering needed. Each fix is its own commit and its own upstream PR.

1. **Funding tiers [5].**
   - The fix: pick the tier by the highest threshold reached in either direction, whatever the
     order of `weekly_rating_rules` (sort a copy: negatives ascending, positives descending, first
     match wins).
   - Test: scores -2000, -1000, -500, -1, 0, 401, 900, 2000, 4000, 7000, 13000 give -F/4,
     -F/5, -F/10, -F/15, 0, +F/20, +F/16, +F/12, +F/8, +F/5, +F/4.
2. **Stopped-funding texts [6].**
   - Show the screen with the hostility or abysmal-performance text in the week funding stops
     (s5.1 step 5).
   - Close it at once only in the weeks after that, and reset the week score in both cases.
3. **Bribe relation [10].**
   - `signTreatyWith`: a negative relation becomes 0 and a positive one goes up by 25, capped at
     100 (s5.5).
   - Alliance (`forceAlliance`) stays 100.
4. **No-containment "Destroy" [23].**
   - Advance the iterator for items that are not aliens.
   - Capture the cargo by value, not by reference to a local.
5. **Takeover notification [21, the throw].**
   - Give `AlienTakeover` an entry in `GameEvent::optionsMap`, or make `NotificationScreen` treat
     a missing entry as "always show".
   - Test: a takeover event pushes and resumes without throwing.

**Upstream:**
- Five PRs:
  - `fix/funding-tiers`
  - `fix/funding-terminated-screen`
  - `fix/bribe-relation`
  - `fix/no-containment-destroy`
  - `fix/takeover-notification`
- All apply to `upstream/master` as they are.
- The first also adds `doc/game-sequence-spec.md` (sections 5.1 and 5.5 at least, or the whole
  file).

## Milestone 2: the end of the campaign [1]-[4]

1. **Score category 7 [4].**
   - Add "Alien buildings destroyed" to `GameScore`, with its score per building function
     extracted from the city program (data at `0x1304D8`, 10 x i32).
   - A won alien building battle adds it (s5.3).
   - Shown on the score screen (decision 2); counted in the weekly and final totals.
   - Test: winning in each function adds its value.
2. **Bad debts defeat [1].**
   - At the end of the weekly step, after wages and upkeep: X-COM's balance below -5,000 raises
     `GameLost` with reason "bad debts".
   - `GameLost` gets a reason field; the last base lost becomes the other reason.
   - Test: balance -5,001 after overheads ends the game; -5,000 does not; a mid-week negative
     balance does not.
3. **End screens [2].**
   - A new `EndGameScreen` for each outcome:
     - defeat: background `xcom3/ufodata/lose.pcx`, title "X-COM IS DEFEATED";
     - victory: background `xcom3/ufodata/win.pcx`, title "THE ALIENS ARE DEFEATED".
   - Each shows the date, "Final Score>" (the sum of every category's total) and the reason text
     (s9).
   - It closes on a click, Enter or Escape.
   - It replaces the two MessageBoxes in `cityview.cpp`, and is raised after the battle for a
     victory.
   - Layout: measure the original's text positions on the two pictures (screenshots of the
     original, or the coordinates passed to the text routine in `0x60C80` / `0x60F50`).
4. **End videos [3].**
   - After the end screen, `VideoScreen` with `SMK:xcom3/smk/lose1.smk` or
     `SMK:xcom3/smk/wingame2.smk`, then `MainMenu`.
   - The Skip Intro option does not skip these.
5. **Spec bookkeeping.** Mark [1]-[4] fixed.

**Upstream:**
- One PR, `pr/og-game-end`: steps 1-4 with tests and spec section 9.
- Upstream has the same `GameWon`/`GameLost` code and the same victory trigger, so it applies
  cleanly.

## Milestone 3: funding, score timing and the new game [7], [8]

1. **Weekly order** (s5.1): grant paid first, in full; building economy; assessment; wages and
   upkeep; funding screen; finance screen; bad debts check (from milestone 2).
2. **Assessment:**
   - The government's funds cap next week's grant (G = government balance / 2; G <= 0 gives 0).
   - The government pays the new grant at assessment.
   - When funding stops, this week's grant is taken back.
   - "Poor state of government finances" is shown with the cut.
3. **Funding stop:**
   - The total score before this week below -2400, or the government hostile (relation < -50).
   - The Senate attitude adds nothing (s5.1).
4. **Score roll-over.**
   - On Mondays each category's week value moves into its total.
   - The score screen shows every day, on Mondays after the funding and finance screens.
   - It replaces the `DailyReport` Monday skip.
5. **Upkeep only for finished facilities** (s5.2).
6. **New game [8]:**
   - `startGame` no longer runs the funding step. It keeps what the original runs (two rounds of
     UFO production, the organisation purchase step, the market) and raises no weekly report.
   - Careful: upstream #1786 (merged) and the fork's alien work depend on the UFO production at
     game start; keep `updateUfoGrowth(gameStart)` as it is.
7. **Small new-game details** (s3):
   - The welcome line goes into the message log.
   - The game starts at slow speed, not paused. Drop `DEBUG_START_PAUSE`.
8. **Tests:**
   - one week of a fresh game: balance and grant by difficulty, against the order above;
   - a hostile government stops funding and takes the grant back;
   - total score -2401 stops it;
   - no grant is paid at new game.

**Upstream:**
- One PR, `pr/og-weekly-funding`, after milestone 1's tier fix is merged, or stacked on it.
- The new-game part touches `startGame`, which #1786 also changed. Rebase on
  `upstream/master`.

## Milestone 4: the alien dimension [9], [20]

1. **What stops in the alien dimension.** Everything periodic stops while the current city is
   the alien dimension (s4):
   - the 5-minute work, except fuel;
   - the hourly work: repair, organisation infiltration, healing and training (research and
     growth already stop);
   - the daily and weekly work.

   The date still moves on. Reaching midnight there only advances the day; the skipped days are
   not run later. That is the original's rule, so the economy simply pauses.
2. **Gates.** The original moves the human city's gates every time an incursion is launched, not
   weekly (s4). Move `City::weeklyLoop`'s gate step into `GameState::invasion`.
3. **City switch screens [20].**
   - Going to the alien dimension: `ENTDIM.PCX` with "Switching to Alien Dimension".
   - Coming back: `RETDIM.PCX` with "Returning to city".
   - Either way, slow speed after it.
   - Raised where `CityView` switches city (`cityview.cpp:2136-2193`).
4. **Reverse engineering, small:**
   - the exact text lines and their position on the two screens (`0x6E080`);
   - confirm the switch rules match the day loop `0x105D0`.
5. **Tests:**
   - a week spent in the alien dimension leaves the funds, score, relations and recruit pool
     unchanged;
   - gates move once per incursion.

**Upstream:**
- One PR, `pr/og-alien-dimension-pause`.
- Upstream does not freeze the other city the way the fork does, and its labs keep working there
  until #1787 is merged. So this PR waits for #1787, or is stacked on it.
- Growth gating comes from #1738. Without it, the PR gates growth itself.

## Milestone 5: city messages [15]-[19], [16]

1. **Message log (s6):**
   - Keep 120 lines with date, time, city and either a tile or a vehicle to follow; split long
     texts.
   - The history lists the current city's lines with day and time.
   - "Go to" and "Center on message" pause on a tile and follow a vehicle.
   - "Center on message" uses the line the ticker shows.
   - The log is saved, with defaults for old saves.
2. **Toggles (s6, decision 3):**
   - The 15 original types map onto OpenApoc's events.
   - "Out of fuel" uses the "vehicle destroyed" toggle.
   - The illegal flyer message drops ultra speed to fast.
   - Type-0 messages never pause.
   - The five extra toggles default to off.
3. **Missing messages [15]:**
   - Vehicle lightly, moderately and heavily damaged: X-COM craft health falling below
     maximum - 1, 1/2 and 1/4 of the type's maximum. Each band fires once until the craft is
     repaired above it.
   - Vehicle repaired: from milestone 6's repair step.
   - Agent(s) rearmed: once per base per 5 minutes when clips were refilled. This needs the
     rearm step itself: agents at a base refill weapons from its stores. OpenApoc has none; only
     vehicles rearm (`gamestate.cpp:1390`), so add it to the 5-minute step.
4. **Fuel [16]:**
   - Low fuel when one step of fuel is left. The step is the craft's weight / 50 per 5 minutes
     (corrected 2026-12-24; city-rules-spec.md 1).
   - The craft is then ordered home.
   - The launch check refuses an order that would leave it with too little fuel.
   - Out of fuel destroys it, as now, under the destroyed toggle.
5. **Texts [18]:**
   - Use the original's forms: `v destroyed by s`, the collapse form, `v: Weapon out of ammo: w`,
     `v: Vehicle rearmed`, `v: Vehicle refuelled`, the cargo forms with "Supplier:", and the
     two-space separators.
   - The base-destroyed lines without the base name.
   - "Unit killed: a".
   - "Building under attack" only for craft on an attack order, against an owner already hostile,
     with the 1,080-tick cooldown, in the human city.
6. **Live alien spotted:** after the alert screen, the speed is slow if units were sent and
   paused otherwise (s6).
7. **Tests:**
   - message text per event;
   - which events pause with default options;
   - damage bands fire once;
   - log split and save round trip;
   - a low-fuel craft goes home.

**Upstream:**
- Two PRs:
  - `pr/og-city-messages`: steps 1, 2, 5, 6.
  - `pr/og-vehicle-messages`: steps 3 and 4.
- Low fuel sending the craft home uses a plain "go home" mission, which upstream has. No
  fork-only parts.

## Milestone 6: periodic steps and agents [14]

1. **Healing and training (s4):**
   - Every 30 minutes each base counts medical, training and psi capacity, and adds
     min(10, 10 x capacity / occupants) progress to each agent there, twice.
   - Daily: health += healing progress / 48 (capped), progress reset.
   - Training: at 160 progress, one set of random stat rises, then reset.
2. **Reverse engineering, small:**
   - the exact stat rolls for physical and psi training in `0x6C020`;
   - who counts as an occupant in `0x6BD50` / `0x6BEC0` (wounded only for the medical bay?
     training assignment?).

   Write them into the spec before step 1 is coded.
3. **Repair:**
   - Hourly, per base, +1 health per finished repair bay to each damaged X-COM craft docked
     there.
   - "Vehicle Repaired" when full.
   - Nothing for craft away from base. Organisations' vehicles: check what the original does
     (open question).
4. **Facility construction:** the daily countdown with the "completed" pop-up and pause.
   OpenApoc has this; check the pause.
5. **Tests:**
   - healing per day at full and half capacity;
   - training rolls only on reaching 160;
   - repair per bay, nothing away from base.

**Upstream:** one PR, `pr/og-healing-training-repair`.

## Milestone 7: organisations and diplomacy [11]-[13]

1. **Reverse engineering first** (spec open questions):
   - the organisation event types (attack, raid, storm, base raid, attack craft, treaty) and
     their relation and fund changes (`0x92550`, `0x92970`, tables `0x1277A8` / `0x1277C6`);
   - what D, the after-battle damage measure (`0x244090`), counts;
   - the alliance "rift" step (`0x98100`);
   - the relation change per cause, checked one by one (vehicle hit and destroyed, building
     damaged, raid with no aliens);
   - the new-game relation spread (`0x99710`).

   Write it all into spec section 5.6 before coding.
2. **Bribes and alliances [11]:**
   - The hourly offer, one organisation per hour in turn, on a drop of more than 15 since its
     last check.
   - The original's cost.
   - "Improve relations" priced as in s5.5.
   - The daily alliance offer, with its screen (texts in group 22).
3. **Vehicle purchases [12]:**
   - Hourly, with a budget from the organisation's funds and share, from its list, up to the
     caps; the money is spent.
   - The shares, lists and caps are extracted.
4. **Police replacement [12]:** counters and the hourly relaunch (s5.7).
5. **Recruits [13]:** the daily pool rule (s5.8), including hybrids and androids by
   relation.
6. **Market [13]:**
   - the weekly "new items on the market" screen;
   - the extractor reads all 59 records of the vehicle equipment table;
   - check the restock and price rules against s5.9.
7. **Relations [13]:**
   - The amounts per cause (step 1).
   - Winning the Food Chamber frees the Mutant Alliance.
   - The after-battle owner losses (50 x D funds, relation by D).
8. **Tests:** one per formula; a week of a fresh game keeps organisation funds non-negative
   with purchases on.

**Upstream:**
- Three PRs:
  - `pr/og-bribes-alliances`: steps 2 and 7.
  - `pr/og-org-vehicles`: steps 3 and 4.
  - `pr/og-recruits-market`: steps 5 and 6.
- The Food Chamber release needs the alien building chain. That is upstream already, with its
  research order fixed in #1787.

## Milestone 8: screens and art [21], [22], [26]

1. **Takeover screen [21]:**
   - `INFILT.PCX` with the date and the text naming the organisation.
   - It replaces the FIXME notification.
   - Reverse engineering: the text lines and layout in `0x6FE10`.
2. **Battle briefings [22]:**
   - Reverse engineering: where the battle program keeps its briefing texts and how it picks one
     by mission kind (base defence, UFO assault, alien building by function, raid, alien
     extermination). Find the "MISSION BRIEFING" screen's callers in TACP.
   - The extractor reads the texts from `TACP.EXE`.
   - `BattleBriefing` shows them in place of the placeholders.
3. **Front-end art [26]:**
   - Main menu on `B-SETUP.PCX` and the difficulty menu on `DIFFIC.PCX`, with OpenApoc's extra
     main menu buttons kept. Measure the original's button areas.
   - `CAR.PCX` as the loading picture where the original shows it (game start and loading a game;
     reverse engineering: `0x12A90`).
4. **Battle screens [26]:**
   - In battle, `TACDATA/MENUOPT.PCX`, `MESSAGET.PCX` and `SAVEGAME.PCX` in place of the city
     ones.
   - `TACBORD4.DAT` for the real-time pause border (`battle.form` marks it unused).
5. **Per-map battle palettes [26]:**
   - Load each map's `MAPUNITS/PALETTE.PAL`: it differs in the background colour and indices
     240-244.
   - Check what indices 240-244 are used for before switching.
6. **Main menu Options [29]:** wire the Options button to the options screen.

**Upstream:**
- Three PRs:
  - `pr/og-takeover-screen`: step 1.
  - `pr/og-briefings`: step 2, extractor and UI.
  - `pr/og-front-end-art`: steps 3-6, which can be split if review prefers.

## Milestone 9: music and sound [24], [25]

1. **City music (s10):**
   - The alien dimension plays group 4.
   - In the human city, the group follows the number of UFOs: none group 1, 1-5 group 2, more
     group 3.
   - It is re-chosen when a track ends.
   - Reverse engineering, small: confirm the counters at `0x143A6C` are UFOs in the city by type,
     and whether a change of group cuts the current track.
2. **Battle music:**
   - Group 3 while a live hostile unit is visible to the player, otherwise group 2.
   - Reverse engineering, small: TACP `0x24030`, when it re-checks and whether it cuts the
     track.
3. **Action music option:** off plays group 2 instead of 3. The option exists in OpenApoc and is
   unused.
4. **Sounds [25]:**
   - Stun gas explosion `STUNGRND`.
   - Psimorph attack `PSIMORPH`.
   - The third Brainsucker cry `BRNSUKR3`.
   - City buttons `BUTTNDRP`.
   - All through the extractor's sound lists.
5. **Tests:** group choice by UFO count; the option caps group 3.

**Upstream:** two PRs:
- `pr/og-music-groups`: steps 1-3.
- `pr/og-missing-sounds`: step 4.

## Elsewhere

- **[27] Subversion UFOs** are attacks on an X-COM base the aliens know about
  ([first-infestation-spec.md](first-infestation-spec.md)). That is
  [first-mission-plan.md](first-mission-plan.md) Phase 3, not this plan.
- **[28] Autosave and quicksave** are not in the original. They are an OpenApoc feature to
  finish or remove, outside this plan.
- **[31] The all-out attack after the Control Chamber** (found 2026-12-24,
  organisations-spec.md 10.1): done 2026-12-24 on fork master, with the original's rule for
  an alien's building attack (it keeps its target until the building has no part left).
  Upstream: #1810 (the attack itself, without the fork's flight profiles).
- **TACBORD3** turned out to be the explosive priming panel (briefings-and-front-end-spec.md 4):
  its delay and range sliders now follow the original (2026-12-24). Upstream: #1811.

## Order and coverage

Milestones run in order. Milestone 1 can start at once, and its PRs go upstream right away.
Milestones 2 and 3 come next, since they decide whether a campaign can end correctly.
Milestones 5-9 are independent of each other after 3.

| Milestone | Differences | Reverse engineering first | Upstream PRs |
|---|---|---|---|
| 1 Bugs | 5, 6, 10, 21 (throw), 23 | none | 5 small fixes |
| 2 Game end | 1, 2, 3, 4 | end screen layout | 1 |
| 3 Funding and new game | 7, 8 | none | 1 (after 1) |
| 4 Alien dimension | 9, 20 | switch screen texts | 1 (after #1787) |
| 5 Messages | 15, 16, 17, 18, 19 | none | 2 |
| 6 Periodic steps | 14 | training rolls, occupants | 1 |
| 7 Organisations | 11, 12, 13 | organisation events, D, rift, relation causes | 3 |
| 8 Screens and art | 21, 22, 26, 29 | takeover layout, briefing texts, CAR.PCX | 3 |
| 9 Music and sound | 24, 25 | UFO counters, battle check | 2 |
| Elsewhere | 27, 28 | | |

## Progress

- 2026-12-23: Milestone 1 done on fork `master`: funding tiers 047df6f0, bribe relation 3e8508b6,
  stopped-funding texts 3d693208 (plus the "pleased with the performance" text for a raise; the
  stop week pays nothing, which ends the same as the original's paying and taking back),
  no-containment Destroy 970fcda2, takeover notification 9ef1e23c. Test `test_funding` (tiers in
  both rule orders, bribe from -60 to 90); it fails without the fixes. Upstream: the tiers (#1780,
  first match with the rules in data order) and the bribe (#1783) were fixed there by another
  contributor on 2026-12-22, so they need no PR; the other three are on branches
  `fix/funding-stopped-screen`, `fix/takeover-notification` and `fix/no-containment-destroy`, built
  and tested on upstream `master`, not opened yet. Checked in the game: the stop screen shows the
  hostility text, the takeover notification survives being resumed (the old code aborts with
  `map::at`), and Destroy keeps the non-alien cargo.
- 2026-12-23: upstream PRs for milestone 1 opened: #1790 (stopped-funding texts), #1791 (takeover
  notification), #1792 (no-containment Destroy), #1793 (weekly finance screen, a bug found while
  checking milestone 2: the funding screen's `finish()` pushed it during the framework's own
  command batch, which drops such commands). No spec file in these; it comes with the first
  feature PR.
- 2026-12-23: the reverse engineering for milestones 4-9 is done and written up in
  [organisations-spec.md](organisations-spec.md),
  [screens-and-periodic-steps-spec.md](screens-and-periodic-steps-spec.md) and
  [briefings-and-front-end-spec.md](briefings-and-front-end-spec.md). Corrections it brought: the
  final score leaves out category 7; the new game runs the weekly economy twice (not UFO production
  twice); the main menu has no scenario generator; the takeover is checked every 5 hours per
  organisation; per-map battle palettes are unused (drop milestone 8 step 5); `TACBORD4.DAT` is the
  battle's message pause panel, not a pause border (milestone 8 step 4).
- 2026-12-23: Milestone 2 done: category 7 9bd86126, bad debts defeat with end screens and videos
  fd2cb721, the original's layout 87de2f24 (`test_game_end`). `GameLost` did not get a reason field:
  bad debts is its own event, `GameLostBadDebts`, raised before the weekly report so that its screen
  comes after the funding and finance screens.
- 2026-12-23: Milestone 3 done: 4a7f8fdc (weekly order, grant taken back, upkeep of finished
  facilities, Monday roll-over and score screen, new game without a weekly step, welcome in the log,
  slow speed at new game; `test_funding` extended). A loaded game still starts paused. The score
  model keeps OpenApoc's running totals (week included): the score screen's total column subtracts
  the week, which shows the original's numbers.
- 2026-12-23: upstream PR for milestone 2 opened: #1794 (bad debts, end screens and videos, score
  category 7, with its own `doc/game-end-spec.md`).
- 2026-12-23: Milestone 4 done: be7ae149 (`test_alien_dimension`). Step 4's check of the day loop
  `0x105D0` changed step 1: the original does not pause the human city. It plays each date's alien
  dimension part first, from a random time 0:00-11:59, until midnight or until nothing is left
  there, then steps the date back and plays the whole date in the human city. So the human city's
  periodic steps are gated to it as planned, and `GameState::setCityClock` sets the clock on each
  switch: a random time going in, back to the date's midnight coming out. Without that rewind, the
  gating would cost the human city every day spent in the alien dimension. The alien dimension
  also now always ends at midnight, as in the original. The switch screen stays 1.5 seconds and
  has no fades; the original's framed text panel is not drawn (look unknown).

- 2026-12-23: upstream PRs for milestones 3 and 4 opened: #1796 (weekly order and new game, stacked
  on #1790 and #1793, with its own `doc/weekly-funding-spec.md`) and #1795 (the alien dimension, with
  `doc/alien-dimension-spec.md`).
- 2026-12-23: Milestone 5 done: 6517c0f6 (`test_messages`). Decision 3 refined: of the five extra
  toggles, agent died, agent arrived and base destroyed default to off; transfer and crash
  recovery stay on, because the original pauses for them as cargo (type 9). Not done: the
  collapse form of "destroyed by" (OpenApoc does not know the cause), "Building under attack"
  only for craft on an attack order (it is raised for any hostile hit, in the human city), its
  cooldown (1,080 of the original's ticks; the unit is not settled; since done: a 30-second
  cooldown, in the human city only, `Building::underAttack`), and the alien specimen cargo
  forms. Low fuel uses OpenApoc's fuel units, one a little under 5 minutes of flight; the
  original burns engine power / `[0xE7320]` every 5 minutes (rate not compared). "Vehicle
  Repaired" comes with milestone 6's repair step.

- 2026-12-23: upstream PR for milestone 5 opened: #1798 (one PR instead of two, with its own
  `doc/city-messages-spec.md`).
- 2026-12-23: Milestone 6 done: af037fa1 (`test_agent_facilities`). The stat rolls and the occupant rule
  were already settled in `doc/screens-and-periodic-steps-spec.md` 5, so step 2 needed no new
  reverse engineering. Facility construction (step 4) already matched: daily countdown, pop-up and
  pause. Organisations' vehicles are no longer repaired, as in the original (they replace losses
  by purchases, milestone 7). The "days in service" counter was added later
  (`Agent::getDaysInService`, [agent-screens-spec.md](agent-screens-spec.md)); the stat-growth cheat now scales training progress. The original counts as an
  occupant only staff whose +0x23 is clear (meaning unknown); OpenApoc counts every assigned
  agent.

- 2026-12-23: upstream PR for milestone 6 opened: #1799 (`doc/healing-training-repair-spec.md`).
- 2026-12-23: Milestone 7 done: 2a4143b4 (relations, bribes, settlements, hourly check) and 119bc98d (events,
  purchases, police, recruits, market, after-battle costs, Mutant Alliance release), with
  `test_organisations` and the updated `test_org_relations`. Step 1's reverse engineering was
  already in `doc/organisations-spec.md`; one new finding: the alliance offer needs a "leader"
  person that is never created, so it never fires, and OpenApoc keeps having none. The
  simplifications are listed under each "Fixed" in that spec: no headquarters flag, stocks
  counted as all of an organisation's vehicles, police losses only on destruction, ids in place of
  the original's organisation order. Upstream: #1802 (relations and bribes), #1803 (events,
  purchases and police, on top of #1802) and #1804 (recruits, market and after-battle costs, on
  top of #1802).
- 2026-12-23: Milestone 8 done: the takeover screen (f2d04ee2), the briefings read from TACP.EXE
  (3dd6ff41), the main and difficulty menus (6cde8c07), CAR.PCX while a save loads (1ae60a0c), the
  battle's options, message and save pictures (50994ab9) and the TACBORD4 message panel (f33b662f).
  Step 5 needed no change (the original never loads the per-map palettes) and step 6 none either
  (the Options button is not shown, and the original has none). Upstream: #1805 (takeover
  screen), #1806 (briefings) and #1807 (menus, loading picture and battle screens).
- 2026-12-23: Milestone 9 done: music groups, switching and track choice (e9194594); the alien
  cries and deaths from the original's table, the Stun Grapple's STUNGRND and BUTTNDRP for buttons
  (05302d33). The Psimorph attack sound turned out never to be played by the original
  (music-spec.md 3). Music fades, walk sounds and cry timing were done later
  ([music-spec.md](music-spec.md)). Upstream:
  #1808 (music) and #1809 (sounds).
