# Multiworms, Poppers, proximity mines and Boomeroids: behaviour of the original game

Reverse-engineered behaviour notes, written from analysis of the original executables. They contain
no original code, decompiler output or disassembly; the raw analysis artifacts stay in the private
reverse-engineering workspace and must not be copied into OpenApoc.

## Source

- Analysed in the patched GOG build (`TACP.EXE` SHA-1 `48ef00969d8880a0a152de1b652853fa7ac27393`),
  2026-12-24. Addresses are GOG addresses.
- Leads from the second vanilla audit (fork master `doc/vanilla-audit/second-audit.md`, items I2
  to I6), each re-read in the program.
- One original tick is 1/36 s, 4 OpenApoc ticks. Battle unit kinds as in
  [battle-ai-spec.md](battle-ai-spec.md) (unit +0x00): 3 Multiworm, 9 Popper.

## 1. A Multiworm dies (`0x60080`)

The death routine releases the Multiworm's Hyperworms (`0x6D210`) for every Multiworm that dies,
whatever killed it: any damage type, bleeding, debug kills.

## 2. A Popper dies (`0x5F240`, `0x60080`)

When a hit from the damage routine kills a Popper, the routine remembers whether the damage type
was incendiary, explosive, armour piercing or falling object (original damage types 2, 4, 7 and
17; not the second explosive type 15). The death routine then sets off the Popper's Bomb at the
Popper's place and removes it when the remembered answer is yes, and otherwise lets it die
normally (and sets the answer back to yes). Deaths that do not come from a hit, such as bleeding,
find the answer at yes, so the Popper blows up.

## 3. A Popper blows itself up (`0x6C750`, every tick from `0x6AF70`)

Each tick the routine looks at the next Popper (cycling through them): alive, conscious, and in
turn-based play only during its side's turn. For every unit that is alive, conscious, seen by the
Popper's side, hostile to it, and closer than a squared tile distance of 5 (up to two tiles
straight, or one diagonal plus one), it values the Popper's own blast at its position with the
explosive evaluation the battle AI uses for grenades (`0x7D910`,
[battle-ai-spec.md](battle-ai-spec.md) section 8, "Best target for an explosive payload"), the
Popper itself left out, so allies in reach count against it. With a value v above 0 it blows up
with a chance built from v / (v + 1000) and the time since its last turn in the cycle (the number
of Poppers times the game speed, times 0.5), about 1 - (1 - v / (v + 1000)) ^ 0.5 per Popper and
tick; it then explodes and is removed without the death routine (`0x6CAE0`). In turn-based play it
blows up as soon as v is above 0 (`0xBD3E0`, `0xC1470`, `0xBE931`).

Only Poppers the computer controls take part: the routine skips a Popper whose controlling side
(unit +0x24) is not the side the AI is working for (`0xE6D64`, set by the AI layers), unless the
debug switch `0xE6D66` (a command-line option, `0x1046E`) is on. A Popper under the player's
control, mind-controlled for instance, never blows itself up; the player sets its bomb off from
the hand (`0x3C600` -> `0x58D60` -> `0x6CAE0`), the same explosion and removal without the death
routine.

## 4. Proximity mines and Boomeroids (`0x58830`, `0x581C0`, `0x58CA0`)

On every step of a moving unit (`0x58830`), each armed proximity item lying on the ground on the
**same level** as the unit is checked against the unit's distance (`0x1F1F0`: in half tiles,
2 x the longer plus the shorter horizontal difference, with height):

- within the item's range: the range is cleared and the item's timer is set to
  (damage / falloff, rounded down to an even number) + 10 ticks: 18 ticks (half a second) for the
  Proximity Mine, 16 for the Boomeroid. The event loop (`0x581C0`) explodes it when the timer runs
  out. In turn-based play the same loop runs in the ticks the game plays while units act
  (`0xBCD00`, `0xBDC30`, `0xBE780`, `0xBFF00`; the movement twin `0xBEC00` calls `0x58830`), so
  the fuse is the same half second of game time there.
- a Boomeroid out of range remembers the unit if it is nearer than the one it remembers (the
  distance starts at 30, 15 tiles straight, when primed). On its next tick with a remembered
  distance under 30, the event loop throws it (`0x7E4E0`) towards that unit: the difference in x
  and y is halved until both are under 5 tiles, so a hop is at most 4 tiles along each axis, and
  the remembered distance goes back to 30. So it chases the nearest of the units that moved since
  its last hop.

Nothing checks whether the unit is organic.

## 5. Comparison with OpenApoc

Fixed in the fork (commit "Multiworms, Poppers and proximity items follow the original"):

- **Multiworm** (section 1): OpenApoc released the Hyperworms only on a "violent" death, so a
  laser, plasma, disruptor, toxin or alien gas kill released none.
- **Popper killed** (section 2): OpenApoc blew a Popper up on any "violent" death, so stun-class,
  psionic, entropy and other hits set it off too. Now only the four types above, and deaths that
  are not hits.
- **Popper's own blast** (section 3): OpenApoc's unit AI ran a Popper to the nearest visible enemy
  that was not flying and blew it up within about 2 tiles, always. Now
  `BattleAIOriginal::popperStep` weighs the blast (`blastValue`, the Popper left out) and rolls the
  chance per original tick; the blowing up does not count as a death for morale. It runs for
  Poppers of the organisations the original's AI controls, as in the original (above).
- **Popper set off by the player** (section 3): OpenApoc's use of the bomb killed the Popper
  through the normal death, so the player's squad took the death's morale loss; now it is the
  blast without the death's morale effects ("A Popper under the player's control", fork commit).
- **Proximity items** (section 4): OpenApoc set them off at once, for a unit on any level. Now
  only for a unit on the item's level, after the fuse above, counted in game ticks in both modes
  (`BattleItem::proximityFuseTicks`; OpenApoc's grenade timers count whole turns in turn-based
  play, so the fuse has its own counter).
- **Boomeroid** (section 4): OpenApoc hopped at once towards the unit whose step called it, within
  14 tiles on any level, by a random 1 to 4 tiles. Now it remembers the nearest unit that moved
  within 15 tiles on its level (`boomeroidTarget`, `boomeroidDistance`) and hops towards it on its
  next update, by the halved difference.
