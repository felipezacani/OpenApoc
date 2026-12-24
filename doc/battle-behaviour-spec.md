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
the actor (OpenApoc required the unit itself to see it, and on tile entry added a "mutual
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

Firing (`0xBD6B0`) picks the first hand whose weapon can fire, is loaded and costs no more than the
TUs left, checks the line of fire (`0x635E0`) against the behaviour (safe: no friendly in the way;
cautious and aggressive allow more), the weapon's range (payload +0x10) and the target; the
reaction then runs through `0xBDB20` (fire `0xBDC30`, move `0xBE170`, turn `0xBE480`, explode
`0xBE780`, jump `0xBE9C0`).

Moving away (`0xBD540`, not for eggs, chrysalises, queenspawn or kind 21) looks for a tile in a
window around the unit on its level (`0x67110`: 9 x 9 in turn-based play; 3 to 9 in real time by
the distance to the nearest known enemy, `0x677E0`, 3 for cautious units). A tile qualifies if it
can be entered and stood on (`0x4B4F0`, `0x217E0`), offers cover (`0x67930`: a neighbour with a
part higher than 5, or the map edge; never an exit tile), is not taken or targeted by another unit
(`0x67AB0`) and has little hazard (`0x49E10` below 2). `0x673A0` scores each by how well it is
covered from the known enemies within 45 that could see it (`0x63100`, `0x214E0`), the distance
from the unit and from those enemies, with a 30% bonus for the tile chosen last time; the move is
made if the path to the best tile costs no more than the TUs left (`0xBBF50`).

**Fork:** `UnitAIBehavior` (OpenApoc's empty behaviour AI) now makes the choice for a unit that is
reacting (it runs after the default AI, whose attack is the "fire"):

- the actor not in view but within sight range (doc/battle-vision-spec.md) and in line of sight,
  and the unit not already facing it: turn to it, with more than 4 TUs;
- aggressive: the default AI's attack;
- cautious: the attack if a hand weapon can fire at the actor (`UnitAIBehavior::canFireAt`), else
  move away;
- safe: move away.

Moving away uses `UnitAIBehavior::findFleeTile`: the original's 9 x 9 window on the unit's level,
tiles that can be stood on, are free and can be reached with the TUs left; the best is out of the
actor's line of sight, far from it and near the unit. **This scoring is the fork's
approximation**: the original's cover test and score (`0x67930`, `0x673A0`, `0x214E0`) were
decoded only in outline (open question 1).

## 3. Open questions

1. The exact flee score of `0x673A0` (what `0x214E0` returns, the weights of the distance terms)
   and the cover test `0x67930`; the fork's `findFleeTile` approximates them.
2. Running during a reaction (stamina 21 or more): not done in the fork; OpenApoc's reacting units
   keep their movement mode.
3. The cautious unit's "move instead of fire when it cannot afford both" and the line-of-fire
   tolerance by behaviour in `0xBD6B0` (`local_32` against 0 and -100): not done.
4. The real-time side of the behaviour setting: the per-unit routine `0x65D70` (called every tick
   from `0x65062`) branches on +0x222 for every unit and calls cover, pursue and return-to-position
   routines (`0x66D30`, `0x6CDD0`, `0x6A730`, `0x69C30`). Not decoded; the fork's player units do
   nothing of the kind in real time.
