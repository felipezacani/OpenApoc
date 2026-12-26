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

## 5. Assign screen

The "Unassigned Agents" / "Vehicle Assignments" screen (`0x71990`; its list entries are drawn by
`0xB9900`-`0xB9E60`) marks a selection by the colour of the name only; it draws no boxes and nothing on hover:

- an agent or craft that is selected: colour 2, an agent or craft that is not: colour 3 (the
  item's selected flag picks one of the two);
- base and building headers: colour 4.

Text colours are a table of three palette indices each (`0xE69F0`): the small font's two ink
values (stroke and edge) are replaced by the table's second and third entries. Colour 0 or 1
keeps the font's own (white and grey). With the screen's palette (`location.pcx`,
`locatn2.pcx`, `buildscr.pcx` and `agenteqp.pcx` share these entries):

| Colour | Indices | Stroke | Edge |
|---|---|---|---|
| 2 selected | 7, 97 | (112, 217, 255) | (68, 141, 117) |
| 3 not selected | 109, 86 | (2, 130, 165) | (7, 74, 130) |
| 4 headers | 96, 101 | (76, 162, 134) | (43, 80, 74) |

From play (upstream issue #1201): selecting a craft selects its crew; OpenApoc already does that.
Until 2026-12-26 the crew's names kept their unselected colour when selected through the craft:
`Label::setPalette` did not mark the label for redrawing, and only a label clicked itself was
redrawn by its own events.

OpenApoc: `AgentAssignment` drew a box around selected and hovered items and all names in white.
Since 2026-12-24 it draws the names with these colours (a copy of the font palette with the two ink
colours replaced) and draws no boxes.

## 6. Agent equipment screen

**Slots** (`0xDD31E`, 39 entries of 8 bytes: x, y, width, height in 16-pixel cells, what the slot
takes, then flags): the two hands (1,6 and 12,6, 3x5), two 2x2 slots (3,14 and 11,14), the belts
(1-3,12, 1,13, 12-14,12 and 14,13), the shoulders (5,2 and 10,2), a 4x5 backpack (12-15, 0-4)
and the armour: right arm 5,5 and left arm 9,5 (2x5 each), body 7,5 (2x5), legs 5,10 (6x6),
helmet 7,3 (2x2). OpenApoc's layout (`tools/extractors/extract_agent_types.cpp`, "FULL") had the
same slots except the armour, which was wider (arms 2x6 at 4,5 and 10,5, body 4x4 at 6,5, legs
4x7 at 6,9); since 2026-12-24 it uses the original's. The armour pictures do not move: they are
drawn as the figure, not by slot.

**Total weight:** neither game shows one. The stats panel's speed bar shows the loaded speed
(`0x865C6` calls the speed routine of section 2); OpenApoc's does the same.

**Item panel** (part of the agent panel `0x863F0`, `0x86E60`-`0x87450`). The same panel serves the
buy and sell screen's item view (`0x8FA73`). Each line is a label at x 34 and a number
right-aligned at x 160 (`0x87450`), 16 pixels apart; centred texts are centred on x 96:

- the name (or "Alien Artifact" before research) and Weight (the item with its clip);
- nothing more before research;
- armour: Protection, the type's armour value;
- thrown weapons (a weapon with its own payload): the damage type, then Power;
- other weapons: Accuracy (100 - stored), Fire rate (1000 / the reload time, whole number) and
  Range (stored range / 16) of the loaded clip, or of the first clip when unloaded; then
  - a weapon with built-in ammunition: "Ammo Type:", the damage type, Power, Rounds (the
    maximum) and "(Recharges)";
  - unloaded: "Ammo types:" and the name of every researched clip it takes;
  - loaded: "Ammo Type:", the damage type, Power, Rounds (those left) and Turn rate when the
    payload has one;
- a clip (a general item with a payload): "Ammo Type:", the damage type, Power, Rounds (those
  left, or the full load in the buy and sell screen) and Turn rate when not 0;
- other items: nothing more.

There is no storage-space line. OpenApoc's `AEquipmentSheet` had a "Storage" line, showed
armour as "current / maximum", fire rate in rounds per second, range in tiles, rounds as
"left / maximum", clips with the weapon lines, an unloaded weapon with one clip type as if
loaded, unresearched clips in the list and no Turn rate. Since 2026-12-24 it follows the list
above.
