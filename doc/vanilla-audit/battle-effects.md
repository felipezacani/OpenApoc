# Vanilla gap audit: battle effects, special items and how a battle ends (TACP, GOG build)

Scope: morale/panic/berserk, psionics, stun and waking up, wounds and the medikit, special items,
explosions, fire/smoke/gas, terrain destruction and collapse, alien life cycle inside a battle,
how a battle ends, what is recovered, and the end-of-mission screen. Battle AI, damage to units and
combat experience are covered elsewhere and not repeated.

All addresses are TACP_GOG. Battle unit records: `0x109ED0`, 60 x 0x49C. Unit fields used below
(found in this pass; confidence high unless marked): +0x00 agent type (-1 = gone, old type kept at
+0x02), +0x20 side/organisation, +0x2F rank, +0x42 combat rating, +0x52.. fatal wounds per body
part (max 5 each), +0x62 max health, +0x64 health, +0x72 morale (0..100), +0x73 bravery / 10,
+0x74 max psi energy, +0x75 psi energy, +0x7C morale state, +0x80 stun, +0x82 burning counter,
+0x88 psi attack, +0x89 psi defence (current), +0x8A psi defence (base), +0x254 / +0x256 shield
points / max, +0x25A entropy counter, +0x480..+0x487 two medikit heal slots (part, timer).
`0x27A0EA` = turn-based flag, `0xE6C24` = game speed factor, `0xE4C20` = battle end code,
`0x1ED32C` = battle result (1 X-COM won, -1 lost, 0 undecided), scenario block `0x1ED294`
(+0x38 battle kind at `0x1ED2CC`, +0x5C building function `0x1ED2F0`, +0x60 building owner
`0x1ED2F4`). `random(n)` (`0x1F080`) returns 0..n inclusive.


## 1. Feature table

| # | Feature | OpenApoc status | Impact | Effort | Confidence |
|---|---|---|---|---|---|
| 1 | Unconscious X-COM agents after a lost or aborted battle | wrong (they survive) | high | S | high |
| 2 | Abort mission: which agents are lost | wrong (invented exit-distance rule; unconscious agents saved) | high | S | high |
| 3 | Morale loss when wounded | wrong (10x too small) | high | S | high |
| 4 | Morale loss when a squad member dies / gain when an enemy dies | wrong (loss is always 0: integer-division bug; gain rule invented) | high | S | high |
| 5 | Morale check: threshold, chance, which state, recovery | wrong (threshold 50 vs 30, uniform state pick, +15 steps, 4 s interval) | high | M | high (RT), medium (TB) |
| 6 | Morale after mind control starts/ends | wrong (morale set to 0; original resets state and keeps >= 40) | medium | S | high |
| 7 | Psi panic also stuns | wrong (switch fall-through bug) | medium | S | high |
| 8 | Psi success rule, costs, upkeep, regen | correct (numbers match); minor step-rate details | low | - | high |
| 9 | Psi attack kinds offered (control, panic, stun, probe) | correct (the original's other link kinds are not on its UI) | - | - | high |
| 10 | Mind Shield | wrong (+20 per active shield, stacks, instant; original +30 while held in a hand, max 200, decays 1/s) | medium | S | high |
| 11 | Stun recovery (1 point per second, wake when stun < health) | correct | - | - | high |
| 12 | Stun damage through armour and shields | partial (shield is drained in OpenApoc, not in the original; stun cap) | low | S | medium |
| 13 | Fatal wounds: bleeding rate | partial (OpenApoc every 4 s, original every 100 ticks = 2.8 s) | medium | S | high |
| 14 | Medikit (real time and turn-based) | partial (timer 150 vs 144 ticks; moving resets it; two kits heal two parts; TB +5 HP not in original) | low | S | high |
| 15 | Alien building battles: what wins | wrong (win needs the building disabled; a disabled building wins even with X-COM down) | high | M | high |
| 16 | Battle end conditions (all down / fled), end messages, end delay | correct in substance | - | - | high |
| 17 | Promotions after a battle | wrong (different ratios, rating minimum, cap 5 vs 7, who qualifies) | medium | S | high |
| 18 | End-of-mission screen: rows, rating thresholds, leadership bonus | partial (fixed thresholds and "OK" label; leadership not clamped) | low | S | medium |
| 19 | Item recovery at battle end | partial (OpenApoc misses items held by surviving non-hostile units on a win) | low | S | medium |
| 20 | Explosions: blast shape and falloff | partial (OpenApoc flood fill vs original ray-cast grid; no 25-point threshold; walls block x2) | medium | M | medium |
| 21 | Fire, smoke, gas: spread, duration, damage | wrong model (OpenApoc's own, "made up" in its comments); original is a per-tile byte map | medium | L | medium (model), low (numbers) |
| 22 | Units on fire | partial (both have a burning timer; rates and damage differ) | low | M | low |
| 23 | Entropy enzyme | wrong (OpenApoc only erodes random items; original eats armour, then items, then the body; aliens unaffected in OpenApoc) | medium | S | medium |
| 24 | Brainsucker pods on the ground | wrong trigger (original hatches by a timed chance, OpenApoc by proximity of a target) | medium | S | medium |
| 25 | Multiworm death: four hyperworms | wrong, **Fixed** (OpenApoc released them only on a "violent" death; the original on every death, alien-specials-spec.md section 1; corrected by the second audit, I4. Placement differs: original uses the worm's 2x2 footprint) | low | S | high |
| 26 | Popper explosion trigger | not compared (original weighs its own blast within about 2 tiles; OpenApoc's own) | low | M | low |
| 27 | Eggs, chrysalises, queenspawn growing inside a battle | correct (original has no in-battle growth; none found) | - | - | medium |
| 28 | Disruptor shield | partial (collapse destroys the shield in both; original recharges 1 point/s) | low | S | medium |
| 29 | Terrain collapse | not compared (original: work list, 27 neighbours x 4 parts per tile, 64 x speed checks per tick) | medium | M | low |
| 30 | Teleporter | documented (beta rule, see README "Battle AI") | - | - | - |
| 31 | Motion scanner, multi-tracker, cloaking field, Stun Grapple, Toxigun, Dimension Destabiliser, Vortex Mine, Boomeroid, Megaspawn | not checked | ? | ? | - |
| 32 | Leaving the map: exits, flyers at the edge | not checked in OpenApoc (original: unit on an exit tile; flyers within 1 tile of the far edges) | low | ? | medium |

## 2. Gaps

### 2.1 Unconscious X-COM agents after a lost or aborted battle (high)

Original: when the battle program writes the unit results (`0x156A0`, writes `unitr.dat`), an
X-COM unit (side 0) whose stun is at or above its health has its saved health set to 0 unless
X-COM won (result 1). So unconscious agents are lost whenever the battle is lost or aborted.

OpenApoc: `Battle::finishBattle` (`game/state/battle/battle.cpp:3288-3300`) removes only dead
player agents, enemies and `destroyAfterBattle` agents; an unconscious agent comes home alive after
a defeat.

**Fixed** (commit "Battle: Unconscious agents are lost unless X-COM wins"; rule in
[battle-end-spec.md](../battle-end-spec.md) section 1).

### 2.2 Abort mission (high)

Original (`0x127F0`, the abort routine): counts and, on confirmation, kills every X-COM unit that
is unconscious, or "in contact" (`0x69750`: sees a conscious enemy, has a target, is under fire or
threatened), or is in the seen list of a conscious hostile unit, or is in line of sight of one
(`0x73780`). Everyone else is removed as evacuated. There is no distance-to-exit condition.

OpenApoc: `Battle::killStrandedUnits` (`battle.cpp:2373`) kills a unit only if a hostile
organisation sees it and its nearest exit is farther than a third of the distance to the nearest
enemy (an invented rule); unconscious agents nobody sees are evacuated by `abortMission`
(`battle.cpp:2439`), so aborting rescues knocked-out agents.

**Fixed** (commit "Battle: Abort loses the agents the original loses"; rule in
[battle-end-spec.md](../battle-end-spec.md) section 2).

### 2.3 Morale loss when wounded (high)

**Fixed** in the fork ("Wounds cost the original's morale"); rule in
[morale-spec.md](../morale-spec.md) section 2.1.

Original (`0xB1E50`, kind 0, called from the damage routine `0x5F240`): loss =
`(15 - bravery/10) x (damage x 50 / max health) / 10`, morale floored at 0. Example: bravery 50,
max health 50, a 20-point hit costs 20 morale.

OpenApoc: `BattleUnit::applyDamageDirect` (`battleunit.cpp:1638`) divides by 100 instead of 10
(same example: 2 morale). Wounds hardly ever cause panic in OpenApoc.

### 2.4 Morale on a death (high)

**Fixed** in the fork ("Deaths change morale as in the original"); rule in
[morale-spec.md](../morale-spec.md) section 2.2.

Original (`0xB1E50`, kind 1, from death `0x60080` and brainsucking `0x6C090`). Let r be the dead
unit's rank and S the sum of (rank + 4) over its side's living units plus (r + 4):

- every living unit of the same side with bravery > 0 loses
  `(12 - highest rank in its squad) x ((15 - bravery/10) x ((r + 4) x 100 / S) / 10) / 10`;
- every living unit of a side hostile to the dead unit's side gains `min(r + 4, (r + 4) x 15 / S)`,
  capped at 100.

OpenApoc: `BattleUnit::die` (`battleunit.cpp:4966-5000`) computes the squad loss as
`(110 - bravery) / (100 + leadership) x penalty / 500` in integer arithmetic, which is 0 for any
bravery above 10, so no one ever loses morale from a comrade's death. Gains go only to the killer
(20 x leadership bonus) and its own organisation (10 x leadership bonus), which is 0 without an
officer and up to 500-1000 with a commander. Teamkill -20 has no counterpart found in `0xB1E50`.

### 2.5 Morale check and states (high)

**Fixed** in the fork ("The morale check follows the original"); rule in
[morale-spec.md](../morale-spec.md) sections 3 and 4. Corrections found while checking: in
turn-based play the trigger is `random(40) >= morale`, not the real-time `random(30)`, and the +10
comes after every check of a normal unit, whether it broke or not; the check also runs for units
under mind control. Agent types 1, 5, 12 and 21 are the battle kinds Multiworm egg, Chrysalis,
Queenspawn and Corporate Boss.

Original, real time (`0xB1460`, each unit once every 100 ticks from `0x64B60`, real time only):

- Morale above 30: a unit in a low-morale state returns to normal (`0xB1C70`: restores its
  settings, morale +20, "Unit has stopped panicking").
- Morale 30 or less and state normal: if `random(30) >= morale` it breaks; then
  `x = random(9) - morale`: x >= 6 frozen (4), x >= 3 berserk (3), x >= 1 panic-run (2), else
  panic (1). So low morale gives frozen most often; from morale 9 up the result is always state 1.
  Berserk with no loaded weapon in either hand becomes frozen; states 1 and 2 become frozen for
  agent types 1, 5, 12 and 21. The unit is deselected (`0x408A0`).
- Already in a state: morale +5 per check; leaves the state once it is above 30.
- State 1 (`0xB1B70`, "Unit has panicked"): sets +0x21E to 2 and behaviour to safe; state 2 runs
  away (`0xB1860`); 3 berserk (`0xB16A0`); 4 frozen (`0xB15B0`) (see battle-ai-spec.md 8).

Turn-based (`0xBFB90`, at the start of the side's turn for each conscious unit): same trigger and
state roll, morale +10 when a unit breaks, +20 per turn while in a state.

OpenApoc: `BattleUnit::updateMorale` (`battleunit.cpp:2209`): every 4 s (TICKS_PER_TURN), chance
`100 - 2 x morale` (so anything below 50 can break), state uniform 1..3, +15 on breaking and +15
per 4 s, back to normal only at 50 or more. Drops hand items 50% of the time (not seen in the
original's state routines). Panic/berserk behaviour itself is a documented difference (README).

### 2.6 Mind control and morale (medium)

**Fixed** in the fork ("Mind control no longer drops morale to 0"); rule in
[morale-spec.md](../morale-spec.md) section 6. The same routine also halves the unit's current time
units, which OpenApoc did not do (fixed in "Changing sides halves the time units").

Original (`0x6C2C0`, the side change, used when control starts and when it ends, `0x88040`): the
unit's morale state is reset to normal (`0xB1C70`, +20) and morale is raised to at least 40.

OpenApoc: `applyPsiAttack` (`battleunit.cpp:1211`) sets morale to 0 on control
(`loseMorale(100)`), so a freed unit is at 0 morale and breaks at its next check.

### 2.7 Psi panic also stuns (medium)

**Fixed** in the fork ("Psi panic link no longer stuns"); rule in
[morale-spec.md](../morale-spec.md) section 5.

OpenApoc `applyPsiAttack` (`battleunit.cpp:1181-1200`): `case PsiStatus::Panic` has no `break`
and falls into `case PsiStatus::Stun`, so a running panic link also deals 7 (RT) / 4 (TB) stun per
step. Original (`0x874F0`, table `0x1C6F20`): panic (kind 9) only lowers the target's morale by 8 x
speed per step; stun (kind 8) raises stun by 8 x speed per step and checks for unconsciousness.

### 2.8 Psionics: what matches (low)

Table `0x1C6F20` (cost, upkeep): probe 8/3, control 32/4, stun 16/5, panic 10/3, plus 20/0 and
10/0 kinds for protect, lend, unstun, unpanic and drain. The success rule (`0x87C60`) is OpenApoc's
formula with probe at least 20%. The player's psi panel (`0xA87C0`) offers only exit, probe,
control, stun and panic, so OpenApoc's four attacks match what a player can do. Links are updated
every 19 ticks (counter `0x29321C`), upkeep x game speed; energy +1 per second (`0x65A10`). Fine
differences not checked: OpenApoc's stun step is 7 not 8; OpenApoc's turn-based loop repeats the
attack until energy runs out, the original runs one link step per turn (`0xB6E50` -> `0x874F0`).

### 2.9 Mind Shield (medium)

**Fixed** in the fork ("Mind Shield works as in the original"); rule in
[morale-spec.md](../morale-spec.md) section 7.

Original (`0x65A10`, each second): a mind shield (item class 2, subtype 5) in either hand sets psi
defence to base + 30 (max 200); otherwise psi defence falls back by 1 per second. Two shields do
not stack. Nothing has to be switched on.

OpenApoc: `Agent::updatePsiDefence` (`shared/agent.cpp:850`): +20 per shield that is "in use"
(toggled with the use button), stacking, wherever it is carried, and removed at once.

### 2.10 Bleeding rate (medium)

**Fixed** in the fork ("Bleeding and medikits follow the original"); rule in
[wounds-spec.md](../wounds-spec.md) section 1. Correction: in turn-based play the original bleeds 4
times per round (it simulates 400 of its ticks between rounds), not once.

Original (`0x22210` from `0x64B60`): every 100 ticks in real time a unit loses health equal to its
total fatal wounds (dies at 0); in turn-based once per turn. OpenApoc
(`updateWoundsAndHealing`, `battleunit.cpp:2310`): every TICKS_PER_TURN (144 ticks). Wounded units
bleed out about 1.4x slower in OpenApoc's real time.

### 2.11 Medikit (low)

**Fixed** in the fork ("Bleeding and medikits follow the original"); rule in
[wounds-spec.md](../wounds-spec.md) sections 2 and 3. The original's message shows the cost with
`maxTU x 150 / 400`; OpenApoc's 37.5% of the turn's starting time units is the same figure.

Original real time (`0xA37A0`, every tick): each hand holding a medikit (item 55) heals its own
body-part slot; every 150 ticks x speed it removes one wound and gives +5 health (max health cap);
the timer restarts while the unit moves or acts. Turn-based (command handler `0x3DD80`, around
`0x3FFD5`): costs TU x 150 / 400 per wound ("TU cost per wound") and removes one wound, no health.

OpenApoc: `useMedikit` (`battleunit.cpp:5326`) TB also gives +5 health; RT heals one part every
144 ticks (+6 to offset that tick's bleed), not reset by moving, one part at a time.

### 2.12 Stun damage (low)

**Fixed** in the fork ("The disruptor shield follows the original"); rule in
[damage-spec.md](../damage-spec.md), "Stun".

Original stun routine (`0x5FEA0`): the shield reduces stun by its points but is not drained; armour
modifier then armour value; the unit's own modifier; stun capped at 255. OpenApoc
(`applyDamage` / `applyDamageDirect`, `battleunit.cpp:1745`, 1627) drains the shield with stun
like any hit and caps stun at power + max health.

### 2.13 Alien building battles (high)

Original (`0x23190`, `0x25590`): in a battle at an alien-owned building (owner 1, battle kind 1)
the battle is not won while the building's objective remains, even with every alien down: for
function 1 every unit of type 1 or 12 must be down (`0x259B0`); for the other functions every map
part from the per-function list (`0x281FA8`) must be destroyed (counter `0x27AD14`, "Building has
been disabled" when it reaches 0, `0x258F0`). If X-COM's units are all down or gone but the
building is disabled, X-COM wins. In a function-1 building, once every unit of types 1 and 12 is down, none of them
recovers from stun (`0x65A10`), so the objective stays met.

OpenApoc: `Battle::checkMissionEnd` (`battle.cpp:2453`) ends the battle on unit counts only;
`buildingDisabled` (`battle.cpp:2529`) only changes the closing message (`battleview.cpp:1804`).
So killing the aliens wins without destroying the objective, and disabling the building does not
save a battle where X-COM is down.

**Fixed** (commit "Battle: End battles and disable alien buildings as the original does"; rules in
[battle-end-spec.md](../battle-end-spec.md) sections 4 and 7). Additions found while fixing: the
end check leaves eggs, chrysalises and the Corporate Boss out of both sides but counts the
Queenspawn, which OpenApoc's movement test left out; with nobody fighting on either side the
original stays undecided (OpenApoc keeps its loss); a win by the disabled building alone, with no
X-COM unit left fighting, recovers no aliens.

### 2.14 Promotions (medium)

Original (`0xB26F0`, only when scenario flag `0x1ED2C8` is 1): from the highest combat rating down
to 5, X-COM human units that are alive and conscious (or any alive if X-COM won):
rookie -> squaddie if rating > 8; squaddie -> squad leader if squaddies / (leaders + 1) + `[0x1ED310]`
> 4; leader -> sergeant if leaders / (sergeants + 1) > 3; sergeant -> captain and captain ->
colonel if the ratio > 2; colonel -> commander if there is none and colonels > 1. At most 7
promotions (corrected: the counter starts at -1 and stops at 6, `0xB29DC`). Each promotion adds 2 to field +0x44 (**settled**: the unit's value, battle-end-spec.md section 9; followed). Counts come from the scenario
block and rise as promotions are made.

OpenApoc (`battle.cpp:3305-3390`): rookie needs 9 (same); squaddie uses
`(rookies + squaddies) / (leaders + 1) > 4`; leader -> sergeant uses `> 2`; no rating minimum for
the others; unconscious agents qualify after a loss; at most 5.

**Fixed** (commit "Battle: Promote agents by the original's rules"; rule in
[battle-end-spec.md](../battle-end-spec.md) section 9). Settled against
maps-agents-ufopaedia.md A2: candidates are all X-COM agent kinds (type id 0), not humans only;
`0x1ED2C8` is the campaign flag; field +0x44 is the unit's value. OpenApoc also counted the
soldiers of every organisation, not the player's only.

### 2.15 End-of-mission screen (low)

Original (`0xB20B0` -> `0xB22F0`, picture `tacdata/debrief.pcx`): rows are the eight values from
`0x23190` (row 3 never shown, row 4 only when `0x1ED2C8` is 1) and a rating. The rating thresholds
depend on the mission: Very Poor below half the best other side's score, Poor below 1, Average
below T/3 + 1, Good below 2T/3 + 1, else Very Good (T = X-COM's per-side value at `0x27A0A8`).
The leadership bonus is positive x (100 - 3 x casualties) / 100, and 0 when casualties exceed 33.

OpenApoc: `BattleScore::getText` (`battle.cpp:4396`) uses fixed thresholds 500/200/0/-200 and the
label "OK" (the original's string is "Average", TACP 35.91); `getLeadershipBonus` goes negative
instead of 0. The screen layout itself was not compared.

**Fixed** (commit "Battle: Rate the battle against what was at stake"; rule in
[battle-end-spec.md](../battle-end-spec.md) section 5). Correction: "half the best other side's
score" is half the highest worst-case (least negative) stake of all sides in the battle, the
player's included.

### 2.16 Item recovery (low)

Original (`0x156A0`): built-in alien weapons (items 75-83, 86) are always destroyed; items carried
by dead X-COM units and by downed non-X-COM units are put on the ground; on a win every item on
the map, also those carried by surviving civilians or allies, becomes X-COM's; otherwise only items
carried by X-COM units are kept. Units of other sides that left the map take their items.

OpenApoc (`battle.cpp:3189-3285`): on a win, ground items plus what agents carry; items carried by
surviving non-hostile units are not taken. Downed units drop their gear to the ground during the
battle (`battleunit.cpp:4708`), which gives the same result for enemies.

**Fixed** (commit "Battle: Recover what the other sides' units carry after a win"; rule in
[battle-end-spec.md](../battle-end-spec.md) section 3). Once downed units keep their items
(spec section 7, #739) the drop during the battle no longer covers enemies, so the recovery takes
what every unit still on the map carries.

### 2.17 Explosions (medium)

Original (`0x7C600` -> `0x7C690` -> `0x7C9C0`): a 21 x 21 x 13 grid around the centre (plus 10
tiles across, plus 6 levels; the centre moves up a level on raised scenery). The depletion is raised
to power / 10 + 1 when needed so the blast fits. Rays (`0x7BCA0`, 3-D line) run from the centre to
every cell; each step loses depletion x a direction weight / 16 (straight 16, diagonal 22, up/down
26, up/down + straight 30, up/down + diagonal 34, table `0x293178`) and the raw block value of the
walls, floors and features crossed (`0x79C40`..`0x79C70`; a diagonal step takes at most half the
power from each side). A cell reached earlier keeps its value. Only cells above 24 have any effect:
map parts damaged, units hit (`0x7AFB0` health, `0x5FEA0` stun), hazards placed, by explosion kind
(`0x3009A0`, five kinds).

*Correction:* "a cell reached earlier keeps its value" holds for the loss per step, but every ray
through a cell takes its walls and floors off again and stores the result. The 24 threshold
applies only to the gases, smoke and incendiary; high explosive and stun blasts act on every cell
above 0, and the psionic blast does nothing. There are seven kinds, numbered as the damage types
0..6 (smoke, anti-alien gas, incendiary, stun gas, high explosive, stun, psionic). Full rules in
[explosions-and-hazards-spec.md](../explosions-and-hazards-spec.md) section 2.

OpenApoc (`battleexplosion.cpp`): a flood fill from tile to tile that stops at power below
2 x depletion, applies damage at any power above 0, weights straight 1x, diagonal 1.5x, vertical
1.5x, and blocks with 2 x the map part's block value. Shapes and reach differ, and weak blasts that
do nothing in the original do damage in OpenApoc.

**Fixed** (commit "Battle: explosions, fire, smoke and gas follow the original's models"; rules in
[explosions-and-hazards-spec.md](../explosions-and-hazards-spec.md) sections 2 and 6).

### 2.18 Fire, smoke and gas (medium)

Original: one byte per tile (`0x1D3738`): top two bits the kind, low six bits the strength. The
map is scanned a few rows per tick (`0x7AAD0` -> `0x7A8E0`, fire `0x7A6B0` burns parts by their
burn time, counts toward D); once a second in real time (once a turn in TB) each unit takes its
tile's effect (`0x7B090`): kind 0 stun of (strength >> 4) + 1 and puts out burning by 8; kind 1 a
random health hit; kind 2 fire (sets the burning counter); kind 3 a random stun hit. A burning unit
takes fire damage and its counter drops by 4 each second.

OpenApoc (`battlehazard.cpp`, `battleunit.cpp:2189`): hazards as objects with age and lifetime,
spread chance HAZARD_SPREAD_CHANCE, fire ageing by +10/-6, smoke stun 1..3, fire 1..12 on hazards
and 5..10 per second when burning for 20 s x modifier; OpenApoc's own code says several of these
are made up. Not compared number by number.

*Rates, now known:* the scan covers (rows x levels) / 72 rows a tick, so the whole map every 72
ticks (2 seconds); unit effects and items in fire come every 36 ticks in real time. In turn-based
play the map runs 400 ticks at the end of each full round, and a unit takes its tile's effect
(time units spent x 400 / full time units) / 16 times as it spends time units and at the end of
its side's turn, about 25 times a turn, not once.

**Fixed** (commit "Battle: explosions, fire, smoke and gas follow the original's models"; rules in
[explosions-and-hazards-spec.md](../explosions-and-hazards-spec.md) sections 3 and 4).

### 2.19 Entropy enzyme (medium)

**Fixed** in the fork ("Entropy follows the original"); rule in
[entropy-spec.md](../entropy-spec.md). **Corrections:** the 5 or 6 body hits are unreachable (what
is left is cleared at the items step); items are eaten by width x height, not weight; each hit adds
the Entropy Pod's fixed damage (18) after a shield check of its own.

Original (`0x222A0`, every 6 ticks in real time): with counter E (+0x25A): a random worn armour
piece loses E points (destroyed at 0; units with natural armour lose it on every part); any excess
eats the unit's carried items by weight x size; any remaining excess hits the unit 5 or 6 times
(`0x5F130`); E then falls by 1.

OpenApoc (`applyEnzymeEffect`, `battleunit.cpp:4225`): every 4 ticks a random item loses E / 2;
units without an inventory (aliens, civilians) are not affected, and nothing reaches the body.

### 2.20 Brainsucker pods (medium)

**Fixed** in the fork ("Brainsucker pods hatch as in the original"); rule in
[brainsucker-pod-spec.md](../brainsucker-pod-spec.md). Settled: the original has no proximity
burst; any pod on the ground hatches by the timed chance, about 51 in 1000 per tick.

Original (`0x6AFB0`, from the tick routine `0x6AF70`): each brainsucker pod item (57) lying on the
ground hatches into a brainsucker (`0x6B130`) by a chance that grows with elapsed time (out of
1000); in turn-based only on the aliens' turn; a pod with no room is not tried again.

OpenApoc (`triggerBrainsuckers`, `battleunit.cpp:3888`): a primed proximity pod hatches only when
a non-immune hostile comes within its trigger range. Whether the original also has a proximity
burst for launched pods (the Ufopaedia says so) was not checked.

## 3. Open questions and things not done

- Morale state 1 (`0xB1B70`): settled 2026-12-24, +0x21E = 2 sets the movement pace to running
  and the unit stays (morale-spec.md section 4).
- Agent type numbers 1, 5, 12, 21: settled 2026-12-24, the battle kinds Multiworm egg, Chrysalis,
  Queenspawn and Corporate Boss (morale-spec.md section 3.1; also battle-end-spec.md, header).
- `0x23150`: in battle kind 2, aliens standing in line-of-sight blocks with spawn type 1 do not
  count as enemies. Purpose not identified. **Partly settled**: battle kind 2 is base defence
  (UFO2P writes its scenario type 1 building, 2 base defence, 3 UFO, 4 raid into scenario +0x38);
  the block byte is the raw spawn type. **Settled**: in the base map, type 1 blocks are only in the
  two alien containment facilities, so aliens inside the containment do not count; followed
  (battle-end-spec.md section 4).
- Turn-based state routines `0xBFD40`..`0xC1280` (copies of the real-time ones) not read.
- Explosion kinds 0..4 (`0x3009A0`) not mapped to damage types; the depletion source of each item
  not traced. *Settled:* the kind is the damage type number 0..6 (2.17), and the power and
  depletion are the item's damage and explosion depletion rate, as OpenApoc passes them.
- Burning damage amount (`0x7AFB0` arguments) and the hazard spread rule (`0x7A8E0`) not read.
- Collapse support test (`0x864A0`, `0x86830`, `0x86A50`, `0x86A90`; not `0x87100`, which makes the
  falling debris) compared for diagonals only (none, doc/upstream-pr-review.md); falling debris
  (`0x84400`, `0x84C30`) not compared.
- Scenario flag `0x1ED2C8` (gates promotions and row 4 of the debrief) not identified.
  **Settled**: scenario +0x34, the campaign flag, always 1 in the campaign
  (briefings-and-front-end-spec.md).
- Not checked at all: motion scanner, multi-tracker, cloaking field, Stun Grapple range,
  Toxigun ammo, Dimension Destabiliser, Vortex Mine, Boomeroid, Megaspawn's weapons, popper trigger,
  flyers leaving at the map edge.
