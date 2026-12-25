# Behaviour setting and reactions

How the original battle program (TACP_GOG) decides turn-based reactions and what the behaviour
buttons (safe, cautious, aggressive; unit +0x222: 0, 1, 2) change, and what the fork does.
Addresses are TACP_GOG; unit fields are offsets in the battle unit record (`0x109ED0`, 0x49C
bytes). Companion to [battle-rules-spec.md](battle-rules-spec.md) and
[battle-ai-spec.md](battle-ai-spec.md) (the computer's own decisions, which set the behaviour of
its units).

## 1. Who reacts

`0xBCDC0`(actor, target) runs in turn-based play when the actor enters a tile (`0x462BA`), fires
(`0x613BE`, only if TUs were spent), throws (`0x84C06`) or explodes something (`0x85292`, with
target -2). It does nothing while another reaction is running (`0x2B004C`) or when the actor is not
of the side whose turn it is. The actor's value is reactions (+0x6D) x TUs (+0x5A) / max TUs
(+0x59). Every other unit gets a chance when all of these hold:

- it exists and is conscious (stun +0x80 below health +0x64);
- it is hostile to the actor (`0x21B30`) and not of organisation 27;
- its side has seen the actor (actor +0x25E + organisation), or it is the target, or the target is
  -2 (an explosion: units react to an attacker they have not seen);
- its own value, computed the same way, is strictly higher than the actor's (no random roll);
- it can afford the reaction (`0xBD170`): an aggressive unit needs the TUs of a shot in its fire
  mode (+0x226: 1 auto F, 2 snap 2F, 3 aimed 4F quarter percent of max TU, at least 1), the others
  2 TUs.

The units are tried in turn, last record first; the loop stops when the actor dies.

**Fork:** `Battle::giveInterruptChanceToUnits` gives the chance to every unit whose side has seen
the actor, and to the unit fired at even when its side has not (it still needs the line of sight
of section 2 to do anything; before, OpenApoc gave the hit unit a chance against itself, which the
hostility check always refused) (OpenApoc required the unit itself to see it, and on tile entry added a "mutual
surprise" rule of its own; both removed); `Battle::giveInterruptChanceToUnit` adds the conscious,
hostility and `Battle::canAffordReaction` checks; `Battle::addExplosion` gives every unit a chance
against the explosion's owner. OpenApoc's reaction value is the same formula
(`Agent::getReactionValue`).

## 2. What it does

`0xBD270` classifies the reactor's view of the actor: nothing if the actor is beyond the sight
range (`0x1F1F0` below 1200) or out of line of sight (`0x73780`); 1 if it is also in the view cone
(`0x63100`); 2 if it is in line of sight but outside the cone (0 instead when it already faces that
way). Class 2 only counts when the side has seen the actor or the reactor is the target, and never
for a chrysalis or queenspawn (kinds 5, 12).

During the decision a unit with stamina 21 or more runs (+0x21E = 2), otherwise walks. Then
`0xBD3E0` chooses:

| Unit | Choice |
|---|---|
| Popper (kind 9) | explode (`0xC1470`) |
| Brainsucker (kind 2) | jump (`0xC14D0`) |
| Class 2 | turn to the actor (`0xBE480`), with more than 4 TUs |
| Safe | move away (`0xBD540`) |
| Cautious | fire (`0xBD6B0`) if it has a fire mode and can fire; if it can also move away but cannot afford both, move away instead; if it cannot fire, move away |
| Aggressive | fire only |

Firing (`0xBD6B0`) first lets the engine choose the target (`0x67B60`, section 5). It takes a
hand whose weapon is loaded, costs no more than the TUs left (fire mode +0x226: 1 auto F, 2 snap
2F, 3 aimed 4F quarter percent of max TU, at least 1) and passes the explosive test (`0x613D0`,
below); the left hand when both do. Then:

- the line of fire (`0x635E0`, below) against the behaviour: safe fires only with no friendly in
  the line; cautious when the relation sum is 0 or more, or with no friendly; aggressive when the
  sum is -100 or more (the target itself adds 100, so up to two friendlies);
- the weapon's range (payload +0x10) and a clear line to the target (`0x5B6E0`).

The reaction then runs through `0xBDB20` (fire `0xBDC30`, move `0xBE170`, turn `0xBE480`, explode
`0xBE780`, jump `0xBE9C0`).

**The line of fire** (`0x635E0`) counts the units, other than the shooter, that are alive, of the
shooter's side or seen by it, nearer than twice the target (`0x49B00`: 16 + 2 x the largest + the
middle + the smallest difference in tiles), in the shooter's line of sight (`0x68570`) and in
front of it. A unit counts when it is within the aiming error of the line from the shooter's eye
to the target's eye: across, |cross product| / (|to unit| x |to target|) below
size x 24 x 0.5 / |to unit| + error x 0.001 (size the larger of the unit's tile sizes, so 24 or
48 fine units); up, the difference of the two slopes below height x 0.5 / |to unit| +
error x 0.001, aiming at the middle of the unit's height. The error is the shooter's aiming error
(`0x63C90`, doc/battle-rules-spec.md 1). Each counted unit adds to friends (relation above 50),
enemies (below -50) or the others, and its relation (table `0x1D3428`: own side and allies 100,
hostile -100, unfriendly -45, neutral 0) is taken off the sum. The aim point leads a moving target
first; the fork aims at where it is.

**Explosives** (`0x613D0`): a payload with a depletion rate gets the same counts for the blast at
the target (`0x7DC50`: the units of the side or seen by it within 11 tiles across and 7 up of the
point that the blast reaches and can harm, `0x49EC0`). With no friendly in it the weapon may fire;
otherwise only a cautious unit with a sum above 19 or an aggressive one with a sum of 0 or more.
The fork takes the blast's reach as damage / depletion rate tiles in each direction (capped at 11
and 7) instead of the original's fill through the map (`0x7BCA0`).

Moving away (`0xBD540`, not for eggs, chrysalises, queenspawn or kind 21) takes the cover tile of
section 3 and moves there if it is not the unit's own tile and the path (`0xBBF50`) costs more
than 0 and no more than the TUs left. The decision is made as if running when stamina is 21 or
more (+0x21E = 2 and stamina set full for the check, both put back afterwards), else walking.

**Fork:** `UnitAIBehavior::think` makes the choice for a unit that is reacting: the turn as
before; then `reactionChoice` on `canFireAt` (the engine's target, the cost, `explosiveAllowed`,
`getFireLine` with `fireLineAllows`, range and line) and the cover move (`findCoverTile`,
`moveCost` with the pace set to running at stamina 210 or more on OpenApoc's 0..2000 scale). A
fire choice is an attack order at the chosen target; a move is a take-cover move at the pace of
the decision, and the unit's own pace is given back when the move is over (`reactionPaceSaved`).
OpenApoc's default AI no longer decides the aggressive unit's shot.

## 3. The cover tile (`0x67110`, `0x673A0`)

The engine keeps a cover tile for every unit (+0x2A0..+0x2A4, z = -1 for none). The per-tick
loop `0x64B60` takes one unit every two ticks: a unit not in contact (`0x69750`, section 4) gets
none; otherwise `0x67110` builds the window and `0x673A0` scores it on the next tick (while +0x2A8
is clear). The reaction (`0xBD540`) and the turn-based panic (`0xC0E10`) run both at once.

**Window** (`0x67110`): a square on the unit's level centred on it, 9 tiles a side in turn-based
play; in real time by the nearest known enemy (`0x677E0`: the target's map distance / 2, else
when that is 20 or more the smallest map distance / 2 to a conscious unit hostile either way that
the side sees; 20 with none): 3 up to 5, 5 up to 9, 7 up to 14, else 9 (table `0x292E58`); a
cautious unit in real time always 3. The unit's own tile is in the window.

**A tile is a candidate** when:

- it can be entered (`0x4B4F0`) and the straight walk reaches it (`0x217E0`): from the unit, step
  to the passable neighbour (`0x4B0E0`) strictly nearest the tile by map distance, the first in
  the order N, NE, E, SE, S, SW, W, NW (then the same eight a level up, a level down, straight up,
  straight down; only the first eight when the tile is on the unit's level); no such neighbour
  means unreachable;
- it has cover (`0x67930`): an impassable wall part (movement cost 255) on one of its four sides
  (its own two walls, the x-min wall of the tile at x + 1, the y-min wall of the tile at y + 1), or
  a feature higher than 5 on one of the eight tiles around; never an exit tile (the last four
  ground types);
- no other conscious unit is going there or has it as its cover tile (`0x67AB0`: +0x214..+0x218
  and +0x2A0..+0x2A4 of every other unit);
- its hazard is below 2 for the unit (`0x49E10`): smoke strength / 12, alien gas / 3, stun gas
  / 3, fire intensity / 2, and 0 for a kind that cannot harm the unit (`0x49EC0`: the kind's
  damage modifier for the unit's body is not 0, and for a human, +0x45 = 0, the helmet (smoke) or
  any armour part (the others) is missing or not immune).

**Score** (`0x673A0`). The enemies looked at are those alive, conscious, hostile either way and
known to the unit (`0x67760`: its target +0x258, the last unit that shot at it +0x288, the last
it saw +0x289, or seen by its side), whose view cone holds the unit (`0x63100` with the enemy as
viewer, doc/battle-vision-spec.md 2) and within 44 by tile distance (`0x1F100`: 2 x the longer
plus the shorter horizontal difference). For each, in unit order: near = its tile distance / 3
(the last one's counts), and its cover for the tile (`0x214E0`, below); a cover other than -1
lowers the minimum (from 39), and 0 ends the loop. With at least one such enemy and a minimum
above 0, the score is

  2 x (39 if the minimum is above the unit's height +0xCE, else the minimum)
  + 5 x (20 - tile distance from the unit) + 2 x near
  + 2 x (30 - 2 x tile distance from the unit's next path step +0xD2/+0xD4),

times 130 / 100 for the unit's cover tile while it is holding it (+0x2A6 set); otherwise 0. The
first tile with the highest score above 0 is the cover tile.

**Cover from an enemy** (`0x214E0`) follows the tile line from the enemy's tile to the candidate
(`0x1ED10`, `0x1EF90`: the horizontal line steps its longer axis every time and goes diagonal
when its error runs out, starting at the longer length and taking 2 x the shorter each step; the
height is a second line against the horizontal length, and whichever is longer steps every time,
the other when its error runs out). Starting with cover 0, at each step:

- on the candidate's level: the wall crossed from the previous tile (`0x68BD0`) sets the cover
  and the found flag (a wall part blocks when impassable or a closed door; the walls checked
  depend on the direction: one wall straight, four for a diagonal); at the candidate the cover is
  returned; otherwise, with nothing found, a feature of height 8 or more on the tile sets the cover
  to its height;
- on another level: a floor on the level between (the tile's own level when moving towards the
  candidate's level from below, the previous level otherwise) sets the cover to 39;
- at the candidate the cover is returned; within one tile of it in every axis the cover is
  returned when something was found; further away a cover of 39 hides the tile (-1), anything
  less is forgotten.

So only what stands right next to the tile counts as cover; a full wall or floor anywhere further
along hides the tile from that enemy completely.

**Fork:** `UnitAIBehavior::findCoverTile` with the pure rules `coverWindow`, `tileLine`,
`wallBetween`, `coverFrom`, `coverScore`, `hazardDanger`, `hazardVulnerability`, `tileHasCover`
and `canWalkTo`. The unit keeps it in `BattleUnit::coverTarget`. The differences:

- OpenApoc has no fixed table of 60 units, so the cover tile is worked out when it is used (at
  each positioning step, reaction or panic) instead of in a background cycle of one unit every
  two ticks; the result is the same, the timing within that cycle is not;
- the shot-at (+0x286/+0x288) and last-seen (+0x289) units are not kept by OpenApoc; the unit's
  focus (the unit whose action gave it the reaction chance) stands in for them;
- "can be entered" is OpenApoc's `Tile::getCanStand` and the walk uses OpenApoc's
  `canEnterTile` between neighbours.

## 4. Real-time behaviour (`0x65D70`)

`0x65D70` runs for every conscious unit every 18 ticks (staggered by unit), from `0x64B60`; in
turn-based play only for the units of the side whose turn it is when that side is the player's.
Its behaviour part:

- **In contact** (`0x69750`): one of the unit's six seen-enemy slots holds a conscious unit, or it
  has a target, a nearest threat (`0x66C40`), was shot at (+0x286), holds cover (+0x2A6) or is
  under fire (+0x2A8). A unit not in contact has no cover tile.
- **Aggressive** units never go to cover.
- **Worth it** (`0x691B0`): with a live target, the map distance to it minus 2 x the map distance
  to the cover tile minus 2 x the behaviour must be 10 or more; never while prone or set to prone,
  or while an order waits (+0x28A).
- **Safe** units go to the cover tile when it is worth it, moving or not; unarmed safe units
  standing at their destination go to it anyway.
- **Cautious** units divert to the cover tile only while moving and when it is worth it.
- **Going to cover** (`0x66FD0`): pace running (+0x21E = 2), hold timer +0x2A6 = 4 (safe) or 3
  (cautious); a safe unit's destination becomes the cover tile, a cautious unit keeps its own.
- **Holding** (`0x66D30`): the timer counts down by one at each run of `0x65D70` while the unit
  stands; at 0 the unit sets off again for its destination (`0x66E10`), so a cautious unit goes on
  with its move and a safe one stays.
- Under fire (+0x2A8 = 2 from `0x6A730`, +0x2A9 from `0x69C30` in real time) a unit acts as
  cautious until the flags clear, its timer then 4 - its behaviour.

The rest of `0x65D70` is not about behaviour: it keeps the stance the player chose (kneel or prone
settings +0x224/+0x228 against the current stance, `0x4D090`, `0x4F280`) and follows the unit's
order (go to, follow a unit +0x21A with order type +0x212 = 2, `0x401C0`, `0x480E0`), which
OpenApoc's own missions do.

**Fork:** `UnitAIBehavior::positioningStep`, run by `positioningDue` every 72 OpenApoc ticks per
unit from the unit AI (`think` without an interrupt; real time, and turn-based for the player's
side in its turn), and by the low-morale AI for a panicked unit (morale state 1, behaviour safe).
Saved per unit: `coverTarget`, `coverTimer`, `coverResume` (where a cautious unit goes on to) and
`coverStepTicks`. The differences:

- the under-fire flags (+0x2A8/+0x2A9) and the order pause (+0x28A) are not modelled; OpenApoc
  does not keep them;
- the cover move does not change the unit's pace: OpenApoc has one pace setting, which the player
  sets (the original changes only the current pace +0x21E);
- in contact uses the unit's own sight, its target and the hold timer (not the shot-at counter).

## 5. Target choice (`0x67B60`)

The engine picks every unit's target every 36 ticks (in turn-based play for the side whose turn it
is) and at the start of a reaction shot. Not for a unit with a thrown or pending item (+0x480,
+0x484), nor without a hand weapon. Candidates: alive, conscious, hostile to it (`0x21B30`), seen
by its side, within 150 by tile distance; aliens skip units carrying a brainsucker. Score:
c = the largest of the eye-to-eye differences in fine units, (2000 - c)² / 1000, times

- 120 / 100 when the candidate targets the unit,
- 130 / 100 when it was the last to shoot at the unit (+0x288),
- 120 / 100 when it was the last the unit saw (+0x289),
- 130 / 100 for the current target,
- 175 / 100 for the unit's order target (+0x21A),
- 5 / 100 when the hand weapon is explosive and may not fire at it (`0x613D0`),
- and for the player's side, 175 / 100 for a unit in the squad's target list.

The best score in line of sight (`0x68570`, eye to eye) wins, ties to the first. With none, the
current target is kept while under fire, or while holding cover at the cover tile when it is
still moving in on it, was the last to shoot or be seen, or is seen by the side within 25. A new
target also resets the aiming warm-up (+0x250/+0x252) and may make the unit kneel (+0x349).

**Fork:** `UnitAIBehavior::chooseTarget` with `targetScore`, used by the reaction, by units in a
low morale state (`BattleUnit::getLowMoraleTarget`, which took the nearest seen enemy) and by the
default AI's automatic fire when the unit has no focus it can attack (it took the nearest enemy it
could attack). The unit fires when it can attack the chosen one. The shot-at, last-seen and
squad-list bonuses need records OpenApoc does not keep and are left out; the target is chosen
when needed rather than on the 36-tick cycle; OpenApoc's player focus (an attack order) still
comes first, as the order target the original gives 175%. The usable-weapon test, the Brainsucker Launcher rule,
keeping the target while holding cover and the new-target delay: aim-and-cap-spec.md C and A.1.7.

## 6. Open questions

None that block the rules above. The differences kept are listed under each **Fork** paragraph;
they come from records OpenApoc does not keep (shot-at and last-seen units, the under-fire flags,
the squad target list, one pace setting) or from the explosive blast fill.


