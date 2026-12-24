# Morale, panic and psionics in battle: behaviour of the original game

Reverse-engineered behaviour notes, written from analysis of the original executables. They contain
no original code, decompiler output or disassembly; the raw analysis artifacts stay in the private
reverse-engineering workspace and must not be copied into OpenApoc.

## Source

- Analysed in the patched GOG build (`TACP.EXE` SHA-1 `48ef00969d8880a0a152de1b652853fa7ac27393`),
  2026-12-24. Addresses are GOG addresses.
- Leads from [vanilla-audit/battle-effects.md](vanilla-audit/battle-effects.md) sections 2.3 to
  2.9, each re-read in the program before writing it here.
- The original counts time in ticks of 1/36 s; OpenApoc's ticks are 1/144 s, so one original tick
  is 4 OpenApoc ticks. `random(n)` below returns 0 to n inclusive.

## 1. The values involved

Each battle unit has (OpenApoc's names in brackets):

- **morale**, 0 to 100, 100 at the start of a battle (`modified_stats.morale`);
- **bravery** as the original stores it, 1 to 10 for X-COM agents (OpenApoc keeps bravery x 10, so
  the original's value is `bravery / 10`); written **b** below;
- a **morale state**: 0 normal, 1 panicked, 2 panicked and running away, 3 berserk, 4 frozen
  (`moraleState`);
- **rank**, 0 rookie to 6 commander, and a squad number.

## 2. What changes morale (`0xB1E50`)

### 2.1 Wounds

Each hit that takes health (the damage routine `0x5F240`) costs the unit

    loss = (15 - b) x (damage x 50 / max health) / 10

with integer division at each step, and morale does not go below 0. Example: b = 5, max health 50,
a 20-point hit: (10 x 20) / 10 = 20 morale. Bleeding does not cost morale (it takes health
directly, see [wounds-spec.md](wounds-spec.md)).

### 2.2 A unit dies

When a unit dies (`0x60080`) or is brainsucked (`0x6C090`), with r the dead unit's rank:

- S is the sum of (rank + 4) over the living units of the dead unit's organisation, plus (r + 4)
  for the dead unit itself;
- every living unit with b > 0 of the **same organisation** loses
  `(12 - H) x ((15 - b) x ((r + 4) x 100 / S) / 10) / 10`, where H is the highest rank among the
  living units of its own squad (itself included); morale does not go below 0;
- every living unit with b > 0 of an organisation **hostile** to the dead unit's gains
  `min(r + 4, (r + 4) x 15 / S)`, up to 100.

Nothing depends on who made the kill: there is no bonus for the killer and no penalty for killing
a friend. A rookie's death in a squad of 6 rookies (S = 24) costs a b = 5 rookie
12 x (10 x 16 / 10) / 10 = 19 morale; each enemy gains min(4, 2) = 2.

Brainsucking: the original runs the death rule for the **brainsucker** both when it succeeds and
again when the brainsucker dies straight after. Counting the same death twice is not followed (see
section 8).

## 3. The morale check

### 3.1 Real time (`0xB1460`)

Every 100 original ticks (400 OpenApoc ticks), for every unit that is alive and conscious, whoever
controls it:

1. **Morale above 30.** A unit in a low-morale state returns to normal (section 4.5). Otherwise
   nothing happens.
2. **Morale 30 or less, state normal.** If `random(30) >= morale` the unit breaks, so the chance is
   (31 - morale) / 31. The state is chosen by x = `random(9) - morale`:
   x >= 6 frozen (4), x >= 3 berserk (3), x >= 1 panicked and running (2), otherwise panicked (1).
   So frozen is the most likely result at very low morale, and from morale 9 up the result is
   always state 1. The unit is deselected.
3. **Morale 30 or less, already in a state.** Morale +5. Above 30 now, the unit returns to normal
   (section 4.5); otherwise its state carries on.
4. After the choice, two substitutions: berserk with no loaded weapon in either hand becomes
   frozen; states 1 and 2 become frozen for the Multiworm egg, Chrysalis, Queenspawn and Corporate
   Boss (battle kinds 1, 5, 12 and 21), which cannot move.

### 3.2 Turn based (`0xBFB90`, from `0xBFA00`)

At the start of a side's turn, for each of its units that is alive and conscious:

1. **Morale above 30:** as in real time.
2. **Morale 30 or less, state normal:** the unit breaks if `random(40) >= morale` (a chance of
   (41 - morale) / 41), with the same state roll and substitutions; then morale +10 **whether or
   not it broke**.
3. **Morale 30 or less, in a state:** morale +20; above 30 now, the unit returns to normal.

## 4. The states

Real time: `0xB1B70` (1), `0xB1860` (2), `0xB16A0` (3), `0xB15B0` (4), `0xB1C70` (back to normal),
all from the check `0xB1460`. Turn based: `0xC0E10` (1), `0xC0770` (2), `0xBFF00` (3), `0xBFD40`
(4), from `0xBFB90`.

**The state routine runs again at every check the state lasts** (sections 3.1 step 3 and 3.2
step 3: when morale is still 30 or less after the +5 or +20, the check calls the state's routine
again, with the substitutions of 3.1 step 4). So a berserk unit that loses its weapon is frozen at
the next check, and a unit running away picks its way again.

On entering a state from normal, the behaviour (unit +0x222) and fire mode (+0x226) settings are
saved (+0x7D, +0x7E). A unit in a state takes no orders from the player and is left out of every
AI layer ([battle-ai-spec.md](battle-ai-spec.md) section 8, "Morale state"). The engine's own
per-tick routines still run for it: the automatic target choice (`0x67B60`) and the fire routine
(`0x60C00`) shoot at a chosen target when the fire mode allows it; the movement routine moves it
along its path.

### 4.1 Real time

1. **Panicked (1):** movement pace (+0x21E) running, behaviour safe (0); the fire mode is kept.
   Nothing else: the routine gives no move order. Message "Unit has panicked" (TACP string 24.11)
   when the state is new.
2. **Panicked, running (2):** takes the first 10 units (in unit order) that are alive, seen by the
   unit's side and hostile to it either way. From the unit's line-of-sight block (+0x2C0) it steps
   to the linked block whose centre has the largest sum of distances to those units (the first
   such link on a tie; with no enemies every sum is 0, so it takes the first link), 10 times, and
   heads for the centre of the block it reached after 9 steps (the 10th step is computed but not
   taken; it may bounce between two blocks). No move when that is its own block or it has no
   links. Then pace running, behaviour safe, fire mode none. The distance is the map distance of
   `0x1F1F0`: with h = 2 x the longer plus the shorter horizontal difference and v = 2 x the height
   difference, (2 x the larger of h and v + the smaller) / 2. Message "Unit has panicked".
3. **Berserk (3):** behaviour aggressive (2), fire mode automatic (1). With no current target
   (+0x258) it fires at a random spot (+0x292..+0x296, which the fire routine `0x60C00` fires at
   until the unit has a target): x and y each `random(20) - 10` tiles from the unit, the level
   `random(2) - 1` from its own, kept on the map. With a target it shoots at it as the engine
   does, with the berserk aiming penalty of `0x80110` (the units lane's aiming rule). It does not
   move by itself. Message "Unit has gone berserk" (24.10).
4. **Frozen (4):** behaviour safe, fire mode none. The movement routine (`0x461DF`, turn-based
   twin `0xBEC9A`) stops a frozen unit once it reaches the next tile; its destination (+0x214..
   +0x218) is kept. Message "Unit has frozen" (24.9).
5. **Back to normal:** the saved settings are restored, morale +20 with no cap, the state is
   cleared; a berserk unit's random spot is cleared; a frozen unit that is not at its destination
   sets off for it again (`0x4F280`, `0x4F0E0`). Message "Unit has stopped panicking" (24.12).
   The movement pace is not restored: it is the current pace, not the movement setting (+0x224);
   OpenApoc has one setting for both, so the fork gives back the movement setting.

Morale limits: morale is a byte. It is set to 100 at the start of a battle, the gain from deaths
(section 2.2) stops at 100, and losses stop at 0; the +10 of the turn-based check (3.2) only comes
at 30 or less. The +20 of back to normal (`0xB1C70`, turn-based `0xC1280`) has no cap: a unit in a
state whose morale deaths raised above 80 ends above 100, at most 120.

None of the states drops the items in the unit's hands, and none cancels what the unit was doing:
a panicked or berserk unit keeps walking its path.

### 4.2 Turn based

The state's routine runs at the check at the start of the unit's side's turn; the game centres on
the unit and shows it for a moment when the player's side can see it, with the state's message
**every turn** the state lasts. Each routine ends with the unit's time units at 0 (+0x5A), so the
state takes the unit's whole turn.

1. **Panicked (1):** behaviour safe, pace running; it moves to the tile the engine's behaviour
   positioning (`0x67110`, `0x673A0`) picks for it, if any; then its turn is over.
2. **Panicked, running (2):** the same choice of block as in real time; it runs there with its
   time units; then its turn is over and pace, behaviour and fire mode go back to what they were
   (the state stays).
3. **Berserk (3):** behaviour aggressive, fire mode automatic; the engine picks its target
   (`0x67B60`). It fires at the target, or with none at a random spot `random(20) - 10` tiles away
   in x and y **on its own level**, again and again while it has the time units for a shot
   (the shot's cost from the weapon and the unit's time units, at least 1); then its turn is over,
   the settings go back and the target is cleared. Without a weapon it only shows.
4. **Frozen (4):** its turn is over.

## 5. Psionic links (`0x874F0`, table `0x1C6F20`)

A running link acts on its target once per link step, every 19 original ticks (76 OpenApoc
ticks). Per step, in real time (game speed 1):

- **panic** (link kind 9) lowers the target's morale by 8 and does nothing else;
- **stun** (kind 8) raises the target's stun by 8 and checks whether it falls unconscious;
- **control** (kind 6) changes the target's side when it takes hold (section 6).

Each step also costs the attacker the link's upkeep from the table; without enough psi energy the
link ends. Cost and effect are multiplied by the game-speed value `0xE6C24`.

**Turn based.** During a side's turn the game-speed value is 0, so link steps cost and do nothing
(`0x116B0` calls `0x874F0` then only to keep links up to date). Between rounds `0xB6E50` runs 400
original ticks with the value set to 1; each of them calls the link step `0x874F0`, so every link
acts about 21 times a round (one step every 19 ticks, the count carried on), with the real-time
cost and effect: a panic link takes 8 morale a step, a stun link adds 8 stun, and a control link
pays its upkeep each step until the attacker's energy runs out. The same loop runs the per-second
step (`0x65A10`), Entropy (`0x222A0`) and bleeding.

## 6. Changing sides (`0x6C2C0`)

The same routine moves a unit to another side when mind control takes hold, when it ends and when
a brainsucker takes a unit. When the side really changes:

- a unit in a low-morale state returns to normal (section 4.5, so morale +20);
- then morale is raised to 40 if it is below;
- the unit's current time units are halved.

So a freed or newly controlled unit is never left at 0 morale to break at its next check.

## 7. Mind Shield (`0x65A10`, each second in real time)

Psi defence has a base value (the agent's stat) and a current value. Once a second:

1. if the current value is above the base, it falls by 1;
2. if either hand holds a Mind Shield (item class 2, subtype 5), the current value is set to
   base + 30, at most 200.

Nothing has to be switched on, two shields give the same +30 as one, a shield in the backpack does
nothing, and the bonus fades by 1 a second once the shield leaves the hand. In turn-based play the
same per-second step runs while the original simulates the 400 ticks between rounds.

## 8. Comparison with OpenApoc

Fixed in the fork (one commit per rule, see the commit messages and
[upstream-pr-candidates.md](upstream-pr-candidates.md)):

- **Panic link** (section 5): OpenApoc's panic case fell through into the stun case, so a panic
  link also stunned (7 a step in real time, 4 in turn-based play).
- **Side change** (section 6): OpenApoc set morale to 0 when control took hold and did nothing to
  the morale state or time units.
- **Wounds** (section 2.1): OpenApoc divided by 100 instead of 10.
- **Deaths** (section 2.2): OpenApoc's squad loss was `(110 - bravery) / (100 + leadership) x ...`
  in integer arithmetic, which is 0 for any bravery above 10; gains went only to the killer and
  its organisation, scaled by a leadership bonus; a teamkill cost the killer 20.
- **The check** (section 3): OpenApoc checked every 4 s with a chance of 100 - 2 x morale, picked
  one of three states at random, added 15 when a unit broke and 15 every 4 s, kept the state until
  morale reached 50, and skipped units under mind control.
- **States** (section 4): OpenApoc had no separate state 1, and its low-morale AI acted every 2 s
  with its own moves: frozen did nothing, running away went to a random neighbouring block,
  berserk shot at random friends within 5 tiles (1 in 5), at a random enemy or at a random tile
  and dropped no settings; entering a state cancelled what the unit was doing, and so did leaving
  it. Now each state sets the original's settings and acts at each morale check
  (`BattleUnit::setMoraleState`, `applyMoraleState`, `getPanicRunDestination`); between checks a
  unit whose fire mode allows it shoots at the nearest enemy its side sees (`UnitAILowMorale`); in
  turn-based play the state takes the unit's turn (`actLowMoraleTurnBased`, with the battle's
  turn order for low-morale units).
- **Mind Shield** (section 7): OpenApoc gave +20 per shield switched on with the use button,
  stacking, wherever it was carried, and took it away at once.
- **Back to normal above 100** (section 4.5): the fork capped the +20 at 100; now it has no cap, as
  in the original.
- **Link rate** (section 5): OpenApoc stepped links every 72 ticks and stunned by 7 a step; now
  every 76 ticks (19 original ticks) and by 8.
- **Turn-based links** (section 5): OpenApoc applied a panic or stun link at once, again and again
  (4 a time) while the attacker could pay the attack's full cost, and then dropped the link; a
  control link cost nothing after it took hold. Now links stay and step as in real time, 21 steps
  between rounds (`updatePsi` with the 1600 ticks of `TICKS_SIMULATED_PER_TB_ROUND`, from
  `updateTB`), paying the upkeep each step.

Not followed, and why:

- **Panicked (1)** (section 4.2 item 1 and 4.1 item 1): the engine's positioning is now ported
  ([battle-behaviour-spec.md](battle-behaviour-spec.md) sections 3 and 4). In turn-based play the
  panicked unit runs to the cover tile (`UnitAIBehavior::findCoverTile`, from
  `actLowMoraleTurnBased`); in real time it takes the positioning step as a safe unit
  (`UnitAILowMorale` calls `UnitAIBehavior::positioningDue`). OpenApoc had no such layer.
- **Target choice** (section 4): units in a state shoot at the engine's choice (`0x67B60`,
  `UnitAIBehavior::chooseTarget`, battle-behaviour-spec.md section 5); OpenApoc took the nearest
  enemy the side sees.
- **Line-of-sight block links** (section 4.1 item 2): the panic run now uses the links between
  blocks that are the same for every unit (`Battle::linkAvailable`, blocks that touch) and the
  blocks' centres, as the original's block table (`0x136148`: links at +0x14, count at +0x5C,
  centre at +0x10/+0x12); OpenApoc used the links and centres its pathfinding keeps per unit type.
  The unit heads for the tile nearest the centre that it can stand on.

All three are tested in `tests/test_og_behaviour.cpp`.

Not followed on purpose (an original bug): the brainsucker's death counted twice for morale
(section 2.2).

OpenApoc extra kept as an option (off by default): `OpenApoc.NewFeature.PanicDropsItems`, a unit
that panics or freezes drops what it holds half of the time.
