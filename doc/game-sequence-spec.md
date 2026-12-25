# Game sequence: from launch to the end of the campaign

How the original game runs a campaign from the moment it is launched until it ends, and how
OpenApoc differs. It covers the launcher and its videos, the front end, the new game, the clock
and every periodic step, the economy (funding, score, wages, organisations, market, bribes,
relations, recruits), city messages and pop-ups, the screens that interrupt play, the switch to
the alien dimension, both ways the campaign can end, music, and which files of the CD OpenApoc
does not use yet.

The alien campaign itself (incursions, infiltration, growth, detection, takeover, battles), the
research tree and the city vehicle AI have their own specs and are only summarised here:
[first-infestation-spec.md](first-infestation-spec.md), [research-spec.md](research-spec.md),
[vehicle-ai-spec.md](vehicle-ai-spec.md).

Addresses are those of the patched GOG build of the city program (`UFO2P.EXE`), the default
reference, unless marked v1.0; the CD v1.0 build behaves the same wherever both were checked. The
launcher (`XCOMAPOC.EXE`) and the video player (`SMKP.EXE`) are the same files on the CD and in
the GOG install. OpenApoc references are to fork master as of 2026-12-23.

## Summary

- The original is three programs chained by a small launcher: the city game, the battle game and a
  video player. Each exits with a code that tells the launcher what to run next. The intro plays at
  every launch; the lose and win videos play after the end screens; every video returns to the
  main menu.
- A campaign ends in exactly three ways: **victory** (winning the battle in the Dimension Gate
  Generator, the last alien building), **defeat by bad debts** (funds below -$5,000 after the
  weekly overheads), and **defeat with no bases left**. Nothing else ends it: a hostile Senate, an
  abysmal score, lost funding or alien control of any organisation (the government included) only
  cut income or bring raids.
- Each end has its own screen (`LOSE.PCX` / `WIN.PCX`) with the date, the final score and one of
  three texts, then its video (`LOSE1.SMK` / `WINGAME2.SMK`).
- Time: every minute, every 5 minutes, every 30 minutes, hourly, daily and weekly steps, all of them
  in the human city only. In the alien dimension a new day only moves the date on.
- Money: X-COM's weekly grant is assessed from the week's score (ten tiers, -F/4 to +F/4), limited
  by the government's own funds, and stopped for good when the government is hostile or the total
  score falls below -2400. Wages ($600 an agent, $800 a scientist or engineer) and facility upkeep
  are charged weekly.
- Messages: one log of 120 lines, a ticker, and 15 message toggles that each make a message type
  pause the game with a pop-up.

What OpenApoc is missing or does differently, most important first, is in
[Differences in OpenApoc](#differences-in-openapoc) at the end.

## 1. Programs and the launcher

`XCOMAPOC.EXE` is a small 16-bit program that runs the others in a loop. It reads the exit code of
the program it last ran and picks the next one:

| Exit code | Next |
|---|---|
| 0, 1 | Back to DOS |
| 2 | City game, told it is coming back from a battle |
| 3 | City game, fresh: the main menu |
| 4 | Battle game |
| 10-19 | Battle game, loading battle save n - 10 |
| 20-29 | City game, loading city save n - 20 |
| 50-59 | Video player with video n - 50 |

The loop starts at 50 (the intro) unless the launcher is given `SKIP` on its command line, in which
case it starts at 3.

The video player knows three videos: 0 `SMK/INTRO1.SMK`, 1 `SMK/LOSE1.SMK`, 2 `SMK/WINGAME2.SMK`.
It exits with 3 after each of them, so after any video the city game starts at its main menu.

The city game exits with 0x33 (51, lose video) after the defeat screen and 0x34 (52, win video)
after the victory screen. So the whole sequence is:

1. Launch: intro video, main menu.
2. Campaign: the city game, which hands over to the battle game for each battle and is restarted
   when the battle ends.
3. Defeat: defeat screen, lose video, main menu. Victory: victory screen, win video, main menu.
   There are no credits.

**OpenApoc:** one program. It plays the intro at launch (`boot.cpp:95`, skippable by the Skip
Intro option, Esc or a click) and goes on to the main menu. It never plays `LOSE1.SMK` or
`WINGAME2.SMK`.

## 2. Front end

### Main menu ("X-COM III Setup screen", `0xBA010`)

Background `B-SETUP.PCX`. Three choices: Start Campaign Game, Load Saved Game (only when a save
exists), Quit; positions in [briefings-and-front-end-spec.md](briefings-and-front-end-spec.md). At start it warns when the hard disk has less than 30 MB free (the original needs the space
for its battle files).

- **Start Campaign Game**: the difficulty screen (`0x62520`, background `DIFFIC.PCX`) with Novice,
  Easy, Medium, Hard and Superhuman (difficulty 0..4); then the new game (`0xBA360`, section 3);
  then the city view.
- **Load Saved Game**: the save/load dialog.
- The program holds the texts of a scenario generator (a stand-alone battle set-up), but neither
  the CD v1.0 nor the GOG main menu offers it, and no city code uses them. (An earlier draft of this
  spec listed it as a fourth choice at `0x61550`; that address is the city's Options screen.)

The in-game options screen (group of texts next to the end texts) has: save or load game, message
toggles, overheads (the finance screen), auto-scroll, master volume, sound effects with left/right
test and swap, tool tips, action music, abandon and restart game, quit.

**OpenApoc:** main menu (`mainmenu.cpp`) and difficulty menu (`difficultymenu.cpp`) both draw their
own buttons on `TITLES.PCX`; `B-SETUP.PCX` and `DIFFIC.PCX` are unused. The main menu adds the two
arenas, credits, a sound toggle and a debug menu; its Options button does nothing (handler commented
out, `mainmenu.cpp:68-73`). The original's loading picture `CAR.PCX` is not used either (OpenApoc
shows its own spinner).

## 3. New game

`0xBA360`, in order:

1. Copy the battle AI's factory files over the working ones (see [battle-ai-spec.md](battle-ai-spec.md)).
2. Current city = the human city; city set-up (`0x14A30`): load `CITYMAPn` and its building file
   with n = difficulty + 1, set every item's "unknown" flag; then the buildings' structure values,
   organisation relations (`0x99710`: random spread, adjusted by difficulty), the first base, its
   craft and the first infested building ([first-infestation-spec.md](first-infestation-spec.md)),
   the applicant pool, the police replacement counters (+3 each, section 5.7) and one round of
   police replacement.
3. Twice: the weekly step `0x946B0` in silent mode (the organisations' building economy, the
   market, the Senate assessment, no screens) and the hourly organisation purchase step. X-COM's
   funds are set after them, so they pay X-COM nothing. UFO production runs once, at the end.
4. Funds: balance 140,000 - 10,000 x difficulty, weekly grant 92,000 - 3,000 x difficulty.
5. Date: 2084-03-07 (a Tuesday) 12:00, week 1; speed slow.
6. Recount the bases' facilities and schedule the first incursion.

Then the main menu code posts "Welcome to X-COM Apocalypse" to the message log and centres the view
on the first base.

**OpenApoc** (`difficultymenu.cpp:29-43`, `GameState::startGame`, `fillPlayerStartingProperty`):

- Same funds and grant per difficulty (`data/difficultyN_patch/gamestate/organisations.xml`), same
  date and time.
- **Fixed (4a7f8fdc).** `startGame` ran a whole weekly step at new game (`updateEndOfWeek(true)`, `gamestate.cpp:737`):
  organisation finances, UFO growth, the market, a weekly report and the funding step. X-COM is
  paid one week's grant at new game, which the original does not do. The weekly report it raises is
  dropped by the loading screen, so the player never sees it.
- **Fixed (4a7f8fdc).** The welcome line went to the ticker but not into the message log.
- The relation spread differs in detail (`gamestate.cpp:667-716`); not compared closely.
- **Fixed (4a7f8fdc).** A new game started paused; the original starts at slow speed. (A loaded
  game still starts paused.)

## 4. Clock and periodic steps

The clock (`0x4AB30`) counts ticks. The steps below run only while the current city is the human
city, except the fuel step (every city). In the alien dimension no daily, weekly, hourly or
5-minute work runs.

**Day loop (`0x105D0`).** Each date is played city by city, the alien dimension first:

1. If an X-COM craft is active in the alien dimension, or crossing a gate towards it, the view
   switches there (`ENTDIM`, speed 1) and the clock is set to a random time of the date: hour 0-11, minute 0-59, second 0-59. The
   alien dimension then plays until midnight, or until nothing is left going on there: no active
   X-COM craft, UFOs, projectiles, falling wreckage or agents in flight. Then the clock jumps to
   midnight. Otherwise (no craft there) it is skipped.
2. The date counter is stepped back, so the human city plays **the same date** from 00:00 to
   midnight (`RETDIM` first if the view was in the alien dimension).
3. The daily steps run, then the next date.

So the time spent in the alien dimension is not the human city's: the human city plays every date
in full, and its economy, research and incursions lose nothing. Craft that cross through a gate
during the human city's part wait for the next date's alien part: a city's part ends early only
on a restart reason (`[0xD4CBC]`: a battle, the return from one, a new game, the game's end),
never on a gate crossing. After a battle the program resumes in the city it left, at the same
time, without the switch and its random time.

| When | Routine | What it does |
|---|---|---|
| Every second | `0x78540` | X-COM people inside a building of the current city who have reached their destination: "Returning to base" (activity 1) and the cut espionage activities 2, 3 and 5 become "At" (0); "Tailing" (4) follows the tailed person into a building. Only 0 and 1 occur in play: activities 2 to 5 are set only by a routine nothing calls (`0x78660`), and the branch that would send a tailing agent off by vehicle can never run. Nothing to reimplement beyond the arrival |
| Every minute | `0x49A10` | Building detection cooldown |
| | `0x9A420` | Starts a queued organisation raid on an X-COM base as a base defence |
| Every 30 minutes | `0x6BD50`, `0x6BEC0`, each called twice | Per base, count medical, training and psi capacity; add healing and training progress to each agent there, min(10, 10 x capacity / occupants) per call |
| Every 5 minutes | `0x62780` | X-COM craft out in the current city, moving or not, burn their weight (`+0x176`, the type's and every item's) / 50 (`[0xE7320]`) from the first engine's fuel, which holds 1000 x the engine's capacity (vanilla-audit/city.md 2.1); at one step or less left the craft is ordered home, with the low fuel message unless it was already going there; at 0 it explodes (section 6) |
| | `0x5E690` | Craft at a base rearm and refuel from its stores |
| | `0x87B70` | Agents at a base top up each clip and loaded weapon that is not full: its rounds go back to the base's stores and it takes up to its capacity from them; "Agent(s) rearmed" once per base when a clip took rounds |
| | `0x92970` | Organisation event queue (raids, attacks, treaties; section 5.6) |
| | `0x6FE10`, `0x6F9B0` | Alien takeover check, alien detection |
| | `0x62F80` | Alien dimension traffic timers |
| | incursion timer | When due: pick an incursion wave, set the next one 24 h + up to 47 h + up to 1 h ahead, and move the dimension gates (`0x70790`) |
| Hourly | `0x6F3C0`, `0x6F800` | Alien growth and movement |
| | `0x97170` | Bribe offer, one organisation per hour in turn (5.5) |
| | `0xAB720`, `0xABEC0` | Research, manufacture |
| | `0x967E0` | Organisation vehicle purchases (5.7) |
| | `0x6CA40` | Repair: per base, 12 points an hour per repair bay, shared among the damaged X-COM craft docked there (at least 1, at most 12 each); "Vehicle Repaired" when full; organisations' vehicles are never repaired (companion spec, section 6) |
| | `0x6FD20` | Infiltration rise |
| | `0x10390` | Police replacement (5.7) |
| Daily (midnight) | `0x6BC00` | Facility construction countdown; "completed" pop-up and pause |
| | `0x6C020` | Agents: days-in-service counters; health += healing progress / 48 (capped at maximum), progress reset; training progress of 160 or more gives one set of random stat rises and resets |
| | `0x92550` | Organisation raid planner (5.6) |
| | `0x97E80` | Alliance offers (5.5) |
| | `0x706E0` | Ten day countdowns (`0xF3C50`, fixed starting values 0, 0, 0, 5, 5, 10, 5, 15, 25, 35, not reset at new game), each above 0 lowered by 1. Only the save and the load touch them otherwise: unused (v1.0 and the beta alike) |
| | `0x7A5D0` | Applicant pool (5.8) |
| | `0x6FDD0` | Infiltration history |
| | `0x98180` | On Mondays, move each score category's week value into its total; every day show the score screen |
| Weekly (Monday 00:00) | `0x946B0` | Building economy, funding assessment, wages and upkeep, finance screen, bad debts check (5.1-5.3) |
| | `0x6EDD0` | UFO production |
| | `0x96D30` | "New items on the market" announcement |

There is no monthly step.

**OpenApoc** (`GameState::update`, `updateEndOfSecond` .. `updateEndOfWeek`):

- Seconds, 5 minutes, hours, days and weeks exist; there is no minute or 30-minute step.
- **Fixed (be7ae149).** Time spent in the alien dimension was the human city's time, and the
  human city's repair, infiltration, healing, training and its daily and weekly steps still ran
  there. Now they run only in the human city, and the clock follows the day loop above
  (`GameState::setCityClock`). The early end keeps OpenApoc's test (no X-COM craft, no falling
  UFO, no projectile).
- **Fixed (be7ae149).** Gates moved weekly (`City::weeklyLoop`), not at each incursion.
- **Fixed (af037fa1).** Healing and training ran hourly and continuously (`Agent::updateHourly`):
  0.8 health an hour at full capacity, which matches the original's rate (about 20 a day), but the
  original heals once a day and drops the remainder, and trains in daily rolls. Healing also
  waited a day after a battle, which the original does not do.
- **Fixed (af037fa1).** Repair: a flat amount per hour for each craft whose home was the base, and 12
  an hour for organisations' vehicles (`City::repairVehicles`); never raised "Vehicle Repaired".
- No police replacement, no alliance offers, no "new items on the market" message (the
  `MarketUpdate` event exists but is never raised).
- **Fixed (4a7f8fdc).** The daily score screen was shown on every day except Mondays; the original
  shows it every day, after the weekly screens on Mondays.

## 5. Economy

### 5.1 Weekly funding

Order in the weekly step:

1. X-COM receives this week's grant F.
2. The organisations' building economy runs (5.4).
3. **Assessment** of next week's grant (skipped for good once funding has been stopped):
   - S = this week's score (all categories), T = the total score before this week.
   - **Stop:** if the government is hostile to X-COM (relation below -50) or T < -2400: this
     week's grant is taken back from X-COM's balance, the grant becomes 0 and funding stops for
     the rest of the campaign.
   - Otherwise the score adjustment is, by the highest tier reached: S > 400: +F/20; > 800: +F/16;
     > 1600: +F/12; > 3200: +F/8; > 6400: +F/5; > 12800: +F/4. S < 0: -F/15; < -400: -F/10;
     < -800: -F/5; < -1600: -F/4.
   - The Senate's attitude adds nothing: its texts ("favourable / unfavourable attitude") are in the
     program but the adjustment is always 0 in both release builds (the pre-release beta had
     +-F/10).
   - **Government finances:** with G = government balance / 2, if G <= 0 the grant is 0; otherwise
     the new grant is cut to G when F + adjustment is more than G ("poor state of government
     finances").
   - The government pays the new grant from its balance now.
4. Wages and upkeep are charged (5.2).
5. The weekly funding screen (`FUNDADJ.PCX`): "WEEKLY FUNDING ASSESSMENT", balance, date, week,
   current income, then one of: total hostility (no further funding, and the Senate will take steps
   to destroy X-COM), abysmal performance (no further funding), pleased / not pleased with the
   adjustment, the government finances line; then income for next week.
6. The finance screen.
7. **Bad debts check** (`0x60BD0`): if X-COM's balance is below -5,000, the game is lost (section 9).

**OpenApoc** (`weeklyPlayerUpdate`, `gamestate.cpp:1726-1784`, `calculateFundingModifier`
`1919-1940`):

- Paid this week's grant capped at government balance / 2, then changed next week's grant by the
  score; the original pays this week's grant in full and caps next week's (**fixed**, 4a7f8fdc:
  the weekly step now follows the order above, including taking the grant back when funding stops).
- **Fixed (047df6f0).** Wrong tiers: the rules are stored as -1600, -800, -400, 0 and then 12800
  down to 400, and the last matching rule won, so every negative week gave -F/15 and every week
  above 400 gave +F/20.
- When funding stops it pays nothing that week, which ends the same as the original's paying and
  taking back.
- **Fixed (3d693208).** The funding screen closed at once when funding had stopped, so the "total
  hostility" and "abysmal performance" texts were never shown; and a raise showed the Senate
  attitude text, which the release builds never use, instead of "pleased with the performance".
- No bad debts defeat (**fixed**, fd2cb721).
- The weekly finance screen never showed: the funding screen queued it while the framework was
  applying its own close, and such commands are dropped (**fixed**, 28a95ac9).

### 5.2 Wages and upkeep

Charged weekly: each person's wage is fixed at hiring, $600 for agents and $800 for biochemists,
physicists and engineers; plus each finished facility's weekly cost (facilities under construction
cost nothing). The finance screen (`0x99050`) lists staff counts and wages by type, bases with their
upkeep, total overheads and remaining funds.

**OpenApoc:** the same rates (`agent_salary`, facility `weeklyCost`), but facilities still under
construction were charged too (**fixed**, 4a7f8fdc, also on the finance screen).

### 5.3 Score

Eight categories, each with a week value and a total:

| # | Category | Changed by |
|---|---|---|
| 0 | Tactical missions | The battle's score |
| 1 | Research completed | + the topic's score |
| 2 | Alien incidents | -30 for each infested building detected |
| 3 | UFOs shot down | + the UFO type's value when an X-COM craft destroys it |
| 4 | X-COM craft shot down | - the craft type's value |
| 5 | UFO incursions | - a quarter of the UFO type's value when a UFO leaves the human city through a gate |
| 6 | Damage to city | - the tile's value when X-COM or aliens damage a building |
| 7 | Alien buildings destroyed | + 400, 400, 300, 500, 300, 250, 250, 350, 300, 500 by building function (0-9) after a won alien building battle |

Category 7 is never shown on the score screen (the flag that shows it is never set) but counts in
the weekly score the Senate assesses and in the score screen's totals; the final score of the end
screens leaves it out (their sum stops at category 6). The score also unlocks equipment for sale: four thresholds on the tactical missions
category and five on the UFOs shot down category, 2,000 / 4,000 / 8,000 / 16,000 (/ 32,000) at
Novice, halved at Superhuman.

**OpenApoc:** categories 0-6 match (`GameScore`); category 7 is missing, so the final score and the
weekly score lack the alien building points.

### 5.4 Organisations' building economy (weekly)

Each organisation's income is its base income plus, for each of its buildings, (income per worker
- wage) x workers - upkeep; the government also gets 10% of all wages paid. Workers move between
buildings by wage: buildings paying under the mean wage (at least 30) lose workers; five hiring
rounds with a falling threshold fill the rest, fewer the lower the wage; wages then rise when a
building is under 60/80/90% staffed and fall 5% when full. X-COM's buildings take no part.

**OpenApoc** (`updateOrgFinances`): the same model, already implemented. Organisations' funds are
never spent there: their vehicle purchases are free (`organisation.cpp:728`), while the original
spends from a budget (5.7).

### 5.5 Bribes and alliances

- **Bribe offer** (hourly, one organisation per hour in turn): when the organisation's relation to
  X-COM fell by more than 15 since its last check, is below 25, it is not under alien control, and
  random(100) > 10 x (difficulty + 1). Cost: max(1, -relation / 2) x (difficulty + 1) x
  clamp(funds, 1,000, 400,000) / 1,000 + 1,000 x difficulty + 1,000 + random(2,000 x difficulty +
  4,000). Paying sets a negative relation to 0 or adds 25 to a positive one.
- **Improve relations** from the organisation screen: steps of 5 up to the next attitude band,
  priced from the same terms with + 3,000 x difficulty + 5,000; not offered to organisations under
  alien control.
- **Alliance offer** (daily): when the relation rose by more than 15 (or more than two organisations
  are hostile to both), it is between 25 and 74 and the organisation's leader lives. Accepting sets
  both relations to 100. (An earlier draft said it also soured its enemies; `0x98100` only shows the
  common enemies.) Details in [organisations-spec.md](organisations-spec.md).

**OpenApoc:** the bribe roll is daily for every organisation, with a different cost formula
(`organisation.cpp:894-944`); paying calls `signTreatyWith`, whose `std::max(relation + 25, 100)`
turned any positive relation into 100 (**fixed**, 3e8508b6). No alliance offers
(`OrganisationRequestAlliance` is never raised).

### 5.6 Relations and raids

- A relation change is clamped to +-100 and ripples: in the human city every other organisation's
  relation to the target moves by (its relation to the one changing) / 2 (halved again if negative)
  x change / 100. X-COM's attitudes mirror the organisations' attitudes to X-COM; X-COM and the
  aliens are fixed at -100.
- Causes: a vehicle hit -10 and destroyed -20 (towards the attacker's owner); a building damaged
  -25; raiding a building with no aliens -(5 + difficulty); after a battle in a human building the
  owner loses 50 x D funds and up to 50 relation (D grows with damage done); organisation events.
- Winning the Food Chamber frees the Mutant Alliance from alien control (relation to X-COM at least
  100); winning the Control Chamber sets a flag whose use was not found.
- Organisation raids: daily, each organisation picks targets among those it is hostile to (relation
  -50 or worse), X-COM included, and queues up to 10 events that fire after 80 - 2 x difficulty
  five-minute steps: attacks, raids, storms, a base raid on X-COM (a base defence), attack craft,
  treaties. This is how a hostile government "takes steps to destroy X-COM".

**OpenApoc:** relations, ripple and raids exist with different amounts (`adjustRelationTo`,
`setRaidMissions`); the per-cause numbers differ (vehicle downed -30 / -5, scenery -5 / -20,
battle kills -30). Not compared in detail; the Food Chamber release is missing.

### 5.7 Organisation vehicles and police

- **Purchases** (hourly): budget = funds x (a per-organisation share: Megapol 55%, Psyke, Diablo and
  Osiron 60%, S.E.L.F. and Mutant Alliance 20%, Cult 30%, Marsec 10%, most others 2-6%, + 2 points
  per organisation it is hostile to) / 100; 50 random picks from a short list (Megapol: police
  hovercars and cars, Griffons, Valkyries, Hawks; others: Phoenix, hoverbikes, Valkyries, Hawks), up
  to per-type caps; unspent budget goes back.
- **Police replacement** (hourly): each police hovercar or police car destroyed adds 1 to a counter
  (up to 5); while there are fewer than 11 of that kind, one is launched from Megapol's stock.

**OpenApoc:** daily vehicle park top-up with no budget (`updateVehicleAgentPark`); no police
replacement.

### 5.8 Recruits

Daily: for each staff type, random(n / 3 + 1) applicants leave and random(3) arrive, up to 100
agents and 50 of each scientist type; plus up to one hybrid if the Mutant Alliance is not negative
to X-COM and up to one android if S.E.L.F. is not.

**OpenApoc:** each applicant has a 33% chance to leave daily and new ones come by organisation and
relation (`updateHirableAgents`); different.

### 5.9 Market

Weekly: stock is restocked at random within each item's range once its availability week is reached
(items without a minimum decay), prices move up to 3% towards balance (more when overstocked),
within half to twice the base price; the "items have come on to the market" announcement lists new
vehicles, vehicle equipment and agent equipment.

**OpenApoc** (`EconomyInfo::update`): restock and pricing exist; new items are only logged, not
announced. Its extractor reads 15 of the 59 records of the vehicle equipment table.

## 6. Messages and pop-ups

### Machinery

- All text is inside the program, in groups of strings; messages are group 24.
- One routine (`0x2B320`) posts every message: text, a map tile or a vehicle to follow, and a
  message type 0-15. The log holds 120 lines (longer texts are split), each with date, time, place
  and city; it is saved with the game.
- The ticker scrolls through the log, faster when behind, and blanks the bar 2 seconds after the
  last line. The history screen lists the current city's lines with day and time; lines with a
  place have a button that pauses and centres there. "Center on message" centres on the line the
  ticker shows (pausing for a tile; following a vehicle).
- Types 1-15 are the 15 **message toggles** (all on by default, kept in `OPTIONS.DAT`, not in the
  save): UFO spotted; vehicle lightly, moderately, heavily damaged; vehicle destroyed; vehicle
  damaged and returning to base; weapon out of ammo; vehicle low on fuel; cargo has arrived at base;
  vehicle repaired; vehicle rearmed; not enough ammo to rearm vehicle; vehicle refuelled; not enough
  fuel to refuel vehicle; unauthorised vehicle detected. A toggled type freezes the game and shows
  the message with "Always pause to display this message?", Continue, and "Center and pause game".
  Type 0 never pauses.

**Details** (`0x2B320`): a log line is a record of 82 bytes in a ring of 120: sequence number,
date and time, tile x and y, vehicle, up to 55 characters of text, continuation number and city.
A text of 55 characters or more is cut after the last space that keeps the line under 55, and each
piece is its own record. The pop-up is shown when the type's toggle (a table of 16 words, type 0
always off) is set.

**OpenApoc:** 50 lines, no date or city, history "go to" and "Center on message" do not pause, the
centre button uses the newest message; 20 toggles: it adds agent died, agent arrived, transfer
arrived, recovery arrived and base destroyed (all type 0 in the original) and splits cargo into
three. Its notification screen matches the original's layout. **Fixed (6517c0f6):** 120 lines split
as above, each with its city and vehicle; the history lists the current city's lines; its buttons
and "Center on message" (now the ticker's line) centre and pause (a vehicle line centres on where
the vehicle is now, without following it); agent died, agent arrived and base destroyed no longer
pause by default. Transfers and crash recoveries keep their own toggles, on by default, since the
original pauses for them as cargo (type 9). The "not enough ammo" message keeps its own toggle 12;
the original posts it under toggle 11 (a bug not reproduced).

### Messages

| Original text | Trigger | Type | OpenApoc |
|---|---|---|---|
| UFO spotted. | Each UFO of an incursion (`0x6DAA0`); sound 2; follows the UFO | 1 | Same text; different sound (`UFOALERT.RAW` unused) |
| Vehicle lightly / moderately / heavily damaged: v | X-COM craft health below max - 1, 1/2, 1/4 (`0x57A80`): one message per hit, for the most severe band it crosses | 2 / 3 / 4 | Same (6517c0f6) |
| v destroyed by s / Vehicle destroyed: v / v destroyed by collapsing building | Any vehicle reaches 0 health; road vehicle on a destroyed road | 5 | Same text (6517c0f6); no collapse form |
| Vehicle returning to base as damaged: v | Below the retreat threshold (`0x586C0`) | 6 | Same |
| v: Weapon out of ammo: w | An X-COM weapon's ammo reaches 0 | 7 | Same (6517c0f6) |
| Vehicle low on fuel: v | One step of fuel left, flying in the current city; also at launch, which cancels the order; **the craft is sent home** | 8 | Same; one step is the craft's weight / 50 points (city-rules-spec.md 1) |
| Vehicle out of fuel: v | Fuel gone: explosion, craft lost | 5 | Same (6517c0f6) |
| Cargo arrived: b  Supplier: o / Transferred goods have arrived: b / Items from tactical combat zone have arrived: b (and three alien specimen forms) | Cargo vehicle reaches a base (`0x91AF0`) | 9 | Three events; separators fixed (6517c0f6); battle and supplier specimen forms missing |
| Vehicle Repaired: v | Docked craft reaches full health (`0x6CB90`) | 10 | Same (af037fa1) |
| v: Vehicle rearmed / v: Not enough ammo to rearm vehicle | Every 5 minutes at base (the second once per craft) | 11 for both (toggle 12 is never used: an original bug) | Same text (6517c0f6); shortage on toggle 12 |
| v: Vehicle refuelled / v: Not enough fuel to refuel vehicle | Docked at base, one unit of stores (1,000) a step | 13 / 14 | Same (city-rules-spec.md 1) |
| An illegal flyer has been detected. | Organisation raid flyers launched; drops ultra speed to fast | 15 | Same speed drop (6517c0f6); also uses the unused road vehicle text |
| Vehicle has no engine: v | Launch check | 0 | Same |
| UFO crash landed: v | Shot down onto ground in the human city | 0 | Same |
| Unmanned UFO recovered: u | Reaching a crashed UFO that needs no battle | 0 | Same text (research effect: see research-spec) |
| Building under attack: b  Attacked by: o | Shot by a craft on an attack order (or the selected X-COM craft in attack mode), owner already hostile, cooldown 1,080, human city | 0 | Deliberate hostile hits; text and human city fixed (6517c0f6); the cooldown is 30 game seconds (1,080 game ticks) and the owner's defenders launch only with the message ("City: Building defenders launch only with the attack report") |
| X-COM Base destroyed due to collapsing building. / X-COM base destroyed by hostile forces. | Base building below 10% intact / base assault with no defenders | 0 | Same (6517c0f6) |
| Live Alien spotted. | After the alien alert screen | 0 | Same speeds (6517c0f6): slow if units were sent, paused otherwise |
| a: Unable to reach destination due to damaged people tube network and / or poor diplomatic relations with Transtellar. | X-COM agent travels while X-COM and Transtellar are hostile | 0 | Raised on path failure |
| Unit killed: a | X-COM agent removed | 0 | Same (6517c0f6), with a toggle off by default |
| New recruit arrived: a | New recruit reaches its base | 0 | Same, plus a transfer variant and a toggle |
| Agent(s) rearmed: b | Once per base per 5 minutes when clips were refilled | 0 | Same (6517c0f6), with the rearm step |
| Organization attacked / raided / stormed: b  ... by: o; Treaty signed: a, b | Organisation event queue | 0 | Same (6517c0f6) |
| Mission completed in Alien building. (and the other after-battle lines) | After a battle, by kind | 0 | Same |
| Welcome to X-COM Apocalypse | New game | 0 | Ticker only, not in the log |

Group 24 also holds texts no code uses (alien corpse found, illegal road vehicle, staff
resignations, VIP attacks, dimension gate spotted, acquisitions) and "There has been an
explosion.", whose trigger (a vehicle mission nobody sets) looks unreachable. The building
purchase refusals (24.3, 24.4, 24.5, 24.37) are used, by the buy-base screen
([bases-spec.md](bases-spec.md) section 5); an earlier version of this list had them as unused.

OpenApoc has events the original does not: cargo expired, expires soon, seized; vehicle recovered,
module scrapped; and several declared but never raised (`MissionStarted`, `EnterAlienDimension`,
`LeaveAlienDimension`, `MarketUpdate`, `OrganisationRequestAlliance`).

## 7. Screens that interrupt play

| Screen | Original | OpenApoc |
|---|---|---|
| Alien alert | `ALERT.PCX` (`0xB8000`) | `AlertScreen` |
| Research / manufacture completed | `0xAB720` / `0xABEC0` | Message boxes |
| Facility completed | `0x6BC00`, pauses | Message box |
| Alien takeover | `INFILT.PCX` (`0x6FE10`): date and text naming the organisation | Plain notification, `FIXME` (`cityview.cpp:4075`); it could also throw, because the takeover event is not in the toggle map that `NotificationScreen::resume` read with `at` (**fixed**, 9ef1e23c) |
| Diplomatic rift (bribe), alliance request | `0x97170`, `0x97E80`; `DIP_RIFT.PCX` | Bribe only |
| Market announcement | `0x96D30` | None |
| Weekly funding, finance, score | `FUNDADJ.PCX`, finance and score tabs | Same screens |
| Base attack | `BASEATT.PCX` (`0xB5640`) | `BaseDefenseScreen` |
| Dimension switch | `ENTDIM.PCX` "Switching to Alien Dimension" / `RETDIM.PCX` "Returning to city" (`0x6E080`), then slow speed | Same (be7ae149) |
| No entrance | `0x4B1B0` | Message box |
| Defeat / victory | `LOSE.PCX` / `WIN.PCX` (section 9) | Message boxes |
| Battle briefing | Real briefing texts per mission kind (battle program) | Placeholder "lorem ipsum" texts (`battlebriefing.cpp:41-120`) |

## 8. The alien campaign up to the end

Only the sequence; rules are in the other specs.

1. New game: one infested building is seeded and found within the hour; that is the first mission.
2. Incursions from the first week, chosen from the week's list; UFOs come through gates, infiltrate,
   attack or spawn, and grow inside buildings; detection finds them; organisations fall under alien
   control when their infiltration gets too high (each organisation is checked every 5 hours; the
   takeover screen).
3. Research of UFOs and aliens leads to The Alien Dimension and the Dimension Shifter; X-COM craft
   with a shifter can enter a gate. At the next midnight the view switches cities with the `ENTDIM`
   screen; the alien dimension plays part of that date, then the view switches back with `RETDIM`
   and the human city plays the whole date (section 4).
4. Alien buildings open one at a time (research-spec "Alien buildings"); each won battle opens the
   next topic and scores category 7.
5. Winning the battle in the Dimension Gate Generator (function 9) ends the game (section 9).

**OpenApoc:** the same chain (fixed in research-spec). **Fixed (be7ae149):** the switch
screens and the day loop.

## 9. Game end

### Defeat

The check (`0x60BD0`) runs at the end of the weekly step (bad debts) and after every lost base (no
bases). A base is lost when a base defence is lost (`0xB3FA0`), when a base is attacked with no
defenders (`0xACB00`), and when its building collapses (`0x41580`, `0x54990`, `0x5A5A0`); each goes
through `0xB3DE0`, which releases the building and counts the base off.

1. **Bad debts**: X-COM's balance below -5,000 after the weekly overheads.
2. **No bases**: none of the 16 base slots is active.

The defeat screen (`0x60C80`, `LOSE.PCX`): "X-COM IS DEFEATED", the date, "Final Score>" (week
plus total of categories 0-6), and the reason (layout in
[screens-and-periodic-steps-spec.md](screens-and-periodic-steps-spec.md) section 1):

- Bad debts: "Due to bad debts the X-COM organization has been closed down. All operations have
  ceased, bases dismantled and personnel discharged. With no other hope for humanity the Aliens will
  inevitably conquer Earth."
- No bases: "All X-COM bases have been destroyed. All research data is lost and all personnel have
  left. With no other hope for humanity the Aliens will inevitably conquer Earth."

It closes on its OK button, Enter or Escape; then the lose video and the main menu (section 1).

### Victory

After a won building battle in the alien dimension (`0xB3FA0`), the building is cleared
(`0xB4A50`); if its function is 9, the Dimension Gate Generator, the victory screen follows
(`0x60F50`, `WIN.PCX`): "THE ALIENS ARE DEFEATED", the date, the final score, and "The Aliens have
been defeated. With all Dimension Gates closed and their homeworld destroyed the Aliens cannot get
through to our Dimension. We are victorious." Then the win video and the main menu.

### OpenApoc

- **Victory** (`battle.cpp:3917`): the right trigger (the 10th building of `ALBUILD.BLD`, function
  9, `extract_buildings.cpp:85-95`). It shows a message box "VICTORY" with its own text ("The link
  with the Alien dimension is broken forever..."), then the main menu (`cityview.cpp:4433-4441`).
- **Defeat** (`base.cpp:145-158`): only when the last base is removed, by the same paths as the
  original. Message box "DEFEAT" with its own text ("The last X-COM base has fallen...").
- No end screens, no date, no final score, no videos, and no bad debts defeat.
- **Fixed** (9bd86126, fd2cb721, 87de2f24): the bad debts defeat, both end screens with the
  original's layout and texts, the lose and win videos, and score category 7. The end screens raised
  in the week of a bad debts defeat come after the weekly funding and finance screens.

## 10. Music and sound

The `MUSIC` file holds 33 tracks in four groups: 1 (10 calm tracks), 2 (10 tense), 3 (8 action, one
long and seven short stingers), 4 (5 alien). OpenApoc splits them exactly as the original's table
does (`data/mods/base/data/playlists`).

The original picks the group as it plays:

- City: group 4 in the alien dimension; otherwise by the number of UFOs in the city: none group 1,
  1-5 group 2, more group 3.
- The Action music option, when off, plays group 2 instead of group 3.
- Battle: group 3 while the player can see a live hostile unit, group 2 otherwise.

**OpenApoc:** main menu and city always group 1, alien dimension group 4, battle always group 2;
group 3 is never played and the Action music option is saved but never read. **Fixed (e9194594):**
music-spec.md 1 and 2.

Sounds the original plays that OpenApoc never loads: `TACTICAL/EXPLOSNS/STUNGRND.RAW` (stun gas
explosions; OpenApoc uses `GASEXPLS`), `TACTICAL/ALIENS/ATTACKS/PSIMORPH.RAW` (Psimorph attack),
`TACTICAL/ALIENS/CRIES/BRNSUKR3.RAW` (third Brainsucker cry), `STRATEGC/INTRFACE/BUTTNDRP.RAW` (the
city's button sound; OpenApoc uses `BUTTON1`). The strategic vehicle engine loops and sirens,
`UFOALERT`, `DAMAGE`, `DIMSHIFT` and many others are on the CD but no play site was found in either
program.

**Correction (music-spec.md 3):** STUNGRND is the Stun Grapple's explosion, not stun gas (which plays
GASEXPLS in the original too); PSIMORPH is in the alien sound table but never played; the original
plays BUTTNDRP for buttons in the battle as well. Also found: the Multiworm and Hyperworm cries and
the Multiworm's silent death. **Fixed (05302d33).**

**Further (music-spec.md 1 and 3, 2026-12-24):** the original fades a track out before a change of
group and every new track in; the aliens' WORMSPIT, WRMATTAK, QUEENWHP and SPITTER are played as
the fire sounds of their own weapons; each alien plays only the first of its walk sounds, five
types step once a tile, and cries come 1 time in 151 every half second of game time. PSIGRNAD is
never played (the Psi-Grenade's damage type makes no sound, and the item is never on sale); door
sounds other than DOORWHSH, ALERT, GRAVLIFT and HIT have no play site. **Fixed (b31b62e4):** the
fades, the steps and the cries.

## 11. CD files OpenApoc does not use

Only those that matter for the sequence; the full per-file list is kept in the reverse engineering
workspace.

| File | Original use |
|---|---|
| `SMK/LOSE1.SMK`, `SMK/WINGAME2.SMK` | Lose and win videos |
| `UFODATA/LOSE.PCX`, `UFODATA/WIN.PCX` | Defeat and victory screens |
| `UFODATA/ENTDIM.PCX`, `UFODATA/RETDIM.PCX` | City switch screens |
| `UFODATA/INFILT.PCX` | Alien takeover screen |
| `UFODATA/B-SETUP.PCX`, `UFODATA/DIFFIC.PCX` | Main menu and difficulty screen backgrounds |
| `UFODATA/CAR.PCX` | Loading picture |
| `TACDATA/MENUOPT.PCX`, `MESSAGET.PCX`, `SAVEGAME.PCX`, `TACBORD4.DAT` | Battle versions of the options, message history and save screens; the panel of a message that pauses the battle |
| `TACDATA/WEAPEXP0.DAT` | Factory weapon experience file of the battle AI |
| The sounds in section 10 | |

Not needed: `B-SCEN.PCX`, `B-SCEN2.PCX`, `LOFBACK.PCX`, `DESCURS.PCK` and `PAL_99.DAT` belong to the
scenario and developer editors; `ICON_S.PCK` is unused by the original too; maps `59ALIEN1` and
`60ALIEN2` have no tiles; 17 Ufopaedia pictures (`04ATMOS`, `05CARPRK`, `13UFO-H`, `21CELL-F`,
`24SENSOD`, `29WALL`, `S-TITLE`, `VIPTTL`, `W28`-`W32`, `W38`, `W40`, `W53`, `W54`) are never shown
by the original either (the inventory's 19 counts `PAEDIA.MT` and `.MTI` too, the original's
Ufopaedia texts). The Ufopaedia (picture names `0x12F560`, 281 entries of 8 bytes at `0x12F9FE`,
an unlocked byte each at `0x1302C6`, saved) unlocks entries only when research completes
(`0xACA00`); the viewer (`0x89980`, pages `0x89360`) skips locked ones, and the unlock-all routine
(`0xACAA0`) and show-all flag (`0xE0CBC`) are unused. 04ATMOS, 05CARPRK, 24SENSOD and 29WALL are
named but used by no entry; 13UFO-H is not even named (the control systems entry uses 13UFO-G);
VIPTTL and S-TITLE title categories 5 (VIPs) and 10 (X-COM staff), which are not in the section
order (`0xF6114`: 4, 0, 2, 3, 1, 9, 6, 8, 7) and never unlocked (S-TITLE's page picture PPL-GEN is
not on the CD); the rest (Cells, the tracker guns, the Psi-Grenade, ForceWeb, Mind Shield, W40,
W53, W54) start locked and no research unlocks them.

## Differences in OpenApoc

Most important first. "Bug" marks OpenApoc code that does not do what it means to.

### End of the campaign

1. **Fixed (fd2cb721).** No bad debts defeat (funds below -5,000 at the weekly check).
2. **Fixed (fd2cb721, 87de2f24).** No defeat and victory screens (`LOSE.PCX`, `WIN.PCX` with date,
   final score and the original texts); message boxes with other texts instead.
3. **Fixed (fd2cb721).** No lose and win videos (`LOSE1.SMK`, `WINGAME2.SMK`) after them.
4. **Fixed (9bd86126).** Score category 7 (alien buildings destroyed) is missing, so the weekly
   scores are low.

### Funding and economy

5. **Fixed (047df6f0).** Bug: funding tiers. Every negative week gave -F/15 and every week above
   400 gave +F/20 (`calculateFundingModifier` with the rules in the wrong order).
6. **Fixed (3d693208).** Bug: when funding stopped, the screen closed at once and its texts were
   never shown.
7. **Fixed (4a7f8fdc).** The government's funds cap this week's payment instead of next week's
   grant.
8. **Fixed (4a7f8fdc).** A whole weekly step runs at new game: X-COM gets an extra week's grant,
   and the report it raises is lost.
9. **Fixed (be7ae149).** The time spent in the alien dimension was taken from the human city, whose
   daily, weekly and hourly steps still ran there; the original plays the alien dimension's part
   of a date first and then the whole date in the human city. (Upkeep of facilities under
   construction: fixed in 4a7f8fdc.)
10. **Fixed (3e8508b6).** Bug: paying a bribe turned any positive relation into 100
    (`signTreatyWith`, `std::max`).
11. **Fixed (2a4143b4).** Bribe offers are rolled daily for every organisation with another cost; the
    original rolls hourly for one organisation in turn. No alliance offers: the original's never
    fire either (organisations-spec.md 3.3).
12. **Fixed (119bc98d).** Organisation vehicles are free and topped up daily; the original spends a
    budget hourly. No police replacement.
13. **Fixed (2a4143b4, 119bc98d).** Recruit pool, market announcement, relation amounts per cause and the
    Mutant Alliance release after the Food Chamber differ or are missing.
14. **Fixed (af037fa1).** Healing and training are continuous hourly; the original heals once a day and
    trains in daily rolls.

### Messages and screens

15. **Fixed (6517c0f6, af037fa1).** Never raised: vehicle lightly /
    moderately / heavily damaged, vehicle repaired, agent(s) rearmed.
16. **Fixed (6517c0f6).** Low fuel does not send the craft home and is checked at a different level;
    out of fuel never pauses.
17. **Fixed (6517c0f6).** Toggle list: 20 instead of 15; five types that never pause in the original do
    in OpenApoc.
18. **Fixed (6517c0f6)**, except the collapse form of "destroyed by". Text differences (separators,
    word order, weapon name missing, base name added).
19. **Fixed (6517c0f6).** Message log: 50 lines, no date, no city filter; centring does not pause.
20. **Fixed (be7ae149).** No `ENTDIM` / `RETDIM` screens on the city switch.
21. **Fixed (f2d04ee2).** Takeover: placeholder notification instead of the `INFILT.PCX` screen. (Its bug, a throw
    from `optionsMap.at` on an event that is not in the map, is **fixed**, 9ef1e23c.)
22. **Fixed (3dd6ff41).** Battle briefings are placeholders.
23. **Fixed (970fcda2).** Bug: the "Destroy" choice of the no alien containment dialog looped
    forever when the craft carried anything but aliens (no `++it`).

### Music, sound and art

24. **Fixed (e9194594).** Action music (group 3) never plays; no switching by UFO count or by
    enemies in sight; the Action music option does nothing.
25. **Fixed (05302d33).** Missing sounds: stun explosion, Psimorph attack, third Brainsucker cry,
    the city button sound. (The Psimorph attack is never played by the original either:
    music-spec.md 3.)
26. **Fixed (6cde8c07, 1ae60a0c, 50994ab9, f33b662f).** Main menu and difficulty backgrounds, the
    loading picture, the battle's own option / message / save screens and the per-map battle
    palettes are not used. (The per-map palettes are not used by the original either:
    briefings-and-front-end-spec.md 5.)

### Other things found on the way

27. **Corrected (2026-12-25).** Subversion UFOs are not idle: `micronoidRainChance` is set per difficulty
    (10-60, data/difficulty*_patch), and a hit sets the target owner's infiltration to 200. The
    original's code-8 waves attack a known X-COM base instead ([end-to-end-gaps.md](end-to-end-gaps.md)).
    **Fixed (2026-12-25, `4dbbcaf9`):** code-8 waves now attack known bases
    ([wave-targets-spec.md](wave-targets-spec.md)); `micronoidRainChance` is removed.
28. No autosave or quicksave although the save types exist. **Done (2026-12-25, `b0e70bcc`):** an
    autosave as the `OpenApoc.NewFeature.Autosave` extra, off by default (the original has none);
    no quicksave key.
29. **Not a difference.** The main menu's Options button does nothing. (It is commented out of
    the form, so it is never shown, and the original's main menu has no Options entry.)
30. **Fixed (28a95ac9).** Bug: the weekly finance screen never showed after the funding screen
    (a stage pushed from `WeeklyFundingScreen::finish` was dropped by the framework).
31. **Fixed (2026-12-24).** Missing: winning the Control Chamber brings the aliens' all-out attack at the next incursion,
    up to 20 UFOs of types 1 to 9 against the buildings of the organisations they do not hold
    (organisations-spec.md 10.1). OpenApoc's Control Chamber win does nothing.

## Open questions

Settled since the first version of this spec (2026-12-24):

- Organisation event types and amounts, relation per cause, the new-game spread:
  organisations-spec.md sections 1, 4 and 5.
- D, the after-battle damage measure: organisations-spec.md 2 (damage steps, fire and collapses).
- The Control Chamber flag: the aliens' all-out attack at the next incursion (organisations-spec.md
  10.1); **missing in OpenApoc**. The ten daily countdowns are unused (section 4's table).
- The every-second agent routine: activity reset on arrival (section 4's table).
- Door sounds: DOORWHSH when a door opens; the other door sounds are never played (music-spec.md 3).

- The 19 unused Ufopaedia pictures: never shown by the original (section 11).

- TACBORD3 is the priming panel for explosives; OpenApoc has it, with small differences now fixed
  (briefings-and-front-end-spec.md 4).

Nothing is left open in this list.

## Addresses (GOG city program)

| Address | Meaning |
|---|---|
| `0x10010` | Program start; runs the main menu |
| `0xBA010` | Main menu (setup screen) |
| `0x62520` | Difficulty screen |
| `0x61550` | City Options screen |
| `0xBA360` | New game |
| `0x61F50` | After a new game: centre on the first base (`0x514A0`) |
| `0x63800` | String lookup (group, index); group table at `0xF3794` |
| `0x2B320` | Post a message (v1.0 `0x2AE1C`) |
| `0x2AD90` | Message ticker |
| `0x2A250` | Message history |
| `0x51810` | Centre on message |
| `0x62220` / `0x623A0` | Write / read `OPTIONS.DAT` |
| `0x4AB30` | Clock |
| `0x4A940` / `0x4A9D0` | Every minute / every 5 minutes |
| `0x105D0` | Day loop: each date, the alien dimension's part first, then the human city's (section 4) |
| `0x10940` | Plays the current city until the date changes |
| `0x6E080` | City switch with `ENTDIM` / `RETDIM` |
| `0x6BC00` / `0x6C020` | Daily construction / daily agent update |
| `0x6BD50` / `0x6BEC0` | Half-hourly base capacity and agent progress |
| `0x6CA40` | Hourly repair |
| `0x10390` | Hourly police replacement (v1.0 `0x10380`, which the map listed as organisation purchases) |
| `0x967E0` | Hourly organisation vehicle purchases |
| `0x97170` / `0x97E80` | Bribe offer / alliance offer |
| `0x92550` / `0x92970` | Organisation raid planner / event queue |
| `0x5F830` | Relation change with ripple |
| `0x7A5D0` | Daily applicant pool |
| `0x98180` | Daily score roll-over and score screen |
| `0x946B0` | Weekly economy, funding, overheads, bad debts check |
| `0x98A70` / `0x99050` / `0x98240` | Funding / finance / score screens |
| `0x96D30` | Weekly market announcement |
| `0x60BD0` | Defeat check (1 bad debts, 0 bases) |
| `0xB3DE0` | Base lost |
| `0x60C80` / `0x60F50` | Defeat / victory screens |
| `0x60C50` | Victory: screen, exit 0x34 |
| `0xB3FA0` / `0xB4A50` | After-battle / clear a won building |
