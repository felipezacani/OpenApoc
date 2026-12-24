# How a battle ends: behaviour of the original game

Behaviour notes written from reading the original's battle program (TACP) and city program
(UFO2P), the final patched build (GOG), with the RE workspace's tools. They contain no original
code, decompiler output or disassembly. Addresses are TACP_GOG unless marked UFO2P; they are given
as evidence, for re-finding the code.

Units of the original used below: a battle unit record (`0x109ED0`, 60 x 0x49C) holds the agent
type id at +0x00 (the agent type table's +0x68 value: 0 an X-COM agent, 1 Multiworm Egg, 5
Chrysalis, 12 Queenspawn, 21 Corporate Boss; -1 once the unit has left the map, the old id is then
kept at +0x02), its side at +0x20 (0 X-COM, 1 aliens), its rank at +0x2F, its battle score at +0x42,
its value at +0x44 (10 a human, +2 a rank), health at +0x64 and stun at +0x80. A unit is **down**
when its stun is at least its health (dead units have health 0, so they are down too). The battle
result (`0x1ED32C`) is 1 when X-COM has won, -1 when X-COM has lost and 0 while undecided.

## 1. Unconscious agents when X-COM does not win

When the battle program writes the units' results for the city (`0x156A0`, `unitr.dat`), an X-COM
unit that is down (stun at least its health) is written with health 0 unless the result is 1. So
after a lost or aborted battle every unconscious X-COM agent is lost, with everything it carries:
the city program removes an agent whose health is 0 (UFO2P `0xB2E80`), and an item is only taken
back into the agent's equipment when its agent is still there (UFO2P `0xB34A0`). The score has
already been counted by then, so these deaths add no casualty penalty.

**OpenApoc** (`Battle::finishBattle`): when the player did not win, every unconscious player agent
still on the map dies, and the equipment of the player's dead agents is not recovered. (Before:
unconscious agents came home after a defeat with everything they carried, and what a dead agent
still carried was always returned.)

## 2. Abort

The abort routine (`0x127F0`, from the abort button of the battle's options) goes through the
units of the side in control that are alive. A unit is **lost** if any of these holds:

- it is down (stun at least its health);
- it is in contact (`0x69750`): one of its seen-unit slots holds a conscious unit, it has a target,
  it is under threat, or one of three combat-state flags is set (+0x286 hits made, +0x2A6,
  +0x2A8; their exact meaning was not needed);
- it is in the seen-unit slots of a conscious unit of a hostile side (hostile in either direction
  of the relation table);
- a conscious hostile unit has a clear line of sight to it (`0x73780`, the original's sight line
  test from the enemy's eyes, within sight range; the enemy's facing does not matter).

The routine counts the lost units and asks for confirmation ("Units lost"). When confirmed, every
lost unit is killed (`0x60080`, a normal death with its score) and every other unit leaves the map
at once, wherever it stands. There is no rule about the distance to an exit.

**OpenApoc** (`Battle::killStrandedUnits`, used for the count and by `abortMission`): the rule
above. In contact is "sees a conscious enemy, is firing, or has a target or a unit it is told to
attack"; OpenApoc keeps no hit counter or threat flags, so those parts of the original's test have
nothing to read. The line of sight uses OpenApoc's sight line and range (`VIEW_DISTANCE`) without
the vision cone. (Before: a unit was lost only if a hostile organisation saw it and its nearest
exit was farther than a third of the distance to the nearest enemy; unconscious units nobody saw
were carried out.)

## 3. What X-COM recovers

The result writer (`0x156A0`) decides which items go back to the city, before the city program
takes them (UFO2P `0xB34A0`):

- Built-in alien weapons (items 75-83 and 86) are always destroyed.
- An item carried by a dead X-COM unit, or by a non-X-COM unit that is down, is put on the ground
  first.
- On a win (result 1) every item left becomes X-COM's: the ground items and everything the other
  sides' units still carry, whether those units stand, lie stunned or are dead, aliens, civilians
  and allies alike. Armour left on a body is recovered with the rest.
- Otherwise only what X-COM's units carry is kept; the ground items and everything else are
  destroyed.

Units that left the map (evacuated by an abort or fled) are no longer in the battle and take their
items with them.

**OpenApoc** (`Battle::finishBattle`): on a win the equipment of every non-player unit that is
still on the map and has an inventory is added to the loot, as the ground items already were.
(Before: only ground items were recovered; units that went down dropped everything on the ground
during the battle, but what standing civilians and allies carried was not taken.)
