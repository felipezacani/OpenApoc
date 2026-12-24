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

## 4. The states (`0xB1B70`, `0xB1860`, `0xB16A0`, `0xB15B0`, `0xB1C70`)

On entering a state from normal, the unit's behaviour and fire mode settings are saved. A unit in
a state takes no orders from the player and is left out of every AI layer
([battle-ai-spec.md](battle-ai-spec.md) section 8, "Morale state").

1. **Panicked (1):** movement pace set to running, behaviour to the safest setting; the fire mode
   is kept. Message "Unit has panicked" (TACP string 24.11).
2. **Panicked, running (2):** runs away from the enemies the organisation sees (battle-ai-spec.md
   section 8). Message "Unit has panicked".
3. **Berserk (3):** aggressive behaviour, automatic fire; runs to a random nearby tile when it has no
   target. Message "Unit has gone berserk" (24.10).
4. **Frozen (4):** safest behaviour, no fire; stays. Message "Unit has frozen" (24.9).
5. **Back to normal:** the saved settings are restored, the state is cleared and morale +20.
   Message "Unit has stopped panicking" (24.12).

None of the states drops the items in the unit's hands.

## 5. Psionic links (`0x874F0`, table `0x1C6F20`)

A running link acts on its target once per link step, every 19 original ticks (76 OpenApoc
ticks). Per step, in real time (game speed 1):

- **panic** (link kind 9) lowers the target's morale by 8 and does nothing else;
- **stun** (kind 8) raises the target's stun by 8 and checks whether it falls unconscious;
- **control** (kind 6) changes the target's side when it takes hold (section 6).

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
- **States** (section 4): OpenApoc had no separate state 1; it is now `MoraleState::Panic`, which
  OpenApoc's low-morale AI treats like frozen. What the states do is still OpenApoc's own
  low-morale AI (a documented difference, README "Battle AI").
- **Mind Shield** (section 7): OpenApoc gave +20 per shield switched on with the use button,
  stacking, wherever it was carried, and took it away at once.

Not followed on purpose:

- the brainsucker's death counted twice for morale (section 2.2);
- morale above 100 after "back to normal" (+20 on top of a raised morale): the fork caps it at 100.

OpenApoc extra kept as an option (off by default): `OpenApoc.NewFeature.PanicDropsItems`, a unit
that panics or freezes drops what it holds half of the time.

- **Link rate** (section 5): OpenApoc stepped links every 72 ticks and stunned by 7 a step; now
  every 76 ticks (19 original ticks) and by 8.

Not changed: in turn-based play OpenApoc repeats a link's step until the attacker's energy runs
out (the fork's turn-based psionics, [battle-ai-spec.md](battle-ai-spec.md)); the original runs its
link steps during the 400 ticks it simulates between rounds.
