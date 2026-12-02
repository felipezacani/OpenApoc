# Battle AI: behaviour of the original game

Clean-room behaviour notes, written from analysis of the original executables. They contain no
original code, decompiler output or disassembly; the raw analysis artifacts stay in the private
reverse-engineering workspace and must not be copied into OpenApoc.

Status: first pass, 2026-12-02. The architecture, the data files, the decision cycle, the model
maths and the outcome grading are established. The meaning of most model inputs, the exact
commands behind several actions, and the attack and psionic layers still need work; see "Open
questions" and [battle-ai-plan.md](battle-ai-plan.md).

## Source

- Analysed in the patched GOG build, which is what players run: `TACP.EXE` SHA-1
  `48ef00969d8880a0a152de1b652853fa7ac27393`, `UFO2P.EXE` SHA-1
  `e7488bf3de2efeaa3c1c72d3763eeeb35f727c56`. Addresses below are GOG addresses unless marked
  v1.0.
- Checked against CD v1.0 (`TACP.EXE` SHA-1 `af32ccc371c153c514fb8e3cc80e765de380aef9`) with
  `compare_semantics.py`: every routine listed in "Addresses" has a v1.0 twin with the same data
  references and only the usual encoding differences. Exception still to check by hand: the
  squad decision routine calls its squad-swap helper 13 times in v1.0 and twice in GOG (open
  question 9).
- Data files examined: `TACDATA/BRAIN0.DAT`, `EXPER0.DAT`, `WEAPEXP0.DAT` from the CD image, and the
  `TACDATA/BRAIN.DAT`, `EXPERIEN.DAT`, `WEAPEXP.DAT` that the user's GOG install had written during
  play.

## Summary

The original's battle AI is a **learning statistical model**, not a set of hand-written rules.
Nothing like it exists in OpenApoc.

1. **Three data files carry what the AI knows.** The CD ships "factory" copies (`BRAIN0.DAT`,
   `EXPER0.DAT`, `WEAPEXP0.DAT`). A new game copies them to working files; every save stores the
   working files and every load restores them, so each campaign has its own AI that keeps learning.
2. **Two decision layers run every tick, for every side, civilians included.** A squad layer
   chooses one of 11 squad actions (explore, advance on an enemy group in six ways, withdraw to
   safety, two more actions against an enemy group, one squad-wide action). A unit layer chooses
   one of 12 individual actions, all of them changes the player could also make: stance,
   movement speed, behaviour settings, short moves (cover, retreat, return to start).
3. **Each candidate action is scored by a learned model.** For the situation (squad or unit
   statistics, the target enemy group, the danger along the way) the model gives the probability
   of three outcomes: bad, even, good. An action's value is its expected outcome (0 to 2).
4. **Selection:** 80% of the time the best-valued action; 20% a random action weighted by value.
   A running order is only replaced by one valued more than 1.5 times higher (squads) or 1.25
   times higher (units), or when its deadline passes.
5. **Every executed decision is logged with its situation.** When the order ends, it is graded by
   damage dealt against damage received while it ran (ratio below 0.58 bad, up to 1.71 even,
   above that good). Graded experiences are appended to `EXPERIEN.DAT` (the newest 10000 kept),
   and the model is rebuilt from them at the end of a battle, older experiences counting less.
6. **The AI keeps a memory of its enemies.** Each organisation remembers where and when it last
   saw each enemy and what weapons it carried. From that it builds enemy groups (clusters with an
   uncertainty that grows with time) and a per-area danger map weighted by how effective those
   weapons have proved against its own kind. Squads route around danger.
7. **Weapon effectiveness is learned too** (`WEAPEXP.DAT`): every hit updates a running average of
   damage done by that weapon against that armour and target class.
8. **Civilians use the same machinery** (they are organisation 27). They treat every
   non-civilian as a threat and cannot take the attack actions, so in practice they explore, keep
   away from danger and regroup.

## 1. Data files and the learning loop

| Working file (`TACDATA/`) | Factory copy | Size | Contents |
|---|---|---|---|
| `BRAIN.DAT` | `BRAIN0.DAT` | 555,900 bytes | The model: 25 "nets" of 22,236 bytes (section 3) |
| `EXPERIEN.DAT` | `EXPER0.DAT` | 114 bytes per record | Graded experiences: `EXPER0.DAT` holds 7884 of them, presumably from the developers' own testing |
| `WEAPEXP.DAT` | `WEAPEXP0.DAT` | 34,320 bytes | Two 17,160-byte weapon-effectiveness tables (section 7) |

- **New game** (UFO2P `0xBA360` calls `0xA61E0`): copies each factory file over its working file.
- **Save** (UFO2P `0xA5F40`, called from the save routine `0xA3BA0`): appends all three working
  files to the save game.
- **Load** (UFO2P `0xA6040`, called from the load routine `0xA49D0`): writes the three files back
  from the save.
- **Battle start** (TACP `0x14AF0`): fills both weapon tables with 50, then loads `WEAPEXP.DAT`.
  If `BRAIN.DAT` is missing it rebuilds the model from `EXPERIEN.DAT` and writes `BRAIN.DAT`;
  otherwise it loads `BRAIN.DAT`.
- **During the battle** (from the squad routine, every 500 ticks of battle time, about 14 s at 36
  ticks per second): graded experiences waiting in memory are appended to `EXPERIEN.DAT`, and, in
  single player only, `WEAPEXP.DAT` is rewritten.
- **Battle end** (TACP `0xB20B0`), when new experiences were written during the battle and it is a
  single-player game (two further flags, not identified, must also be clear): if `EXPERIEN.DAT`
  holds more than 10000 records only the newest 10000 are kept (through `TACDATA/TMPEXP.DAT`), the
  model is rebuilt from all records (section 3) and `BRAIN.DAT` is written.
- The user's GOG install showed this working: `WEAPEXP.DAT` differed from the factory copy in 10
  bytes (one weapon's entries against several armour classes), and `EXPERIEN.DAT` had 7889 records,
  5 more than `EXPER0.DAT`. `BRAIN.DAT` still equalled `BRAIN0.DAT`, so that battle had not
  reached the rebuild (open question 7).

### Experience record (114 bytes)

| Offset | Size | Meaning |
|---|---|---|
| 0 | 1 | State in memory: 0 free, 1 waiting for its outcome, 2 graded (only graded records are written) |
| 2 | 4 | Net id |
| 6 | 4 | Number of inputs n |
| 10 | 4 x 25 | Input values (integers; the first n are used) |
| 110 | 4 | Outcome class (section 6) |

`EXPER0.DAT` (checked 2026-12-02): all 7884 records are graded; per net, squad nets 1..11 have
187, 66, 7, 5, 55, 89, 153, 325, 48, 45 and 511 records, unit nets 101..112 have 411, 345, 19,
888, 492, 987, 991, 272, 81, 783, 182 and 942. By class: 647, 2246, 641 in row 0 (bad, even,
good) and 396, 3589, 365 in row 1. So the factory model knows little about squad actions 3 and 4
and unit action 103 (go prone), and row 1 (squads or units of kind 2, section 3) is more than half
the data: kind 2 is a common kind of unit, not a rare one.

In memory there are 100 slots (`0x276BD4`). When all are taken, the waiting ones are given up
without a grade.

## 2. Where the AI runs

- The battle's main tick (TACP `0x116B0`) calls, in this order: the squad layer (`0x93C70`), the
  unit layer (`0x8E770`), the attack layer (`0x89230`) and, in real time only, the psionic layer
  (`0x91C90`). It then always calls the danger-map update (`0x9B140`).
- In turn-based mode these run only during the turn of the side the AI controls. In a multiplayer
  game only the host runs them.
- Each layer does a small slice of work per tick and keeps its place between ticks:
  - squad layer: one decision **stage** (section 4) for one squad per tick;
  - unit layer: one unit per tick, cycling through organisations 0..27;
  - danger map: one enemy unit per tick, cycling through organisations.
  So a squad needs about 12 ticks for a full decision, and the cost of the AI does not grow with
  the number of units per tick.
- A unit takes part only if it exists, has health above 0 and is conscious (stun below health),
  and a flag at unit +0x7C is clear (open question 3: which units have it set). Units are
  grouped by their organisation (unit +0x20) and squad (unit +0x26).
- All decisions are carried out by putting **commands into the same command queue** the game uses
  for other input (TACP `0x21180` allocates an entry; byte +4 is the command, +5 the unit). The
  AI never moves units directly.

## 3. The model ("nets")

`BRAIN.DAT` is a dump of 25 net records of 22,236 bytes each; a record with id 0 is unused. Each
net belongs to one action: 23 are used (ids 1..11 for the squad actions, 101..112 for the unit
actions).

| Offset | Meaning |
|---|---|
| 0 | Net id |
| 4 | Number of inputs (at most 25) |
| 8 | Number of outcome classes seen so far (at most 6) |
| 12 | 6 class blocks of 3704 bytes |

A class block holds, for each input, 12 floats: the input's minimum, its range, and 10 histogram
bins (stored as log-likelihoods after training); then one float (the "out of range" penalty, see
below); then a 25 x 25 float matrix.

Classes: class = 3 x row + outcome. The outcome is 0 bad, 1 even, 2 good (section 6). The row
(unit byte +0x41F for squad orders, +0x41E for individual orders, set when the order is given) is
0 or 1:

- squad layer: 1 when the squad has a live, conscious member of unit kind 2 (unit +0x0), else 0;
- unit layer: 1 when every unit the decision looks at (the units holding the same squad order) is
  of kind 2, else 0.

So kind-2 units (not identified, open question 3) learn and are scored separately from everyone
else. Six classes per net is exactly 2 rows x 3 outcomes.

### Scoring a situation (TACP `0x9F330`)

For each class block of the net:

1. For each input i, find its bin: `round((x_i - min_i) / range_i x 10)` (roughly; the exact
   rounding is open question 5). A bin from 0 to 9 gives that bin's stored value; below 0 gives
   minus the block's penalty value, above 9 gives plus the penalty value.
2. Combine the n values v with the block's matrix M: `q = sum over i, j of v_i x M_ij x v_j`.
3. The class weight is `exp(-0.5 x q)`.

The weights are divided by their sum, giving a probability per class. An action's **value** is
the expected outcome within the row of the order kind the action creates:
`value = (0 x P0 + 1 x P1 + 2 x P2) / (P0 + P1 + P2)`, between 0 and 2.

### Rebuilding the model (TACP `0x9FA40`)

From all records in `EXPERIEN.DAT`, for each net and class:

1. Ranges: for classes with fewer than 100 records every record is used; with 100 or more, a
   regular sample of them. Each input's minimum is (smallest value - 0.5), its range spans up to
   (largest value + 0.5).
2. Histograms: each record adds its weight to the bin of each of its inputs. The weight of a
   record is `exp(-0.0004 x age)`, where age is the number of records written after it, so recent
   experiences count most (half weight after about 1700 newer records).
3. Each bin becomes a smoothed log value (helper `0xA06D0`, open question 5); empty bins at
   either end take the value of the nearest non-empty bin. The penalty value comes from the
   class's record count, capped at 100.
4. The matrix starts as the identity; each record adds `w x v_i x v_j` for i != j (v = the
   record's bin values, w a second decay weight); off-diagonal entries are divided by the class's
   total weight, and the result goes through `0xA0850` (probably an inversion; open question 5).

`EXPER0.DAT` and `BRAIN0.DAT` come as a matching pair, so an implementation of this rebuild can be
checked by rebuilding `BRAIN0.DAT` from `EXPER0.DAT`.

### Nets in `BRAIN0.DAT`

| Net id | Inputs | Classes | Used by |
|---|---|---|---|
| 1 | 9 | 5 | Squad action 1 |
| 2..7 | 17 each | 3..6 | Squad actions 2..7 |
| 8 | 12 | 6 | Squad action 8 |
| 9, 10 | 16 | 5, 6 | Squad actions 9, 10 |
| 11 | 9 | 5 | Squad action 11 |
| 101..112 | 25 each | 6 | Unit actions 101..112 |

Input ranges in `BRAIN0.DAT` go from 1 (an input that never varied for that class) to about
1.8 x 10^9 in nets 3, 5, 6, 7, 101, 102, 105, 107 and 110: some input can take very large values
(an absolute time or an unset marker, probably). Which input it is belongs to open question 2.

## 4. Squad layer (TACP `0x93C70`)

### The cycle

The routine walks organisations 0..27 and, within each, its squads (the list is rebuilt for each
organisation by `0x9BE50`, see "Squads"). For the current squad it runs one stage per tick,
following a stage list:

- normal battles: actions 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, then the final stage;
- when two scenario values (`scenario.dat` +0x38 and +0x60) are both 1: actions 1..7, 11, final
  (no 8, 9, 10; open question 8 says which battles these are).

Actions 2..7 and 9..10 are evaluated once per **enemy group** (see section 7); those stages take
one tick per group.

For each candidate the stage computes its value V (section 3), then:

- keeps the best candidate seen so far (action, target, value);
- runs a running weighted draw: `total += V`, and the candidate replaces the current draw with
  probability `V / total` (by `random(999)` against `V x 1000 / total`). At the end each candidate
  has been drawn with probability proportional to its value.

### The final stage

1. **Give-up check** (`0x9A4D0`, skipped in the battles of the short stage list): from the squad's
   averages (unit +0x62, and a byte at +0x72), the best value found and the game speed, a chance
   that the squad drops what it is doing (its running orders are cancelled and it is queued for a
   fresh decision). Exact formula: open question 5.
2. Otherwise `random(999) < 800` (an 80% chance) takes the best candidate; else the weighted draw.
3. **Keep or replace** (`0x953B0`): a squad with no running order always takes the new one. One with
   a running order changes only if that order's value was 0 and the new one is positive, or if
   new value / running value > 1.5.
4. The chosen action is carried out (below).

### Actions

| Action | Net | Target | What it does (as far as established) |
|---|---|---|---|
| 1 | 1 | An area | **Explore.** Among the line-of-sight blocks within 50 tiles horizontally and 2 levels vertically of the squad's centre, picks those its side has visited least (a per-side visit counter per block, raised by one per unit per decision cycle), tries up to 20 of them at random until one has a route, and moves the squad there |
| 2..7 | 2..7 | An enemy group | **Move on an enemy group**, six variants = 3 movement kinds (group-move commands 0x18, 0x19, 0x1A) x 2 settings (both behaviour values 1 or both 2). Each squad member also registers as a "target" of the experience for the enemies in that group |
| 8 | 8 | An area | **Withdraw to safety.** Picks at random among the reachable blocks with the lowest danger for its side and moves there with fixed settings (1, 2) |
| 9, 10 | 9, 10 | An enemy group | Two variants (0, 1) of a second kind of action on an enemy group, using its own route and move commands. Not identified yet (open question 1) |
| 11 | 11 | The squad's area | Squad-wide action with fixed settings (1, 1) and no movement command; inputs include how many members are of unit type 2. Not identified yet |

Movement goes over line-of-sight blocks (TACP `0x9D250`): a shortest-route search from the
squad's block to the target block, where the cost of a link grows with the danger of the block it
enters, `cost = (link cost + slope term) x (danger / K + 1)`. So squads avoid areas their side
considers dangerous, and give up targets they cannot reach.

When an action is carried out, every squad member gets:

- the order (target block, net id, experience slot),
- the order's value (unit +0x424) and whether it was the best (80% branch) or drawn (unit +0x429),
- a deadline: now + the longest time any member needs to reach the target (estimated from its
  speed) + 250 ticks (about 7 s).

### Squads

- Before each organisation's turn in the cycle (`0x9BE50`), units that are alone in their squad
  (and not under individual control, see section 5) join the nearest squad that has fewer than
  6 members. So **squads have at most 6 units** and lone units merge into them.
- Each unit also carries a second squad number (unit +0x412). The decision is evaluated with the
  two swapped (`0x94EB0`), and when a decision is carried out units whose two numbers differ get
  a "change squad" command (0x10, `0x94F30`). How the second number is chosen is open
  question 9.

## 5. Unit layer (TACP `0x8E770`)

Runs for units with the "individual control" byte (unit +0x46C) set and not already in a later
order state (unit +0x475 <= 2). One unit per tick.

1. Outcomes of finished individual orders are graded first (`0x90C50`, section 6).
2. The unit's nearest enemy group is found. If no enemy group is known to its organisation, the
   unit only gets a "stand by" (`0x91410`).
3. Units of type 2, 4 or 9 (unit +0x0) do not use the model: when idle they run a fixed routine
   (`0x8F3F0`).
4. Otherwise the 25 inputs are computed (`0x91470`: the unit's stance, behaviour settings, health,
   speed, the squad's state, its position relative to the enemy group, the danger around it, the
   weapon-effectiveness sums of its own and the enemy's weapons, the range of its weapons, ...;
   the full list is open question 2), and each of the 12 actions is scored with its net.
5. Selection as for squads: 80% best, 20% weighted draw. For civilians (organisation 27), or when
   all values are 0, the default is action 112.
6. A running individual order is replaced only if new value / running value > 1.25 (or the running
   value was 0 and the new one positive).

| Action | Command | Effect |
|---|---|---|
| 101 | 3 (0) | Body state 0 (standing, probably) |
| 102 | 3 (1) | Body state 1 (kneeling) |
| 103 | 3 (2) | Body state 2 (prone) |
| 104 | 4 | Movement setting (unit +0x222) up by one, capped |
| 105 | 4 | Movement setting down by one |
| 106 | 13 | Toggle a setting (unit +0x22A) when it is off |
| 107 | 13 | Toggle the same setting when it is on |
| 108 | 22 | Cycle the behaviour setting (unit +0x226, values 0..3) one way |
| 109 | 22 | Cycle it the other way |
| 110 | 1 | Move to a position found by `0x8FB80` (probably the nearest cover from the enemy group) |
| 111 | 1, then 3 (2) | Move to a position found by `0x8F7F0` (probably away from the enemy), then go prone |
| 112 | 1 | Move back to the unit's start position (unit +0xD8..+0xDC) |

The deadline of an individual order is now + travel time (from `0x90990`); a squad order the unit
also holds has its deadline pushed back by the same amount.

The meaning of the settings at +0x222, +0x224, +0x226 and +0x22A (set by commands 4, 13, 22 and by
the squad command 0x1D) is open question 4. The player's agent panel in the original has movement
speed, stance, firing mode and an aggression setting, which these very likely are.

## 6. Grading outcomes

Each order has an experience slot (0..99) and two tallies for it (`0xEA0EC`, `0xEA1B4`):

- **Damage taken**: when a unit is hit, the damage is added to the "taken" tally of each order the
  victim holds (`0x95880`, called from the damage routines; consecutive hits of one burst are added
  up first).
- **Damage dealt**: the same damage is added to the "dealt" tally of each order the attacker holds.
  Stunning or killing a unit (`0x6C090`) also adds the victim's health to the "dealt" tally of the
  attacker's squad order.

When an order's deadline passes (squads `0x95080`, units `0x90C50`), its outcome is:

- if nothing was taken: 1 (even) when nothing was dealt either, 2 (good) when something was;
- otherwise r = dealt / taken: r <= 0.58 is 0 (bad), r <= 1.71 is 1 (even), above is 2 (good).

(For individual orders in row 1, the kind-2 row, the measure is a time difference compared with
-20 and +20 instead; open question 6.) Unit orders are graded only 1 time in about 10 (`random(999) < 100`)
when nothing was dealt or taken; otherwise the experience is dropped, which keeps "nothing
happened" from flooding the data. Units of type 2, 4 and 9 are never graded.

The graded record goes to the experience buffer and from there into `EXPERIEN.DAT` (section 1).
So the AI learns which actions, in which situations, tend to end with it dealing more damage than
it takes.

## 7. What the AI knows

### Enemy memory

Per unit, for each organisation (all at fixed offsets per organisation inside the unit record):
the time the organisation last saw the unit (+0x2C2, -1 never), the block where it was seen
(+0x332), a movement-rate figure used for uncertainty (+0x386, at least 3), and the weapon or ammo
it was seen holding in each hand (+0x3BE, +0x3DA). Who writes these, and when, is open question 3.

### Enemy groups (TACP `0x9CAC0`)

For an organisation: every unit it has seen and is hostile to (relation table at `0x1D3428`
against a threshold; for civilians every non-civilian unit counts) is placed at the block where it
was last seen, with an uncertainty that grows with the time since: radius ~ (movement figure x
elapsed time / 10) / 8. Close entries are merged pairwise (closest first, same level or
connected), averaging positions, until the closest pair is farther apart than their combined
uncertainty. Each remaining cluster is one **enemy group**; every enemy unit records which group
it belongs to for each organisation.

### Danger map (TACP `0x9B140`)

Each line-of-sight block holds a danger value per side (block +0x62 + 2 x side; built in a second
buffer at +0x72 and swapped in when a full pass ends). For each remembered enemy it adds to every
block the enemy could have reached since it was last seen (a flood over the block graph, radius
growing with elapsed time; the memory is dropped after 250 cost units) an amount proportional to
how effective that enemy's remembered weapons have been against this side's units (from the
weapon tables; 50 when nothing is known) divided by the number of blocks covered.

### Weapon effectiveness (`WEAPEXP.DAT`)

Two tables of 44 x 26 x 15 bytes, index `weapon x 390 + armour class x 15 + target class`:

- weapon: the weapon or ammo type that hit;
- armour class (`0x9BD70`): for humanoids the armour item worn on the body part (1..15, 0 none);
  for other bodies 16..20 or 21..25 from the armour value / 10;
- target class: victim unit +0x22 (probably its damage modifier type).

On each hit the entry becomes `(9 x old + 4 x (60 x damage / weapon's nominal damage)) / 10`,
clamped to 0..255. A weapon that always does its nominal damage settles at 240. The first table
is updated from the attacker's point of view, the second from the victim's (they differ because
only the side whose turn it is updates in turn-based play). The tables feed the danger map, the
model inputs and the attack layer.

## 8. Attack and psionic layers (partly analysed)

- **Attack layer** (`0x89230`, the largest AI routine): per organisation, one unit per tick, for
  units with the byte at +0x2B8 set. It ranks targets and weapons using the weapon tables, and
  also deals with items lying on the map. Not analysed in detail (open question 10).
- **Psionic layer** (`0x91C90` with `0x91ED0`): one unit per tick; decides whether to start a
  psionic attack and which kind and target (attack types tried in random order, cost against the
  unit's psi energy). Not analysed in detail.
- `0x874F0` / `0x88F20`, which also run every tick, are not AI: they process running psionic links
  (panic, control and so on).

## 9. Civilians

Civilians (organisation 27) go through both layers like everyone else, with these differences:

- every non-civilian unit counts as a threat to them;
- squad actions 2..7, 9 and 10 return no candidate for them, so they choose between exploring (1),
  withdrawing to the safest area (8) and the squad-wide action (11);
- in the unit layer their default is "go back to the start position" (112);
- they route around the danger map like any squad.

This is why civilians in the original drift around and get out of the way, rather than walking
into fights.

## 10. How this shows in the game

- Aliens and humans act as **squads of up to 6** that move together; lone survivors join others.
- A squad's choice depends on the situation the model sees, so the same squad will sometimes
  advance, sometimes hold or withdraw. About one decision in five is a weighted random pick, which
  keeps it unpredictable.
- Orders stick: a squad moving on you keeps going until its deadline (travel time + about 7 s) or
  until something clearly better (1.5x) turns up.
- Squads **remember** where they last saw your agents and how well armed they were. They avoid
  routes through areas you hold with weapons that have hurt them, and they search where you might
  have gone, not where you are.
- The AI **adapts to your campaign**: weapons that keep hurting a given armour become more feared,
  and actions that went badly become less attractive after the next battle's rebuild. Starting a
  new game resets it to the factory state.
- The per-unit layer constantly adjusts stance, speed and behaviour settings, and makes short moves
  to cover or back to safety.

## 11. Comparison with OpenApoc

OpenApoc (`game/state/battle/ai/`, as of fork master `ea7eac0f`) shares nothing with this design:

- **No model, no learning.** OpenApoc never reads `BRAIN0.DAT`, `EXPER0.DAT` or `WEAPEXP0.DAT` and
  keeps no AI state in saves.
- **Hand-written scores.** `UnitAIVanilla` picks the attack with the highest
  `chance to hit x damage / time` from its own approximations (damage x 1.5 against the target's
  leg armour, a made-up hit chance, grenades assumed to hit 80%, psi attacks scaled by 64/16/8).
  None of these figures has a source in the original.
- **Group AI by unit type.** The extractor (`extract_agent_types.cpp`) hard-codes each unit type as
  Civilian, Loner or Group. The original has no such table: everyone is in squads, and individual
  control is a per-unit flag (open question 3 for where it comes from).
- **Squads:** `TacticalAIVanilla` sends up to 3 groups per think to the centre of a random
  reachable block, with nearby squad members; no exploration memory, no danger, no targets.
- **Knowledge:** OpenApoc's AI uses the live `visibleEnemies` sets; it has no memory of last-seen
  positions, no uncertainty and no danger map.
- **Civilians** get no decisions from `UnitAIVanilla` and only random patrols (50% walking, 50%
  running) from the tactical AI. They do not avoid danger.
- **Order persistence:** OpenApoc re-thinks on fixed timers and events; the original keeps orders
  until a deadline or a 1.5x (1.25x) better option.

Bugs found in OpenApoc's AI while comparing (moot once replaced, but they explain what players
see now):

- `TacticalAIVanilla::think`: the retreat roll compares `random(100)` with an integer division
  that is always 0 or negative, so AI sides **never retreat**.
- `UnitAIHelper::getFallbackMovement`: the roll is inverted (it falls back with 100 - chance), and
  the "closer than 6 tiles" term uses `min(0, 6 - distance)`, so being close lowers the chance
  instead of raising it.
- `UnitAIHelper::getRetreatMovement`: inverted too; the chance equals morale, so the bravest units
  retreat most (only reached with `forced`, so latent).
- `UnitAIHelper::getTakeCoverMovement`: not implemented; it makes the unit go prone and logs
  "Implement take cover" every time.
- `UnitAIVanilla::routine`: meant to put the longest-range weapon in the right hand, but never
  stores the weapon it finds, so it never swaps.
- `UnitAIBehavior` and `UnitAIHardcore` are empty.

## 12. Battle unit fields used by the AI

Unit records: 60 x 0x49C bytes at TACP `0x109ED0` (same in both builds). Confidence: **high**
where the use is unambiguous, otherwise marked.

| Offset | Meaning |
|---|---|
| +0x00 | Unit kind; -1 empty. Kinds 2, 4, 9 skip the model in the unit layer and are never graded (meaning not identified) |
| +0x20 | Organisation (0..27; 27 civilians) |
| +0x22 | Target class for the weapon tables (probably the damage modifier type) |
| +0x24 | Controlling side (must be the side whose turn it is, or real time) |
| +0x26 | Squad |
| +0x32, +0x34 | Items in the two hands (index into the item table at `0xEA2BE`, 0x30 bytes each) |
| +0x45 | Body kind for armour classes (0 humanoid with armour items, 1, 2 other) |
| +0x62 | A stat averaged in squad inputs (36..70 in the factory data) and compared with a per-organisation byte at +0x3F6 when deciding which units an organisation counts (unknown) |
| +0x64 | Health |
| +0x7C | Excluded from the AI when set (unknown which units) |
| +0x80 | Stun damage (conscious while below health) |
| +0x100 | Speed-like stat (0: cannot act; travel time uses a third and half of it) |
| +0xAA, +0xAC, +0xAE | Position x, y, z |
| +0xD8..+0xDC | Start position (unit action 112) |
| +0x222, +0x224, +0x226, +0x22A | Behaviour settings (section 5) |
| +0x2B8 | Takes part in the attack layer |
| +0x2C0 | Current line-of-sight block |
| +0x2C2 + 4 x org | Time last seen by that organisation (-1 never) |
| +0x332 + 2 x org | Block where last seen |
| +0x386 + 2 x org | Movement figure for the uncertainty radius |
| +0x3BE + org, +0x3DA + org | Weapons seen in its hands |
| +0x412 | Second squad number (section 4) |
| +0x414 + org | Enemy group this unit belongs to, for each organisation |
| +0x41A, +0x41C | Individual and squad order: target block, -1 none |
| +0x41E, +0x41F | Row of each order (section 3) |
| +0x420, +0x424 | Value of each order |
| +0x428, +0x429 | Each order was the best (1) or drawn (0) |
| +0x42A, +0x42E | Deadlines |
| +0x432, +0x434 | Experience slots |
| +0x436 | Up to 20 experience slots of enemy orders that target this unit |
| +0x45E..+0x46A | Squad data copied when joining a squad |
| +0x46C | Individual control (unit layer) |
| +0x475 | Order state |

## Addresses

TACP, GOG build, with the v1.0 twin found by `compare_semantics.py`.

| GOG | v1.0 | What |
|---|---|---|
| `0x116B0` | `0x11620` | Battle main tick |
| `0x14AF0` | `0x14948` | Battle start: weapon tables, model load or rebuild |
| `0xB20B0` | `0xB3B28` | Battle end: experience trim, model rebuild, `BRAIN.DAT` write |
| `0x93C70` | `0x95490` | Squad layer |
| `0x8E770` | `0x8FD58` | Unit layer |
| `0x89230` | `0x8A524` | Attack layer |
| `0x91C90` | `0x9341C` | Psionic layer |
| `0x9B140` | `0x9CC14` | Danger map |
| `0x9CAC0` | `0x9E5BC` | Enemy groups |
| `0x9D250` | `0x9ED80` | Route over line-of-sight blocks, danger-weighted |
| `0x9F330` | `0xA0FB0` | Score a situation with a net |
| `0x9F4F0` | `0xA1148` | Start an experience (state 1) |
| `0x9F5F0` | `0xA124C` | Grade an experience (state 2) |
| `0x9F680` | `0xA12A4` | Append graded experiences to `EXPERIEN.DAT` |
| `0x9F700` | `0xA1324` | Keep the newest 10000 experiences |
| `0x9F8A0` | | Find or create a net by id |
| `0x9FA40` | `0xA15F4` | Rebuild the model from `EXPERIEN.DAT` |
| `0x9D140` / `0x9D1D0` | | Write / read `WEAPEXP.DAT` |
| `0x95880` | `0x97108` | Damage tallies and weapon-table update on each hit |
| `0x95080` | `0x96908` | Grade squad orders |
| `0x90C50` | `0x92354` | Grade unit orders |
| `0x9A4D0` | `0x9BF90` | Squad give-up check |
| `0x953B0` | `0x96C3C` | Keep or replace a squad order |
| `0x9BE50` | | Squad list per organisation; lone units join squads; visit counter |
| `0x96BB0`, `0x96C50`, `0x96F50` | `0x98530`, `0x985D0`, `0x988E0` | Action 1: value, inputs, execute |
| `0x97370`, `0x974D0`, `0x98010` | `0x98CEC`, `0x98E4C`, `0x999E8` | Actions 2..7 |
| `0x98300`, `0x983B0`, `0x98A20` | `0x99CE0`, `0x99D88`, `0x9A424` | Action 8 |
| `0x98C00`, `0x98D70`, `0x995F0` | `0x9A60C`, `0x9A77C`, `0x9B058` | Actions 9, 10 |
| `0x99D40`, `0x99DE0`, `0x9A0B0` | `0x9B7E0`, `0x9B880`, `0x9BB5C` | Action 11 |
| `0x91470` | `0x92BAC` | Unit layer inputs |
| `0x9C600` | | Give a squad its behaviour settings (command 0x1D) and a group move (0x18 / 0x19 / 0x1A via `0xA1610` / `0xA1760` / `0xA18B0`) |

UFO2P, GOG build: `0xA61E0` new game copies, `0xA5F40` save, `0xA6040` load. Strings: TACP
`0xE0C98` `TACDATA/BRAIN.DAT`, `0xE3104` / `0xE32AC` `TACDATA/EXPERIEN.DAT`, `0xE327C`
`TACDATA/WEAPEXP.DAT`.

Constants: selection `random(999) < 800`; replace ratios 1.5 (`0xE3220`) and 1.25 (`0xE31EC`);
grade thresholds 0.58 and 1.71 (`0x93C04`, `0x891D4`); deadline +250 ticks; experience decay
0.0004 (`0xE32D7`); scoring factor 0.5 (`0xE32A0`).

## Open questions

1. What squad actions 9, 10 and 11 do (executors `0x995F0`, `0x9A0B0`), and what the three
   group-move commands 0x18, 0x19, 0x1A mean.
2. The meaning of every model input (extractors `0x96C50`, `0x974D0`, `0x983B0`, `0x98D70`,
   `0x99DE0`, `0x91470`). Without these the shipped model cannot be used.
3. Who sets unit +0x7C, +0x46C (individual control), +0x2B8 (attack layer) and the kinds at +0x0;
   where +0x62 comes from; who writes the enemy memory fields and when (sighting code).
4. The behaviour settings +0x222, +0x224, +0x226, +0x22A and commands 3, 4, 13, 22, 0x1D, 0x22,
   0x23: map them to the original's agent panel (movement, stance, fire mode, aggression) and to
   OpenApoc's `MovementMode`, `KneelingMode`, fire and behaviour settings.
5. Numerics: bin rounding, the bin smoothing (`0xA06D0`), the matrix step (`0xA0850`), the second
   decay weight, the penalty value, and the give-up formula (`0x9A4D0`, uses `pow`). Check by
   rebuilding `BRAIN0.DAT` from `EXPER0.DAT`.
6. The unit layer's outcome measure for row 1 (kind-2 units; time-based, thresholds -20 and +20).
7. Why the user's `BRAIN.DAT` was unchanged after a battle that added 5 experiences: identify the
   two flags tested at battle end (`0x27A805`, `0x1B7BAC` is multiplayer).
8. Which battles use the short stage list (`scenario.dat` +0x38 and +0x60 both 1).
9. How the second squad number (+0x412) is chosen (`0x9C350`, `0x9A890`), and whether v1.0's extra
   squad-swap calls change behaviour.
10. The attack layer (`0x89230`, `0x8AE20`, `0x8D130`): target choice, weapon choice, firing mode,
    throwing, picking up items; and whether it also runs X-COM agents' own fire.
11. The psionic layer (`0x91C90`, `0x91ED0`).
12. Panic and berserk: not found in these routines; OpenApoc's `UnitAILowMorale` has no known
    source. Find the original's morale behaviour.
13. Real-time pacing: how the game-speed factor (`0xE6C24`) scales the per-tick work, so OpenApoc
    can match the decision rate.
