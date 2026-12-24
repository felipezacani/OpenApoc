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

## 2. Load and movement

Analysed in the GOG battle program (`TACP_GOG`). The city program shows the loaded speed with
speed x (S - W) / (S + W), rounded, where S = 16 x strength² and W = (total weight carried)²,
and at least 10 (`UFO2P` `0x87DD0`, see the audit, A6). The battle program computes the same
thing for its units (`0xB9920`, at least 10, a little lower again in one unit state not yet
identified) and, with the same formula, a second per-unit value that is at least 1
(`0x5B0E0`). While a global flag (`0x27A808`, meaning not identified) is set, both treat the
weight as 0.

No load limit was found: a unit carrying more than 4 x strength (where S < W and the formula
goes negative) gets the minimum and still moves. The places that combine strength and carried
weight only lower these values; none stops a unit from moving.

OpenApoc: `Agent::updateSpeed` uses the same formula (its minimum is 8 in its own speed units).
It also refused to move units carrying more than 4 x strength (`BattleUnit::canMove`, the
`overEncumbred` flag); since 2026-12-24 they move. The flag is still computed and saved but no
longer used.

## 3. Deaths

The city program has no memorial screen or death list. Strings 11.0 ("The following people have
been reported dead:") and 11.1 (" has been reported dead.") are never fetched by it. When an
agent dies in the city it adds a city message "Unit killed: " followed by the agent's name, at
the agent's position (`0x7AED0`). OpenApoc does the same (`gameevent.cpp`, "Unit killed: {0}").

## 4. Rearming and equipment templates

- Every 5 minutes the agents at each base top up their clips and loaded weapons from the base's
  stores (`0x87B70`, [game-sequence-spec.md](game-sequence-spec.md)); OpenApoc has this step.
- The original has no equipment templates and no automatic equipping: no string, button or
  routine for them. OpenApoc's templates (`OpenApoc.NewFeature.EnableAgentTemplates`, on by
  default) are an OpenApoc extra.

## 5. Not compared yet

- **Assign screen.** The original's "Unassigned Agents" / "Vehicle Assignments" screen
  (`0x72300`-`0x72800`) draws its texts in several colours (font colour values 1, 2, 3 and 6).
  From play (upstream issue #1201): names and vehicles are dim, and turn bright when selected, one
  by one or all of a vehicle's crew by selecting the vehicle; OpenApoc draws boxes instead. Which
  colour value means what was not traced.
- **Agent equipment screen.** The item panel (`0x86E00`-`0x873A0`) draws each stat as a label,
  a value and a bar (`0x87450`): Weight (bar scale 500), then for a weapon with its clip Power,
  Accuracy (100 - stored), Fire rate (1000 / reload) and Range (stored / 16), then "Ammo Type:"
  or "Ammo types:", and for a clip Power and "Rounds" ("(Recharges)" when it recharges). It has
  no storage-space line; OpenApoc's `AEquipmentSheet` adds "Storage" as its second line, and the
  same sheet serves the buy and sell screen, so removing it there needs that screen checked
  first. The armour lines, the slot layout and the total weight display were not compared.
