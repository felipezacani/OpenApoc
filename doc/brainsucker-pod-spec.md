# Brainsucker pods: behaviour of the original game

Reverse-engineered behaviour notes, written from analysis of the original executables. They contain
no original code, decompiler output or disassembly; the raw analysis artifacts stay in the private
reverse-engineering workspace and must not be copied into OpenApoc.

## Source

- Analysed in the patched GOG build (`TACP.EXE` SHA-1 `48ef00969d8880a0a152de1b652853fa7ac27393`),
  2026-12-24. Addresses are GOG addresses.
- Lead from [vanilla-audit/battle-effects.md](vanilla-audit/battle-effects.md) section 2.20.
- One original tick is 1/36 s, 4 OpenApoc ticks.

## 1. Hatching (`0x6AFB0`, every tick from `0x6AF70`)

The routine runs every tick in real time, and in turn-based play only while the aliens take their
turn. Each call visits the next Brainsucker pod (item 57) that lies on the ground (no owner) and is
not marked "no room", cycling through all such pods; with n pods each pod is visited every n ticks.

On a visit the pod hatches if `random(999)` is below `1000 x (1 - 0.9 ^ (n x game speed / 2))`,
rounded down. Per pod and per tick at game speed 1 that is about 51 in 1000, whatever the number
of pods: a pod hatches after about 20 ticks (half a second) on average.

Hatching (`0x6B130`):

- if a living, conscious unit stands on the pod's tile, or the aliens' squads are full, nothing
  happens and the pod is tried again later;
- if no place for the new unit is found, the pod is marked "no room" and never tried again;
- otherwise a Brainsucker of the aliens appears there and the pod is gone.

There is no proximity trigger: any pod on the ground hatches, whether fired from a launcher or
dropped by a dead carrier, wherever the enemies are.

## 2. Comparison with OpenApoc

Fixed in the fork (commit "Brainsucker pods hatch as in the original"):

- OpenApoc primed a launched pod as a proximity item and hatched it only when a hostile unit not
  immune to Brainsuckers came within its trigger range (`BattleUnit::triggerBrainsuckers`, run by
  every unit every tick); dropped pods never hatched. Now `BattleItem::updateHatching` rolls 51 in
  1000 for every 4 ticks for each pod on the ground, in real time and in the aliens' turn-based
  turns, waits while a conscious unit is on the tile or the alien squads are full, and places the
  Brainsucker on the pod's tile. The new saved value is `BattleItem::hatchTicksAccumulated`.
- OpenApoc places the new unit on the pod's own tile and does not search for room, so the "never
  again" case does not arise.
