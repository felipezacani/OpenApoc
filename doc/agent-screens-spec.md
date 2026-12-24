# Agent screens: behaviour of the original game

Reverse-engineered behaviour notes, written from analysis of the original executables. They contain
no original code, decompiler output or disassembly; the raw analysis artifacts stay in the private
reverse-engineering workspace and must not be copied into OpenApoc.

## Source

- Analysed in the patched GOG city program (`UFO2P_GOG`), 2026-12-24. Addresses are GOG
  addresses.
- Follows up `vanilla-audit/maps-agents-ufopaedia.md` item A4. Stat bars, encumbered speed and
  medal thresholds are in that audit, section 3; training and healing in
  [screens-and-periodic-steps-spec.md](screens-and-periodic-steps-spec.md), section 5.

## 1. Service record

The agent panel on the equipment screen (`0x863F0`) shows either the stat bars or the service
record; a toggle (`0xF60B0`) switches between them.

The service record has four lines, 16 pixels apart, starting 107 pixels below the panel's top.
The value is right-aligned to x 60 and the label starts at x 70:

| Line | Value |
|---|---|
| Days service | days since the agent was hired |
| Missions | battles taken part in |
| Kills | units killed |
| Improvement | a percentage, "N%" |

**Improvement** compares the agent's ten stats now with the stats at hire, each in the unit the
stat bars show it in:

    improvement = (sum of current stats) x 100 / (sum of stats at hire) - 100

with integer division. The ten stats are health (the maximum, so wounds do not count), accuracy,
reactions, speed, stamina (shown halved), bravery (shown x10), strength, psi energy, psi attack and
psi defence. A new agent shows 0%. Stats that fell (for example after an injury) make it negative.

**Medals** follow 12 pixels below the Improvement line: one medal for each threshold of
commendation points reached (200, 400, 700, 1000, 1500), drawn left to right 24 pixels apart, the
row centred on x 96 (the row is 24 x medals + 8 pixels wide). The medal pictures are wider than
24 pixels, so they overlap.

OpenApoc: `Agent::getImprovement`, shown by `AgentSheet::displayHistory`
(`data/forms/sheet_agent_history.form`). Before 2026-12-24 OpenApoc had no Improvement line, used
the label "Days In Service" and placed the medals at fixed positions.
