# Plan: make the battle AI behave like the original

An implementation plan built on [battle-ai-spec.md](battle-ai-spec.md). Follow the clean-room rules
in [reverse-engineering/README.md](reverse-engineering/README.md): code is written only from the
specs in this directory.

Written 2026-12-02, after the first reverse-engineering pass (fork `master` @ `ea7eac0f`).

## Where we stand

The original's AI is a learning model plus a decision cycle (spec summary). We know its structure,
data files, model maths, selection rules, grading and memory well enough to build the machinery.
What we do **not** know yet is what the model's inputs are. Without them the shipped
`BRAIN0.DAT` cannot score anything: the inputs are the model's whole view of the situation. So
the work starts with reverse engineering the inputs, not with code.

OpenApoc's current AI (`game/state/battle/ai/`) is hand-written rules with no source in the
original (spec 11). It is replaced, not tuned. Keep it working until the new AI can run a whole
battle, then delete it.

## Ground rules

- One branch per phase-2 step (`feat/og-battle-ai-*`), one commit per rule.
- Replace OpenApoc's behaviour with the original's; no toggles, unless the original has a bug
  that should not be copied.
- The original's RNG returns `0..n` inclusive: `random(999) < 800` is `randBoundsInclusive(rng, 0,
  999) < 800`.
- Battle time in the spec is in original ticks (36 per second). Convert once, in one place.
- New saved state goes into `GameState` / `Battle` and the serialisation XML, with defaults so old
  saves still load.
- After each step, update the "Known differences" list in [README.md](README.md) and the spec's
  open questions.

## Phase 1: reverse engineering still needed

Status after the third pass (2026-12-03): A, B, C, D, E, F, H, I done (spec 3..8, 13). G partly
(lone units join squads; the second squad number is still open). J partly: the morale states are
identified (spec 8, "Morale state") but their moves and triggers are not analysed. K open. The
implementation keeps OpenApoc's panic and berserk code until J is done.

In order of what blocks the most:

| # | Item | Why it matters | Where (GOG TACP) |
|---|---|---|---|
| A | Inputs of every net: the 9 / 17 / 12 / 16 / 9 squad inputs and the 25 unit inputs, each with its formula and scale | Nothing can be scored without them | `0x96C50`, `0x974D0`, `0x983B0`, `0x98D70`, `0x99DE0`, `0x91470` |
| B | Model numerics: bin rounding, `0xA06D0`, `0xA0850`, second decay weight, penalty value. Then write a small tool that rebuilds `BRAIN0.DAT` from `EXPER0.DAT` and matches it byte for byte (or within float rounding) | Proves the maths before any game code | `0x9FA40`, `0x9F330` |
| C | Unit fields and settings: +0x0 kinds (2, 4, 9), +0x62, +0x7C, +0x100, +0x2B8, +0x46C; the behaviour settings +0x222 / +0x224 / +0x226 / +0x22A and commands 3, 4, 13, 22, 0x1D, 0x22, 0x23 mapped to OpenApoc's movement, stance, fire mode and behaviour settings | Needed for inputs and for carrying out actions | unit set-up `0x24B30`, `0x14F60`; command handler for queue `0x21180` |
| D | Squad actions 9, 10, 11 and the group-move commands 0x18 / 0x19 / 0x1A (0x25 / 0x26 in multiplayer) | Three of eleven actions unnamed | `0x995F0`, `0x9A0B0`, command handler |
| E | Enemy memory: who writes last-seen time, block, movement figure and seen weapons | Feeds clusters and the danger map | sighting code (writers of unit +0x2C2) |
| F | Attack layer: target, weapon, firing mode, throwing, items | This is the "who shoots whom" part players notice most | `0x89230`, `0x8AE20`, `0x8D130` |
| G | Squad formation at battle start and the second squad number (+0x412) | Who moves together | `0x9C350`, `0x9A890`, unit set-up |
| H | Give-up check formula | Squads abandoning orders | `0x9A4D0` |
| I | Psionic layer | Alien psi attacks | `0x91C90`, `0x91ED0` |
| J | Morale: panic and berserk | Not in the AI routines; OpenApoc's `UnitAILowMorale` has no source | search from the morale fields |
| K | Pacing: game-speed factor, turn-based specifics, the short stage list's battles, battle-end flags (spec open questions 7, 8, 13) | Decision rate and when learning happens | `0x116B0`, `0xB20B0` |

A and B can run in parallel. A, B, C and D are enough to start Phase 2.

## Phase 2: implementation

Status (2026-12-02, branch `feat/og-battle-ai`): steps 1..9 and 11 done in
`game/state/battle/ai/brainmodel.*` and `battleaioriginal.*`, checked by `tests/test_battle_ai.cpp`
(the rebuild matches `brain_rebuild.py`; real-time and turn-based raids with civilians run, every
side decides, orders are graded and the model is rebuilt). Step 10 is done too (2026-12-03): the
item and psionic layers of spec section 8 replace OpenApoc's attack and psi AI, which keeps only
the brainsucker's and popper's attacks; panic and berserk are still OpenApoc's. The
approximations are listed in [README.md](README.md) under "Battle AI". Differences from the steps
below: the factory files are read from the CD at run time (no extraction), and the experience
file is kept in the game state as text.

1. **Data.** Extract `BRAIN0.DAT`, `EXPER0.DAT`, `WEAPEXP0.DAT` (like other `TACDATA` files) into a
   form OpenApoc loads, and add the three working copies to the game state: new game copies the
   factory data, save and load keep them. Old saves without them start from factory data.
2. **Model.** Net records, scoring (spec 3), experience records and the rebuild. Test: rebuilding
   from `EXPER0` reproduces `BRAIN0` (the Phase 1 B tool's output), and scoring fixed inputs gives
   the same probabilities as the tool.
3. **Weapon tables.** The two `WEAPEXP` tables, armour class and target class, the update on every
   hit (spec 7). Independent of the rest and testable on its own.
4. **Knowledge.** Per-organisation enemy memory, enemy groups, the danger map, the per-side visit
   counters (spec 7), updated at the original's rate.
5. **Routes.** Danger-weighted route search over line-of-sight blocks (spec 4); OpenApoc already
   has the block graph.
6. **Squad layer.** Squads of up to 6, lone units joining, the stage cycle, the 11 actions (those
   known by then), 80/20 selection, the 1.5x keep rule, deadlines, the give-up check. Carry out
   actions through OpenApoc's existing unit missions, matching the original's commands.
7. **Grading and learning.** Damage dealt and taken per order, outcome classes, the experience
   buffer, appending every 500 ticks, the rebuild at battle end.
8. **Unit layer.** The 12 actions, 1.25x keep rule, the fixed routine for kinds 2, 4, 9.
9. **Civilians.** They come with steps 6 and 8 (organisation 27 rules); check they flee.
10. **Item layer and psionics** (done 2026-12-03).
11. **Remove** `TacticalAIVanilla`, `UnitAIVanilla`, `UnitAIHelper` code that is no longer used,
    and the per-type `aiType` the extractor makes up. Partly done: `TacticalAIVanilla` keeps only
    its turn-start routine, `UnitAIHelper` only `ensureItemInSlot`, `UnitAIVanilla` only the
    brainsucker and popper attacks and its routine (reloading empty guns, the turn-based reserve
    settings). `aiType` remains: the battle code uses it when spawning units
    (civilians and loners one by one), for turn-based interrupts and `isBusy` (civilians get
    neither), in automatic fire (civilians are not shot at) and for the low-morale AI.

Checks after each step: a battle against each alien mix and a building raid with civilians runs
to the end; the AI's decisions can be logged (action, value, best or drawn) to compare with the
spec.

## Phase 3: later

Still to do, in rough order of how much they change play:

- **Carried clip** (spec open question 5): find what the act routine does with a chosen carried
  clip; it decides how often units with spare ammunition throw grenades. Check in play first.
- **Morale**, panic and berserk from the original (Phase 1 J; spec 8 describes the moves found so
  far: panic hill-climbs away from up to 10 seen enemies, berserk runs to a random tile within
  10).
- **Best targets left out** (spec 8): the opening on the unit's route, the proximity mine on an
  enemy's path (`0x48350`), the boomeroid's open block; the explosion spread of the blast
  evaluation (`0x7BCA0`) and the throw fuse (`0x58CA0`).
- **Engine's automatic fire target choice** (`0x614C0`): AI units shoot through OpenApoc's
  automatic fire, whose choice of target is OpenApoc's.
- **Second squad number** (+0x412, Phase 1 G, spec open question 4).
- **Pacing** (Phase 1 K, spec open questions 2, 3, 8).
- **Saving per-battle AI state** (memory, groups, danger, running orders) so a loaded battle
  continues where it was.
- **Repeatability**: find why battles with a fixed seed differ between runs (README, "Battle
  AI").
- The remaining approximations listed in [README.md](README.md) under "Battle AI".
- Multiplayer rules (host only; the alternative move commands).
- Balancing questions the original leaves open, for example whether the learning should be kept
  at all for players who prefer a fixed AI. The original has no such switch; adding one would be
  an OpenApoc option, not "vanilla".

## OpenApoc's old AI bugs

The bugs in spec 11 (never retreating, inverted fallback and retreat rolls, no take-cover, no
weapon swap) were in code that branch `feat/og-battle-ai` removes; they remain only on master.
