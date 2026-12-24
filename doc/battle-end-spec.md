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
