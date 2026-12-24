# Ufopaedia: sections, entry order and stat pages

Reverse-engineered behaviour notes, written from analysis of the original executables. They contain
no original code, decompiler output or disassembly; the raw analysis artifacts stay in the private
reverse-engineering workspace and must not be copied into OpenApoc.

## Source

- Analysed in the patched GOG city program (`UFO2P_GOG`), 2026-12-24. Addresses are GOG
  addresses. The Ufopaedia tables are data and sit at the same addresses in CD v1.0.
- Follows up `vanilla-audit/maps-agents-ufopaedia.md` items U1b, U2 and U3. Which entries research
  unlocks is in [research-spec.md](research-spec.md); the unused pictures are in
  [game-sequence-spec.md](game-sequence-spec.md), section 11.

## Summary

- The viewer steps through nine sections in a fixed order: Organisations, Vehicles, Vehicle
  equipment, Equipment, Facilities, UFOs, Aliens, Alien buildings, Buildings.
- Within a section, entries are shown in the order of their data index (the organisation, vehicle
  type, item, facility or building function they describe), skipping locked ones; the section's
  title page comes before the first entry.
- Each kind of entry has a stat page: lines of label and value above the text. Armour pages list
  the whole set; building pages show the alien infiltration potential; vehicle equipment pages end
  with centred "Cloaks Craft", "Teleports" and "Dimension shifts" lines.
- The Bio-Transport Module page is open from the start.

## 1. Sections

The Ufopaedia table (281 entries of 8 bytes at `0x12F9FE`, count at `0x12F55C`) gives each entry
a section number, a data index, a picture and a text. The viewer (`0x89980`) moves between
sections in the order of the 9-entry list at `0xF6114` (its inverse is at `0xF6138`):

| Step | Section | Title picture | OpenApoc category |
|---|---|---|---|
| 1 | 4 Organisations | `L-TITLE` | `PAEDIACATEGORY_ORGANISATIONS` |
| 2 | 0 Vehicles | `V-TITLE` | `PAEDIACATEGORY_VEHICLES` |
| 3 | 2 Vehicle equipment | `VW-TTL` | `PAEDIACATEGORY_VEHICLE_EQUIPMENT` |
| 4 | 3 Equipment | `W-TITLE` | `PAEDIACATEGORY_EQUIPMENT` |
| 5 | 1 Facilities | `F-TITLE` | `PAEDIACATEGORY_BASE_FACILITIES` |
| 6 | 9 UFOs | `U-TITLE` | `PAEDIACATEGORY_ALIEN_CRAFT` |
| 7 | 6 Aliens | `A-TITLE` | `PAEDIACATEGORY_ALIENS` |
| 8 | 8 Alien buildings | `AB-TTL` | `PAEDIACATEGORY_THE_ALIEN_DIMENSION` |
| 9 | 7 Buildings | `B-TITLE` | `PAEDIACATEGORY_BUILDINGS` |

"Next section" goes one step down the list and wraps from Buildings to Organisations; "previous
section" goes up and wraps the other way. Both land on the section's title page. Sections 5
(VIPs) and 10 (X-COM staff) are not in the list and are never shown.

## 2. Entries and their order

The viewer keeps a position inside the section: -1 for the title page, then 0 up to the section's
size (table at `0x12F9E8`, one value per section). For each position it looks for the entry with
that section and that data index (`0x89360`); when there is none, or the entry is still locked
(one byte per entry at `0x1302C6`, saved with the game), it keeps moving in the same direction.
Past the last position it returns to the title page, and before the title page it goes to the
last position.

So the order inside a section is the order of the data index, which is also the order of the
table except for two buildings:

- Organisations: by organisation index (X-COM, Alien, Government, Megapol, Cult of Sirius, Marsec,
  ...).
- Vehicles: by vehicle type (Police Hovercar, Airtaxi, Rescue Transport, ...; the X-COM craft
  after the civilian flyers; the road vehicles last).
- Vehicle equipment and Equipment: by item index (Bolter 4000 first; AP Grenade first, then the
  weapons each followed by their clips, the alien weapons, the gadgets, then the three armour
  sets; Psiclone and Elerium last).
- Facilities: by facility type (Access Lift, Living Quarters, Stores, ...).
- UFOs: Probe to Mothership, then Alien Propulsion, Alien Control Systems, Alien Energy Source.
- Aliens: Brainsucker Pod, Brainsucker, its autopsy, Multiworm Egg, its autopsy, Multiworm, ...,
  Overspawn, its autopsy, then the three alien studies.
- Alien buildings: by building function (Incubator Chamber first), then Dimension Gates, The Alien
  Dimension, One Way to Win.
- Buildings: by building function (Senate 1, Police Station 2, ..., Sensodrome 9, ..., Temple of
  Sirius 36). The Sensodrome and Car Factory records are at the end of the table, but the viewer
  shows them in function order.

An armour piece opened from elsewhere is moved to its set's entry: items 60-64 show 61 (Megapol),
65-69 show 66 (Marsec), 70-74 show 71 (X-COM shields).

## 3. Stat pages

Each page kind has its own routine, called from the page draw (`0x89360`, jump table at
`0x89334` by the entry's data kind). The lines are drawn in the small font: the label starts at
x 338 and the value ends at x 600 (right-aligned), one line every 16 pixels. The description
starts one empty line below the last stat line. Numbers are plain decimal.

| Page | First line at y |
|---|---|
| Vehicle (`0x8A420`) | 72 |
| Facility (`0x8A900`), vehicle equipment (`0x8AAF0`), equipment (`0x8B750`) | 80 |
| Building | 66 |

### 3.1 Vehicles and facilities

Vehicles: Constitution, Armor (the sum of the six armour values), Weight, Passengers, Weapons
space, Weapons slots, Engine size, Equipment space. Facilities: Construction cost ($), Days to
build, Weekly cost ($), and Capacity when it is not 0.

### 3.2 Vehicle equipment (`0x8AAF0`)

Weight, Size ("WxH"), then by kind:

- Engines: Power, Top Speed.
- Weapons: Damage, Accuracy (%), Range (half the stored range, in m), Fire Rate (36 / reload,
  "r/s" with two decimals); when the weapon uses ammunition, Ammo type and, when the record's
  per-shot field (+0x0A) is not 0, Ammo capacity = maximum ammunition / that field; Turn Rate when
  not 0.
- General equipment, each only when not 0: Accuracy (+%), Cargo, Passengers, Aliens Held, Jamming
  (%), Shielding (+), then the abilities as centred lines with no value: "Cloaks Craft",
  "Teleports", "Dimension shifts".

There is no storage-space line. The Dimension Shifter page (data index 48) is an ordinary vehicle
equipment page (Weight, Size, "Dimension shifts"); its text says "NOT USED!".

### 3.3 Equipment and armour (`0x8B750`)

Armour (the three set entries only): "Weight" with the total weight of the set's five pieces, then
a "Protection" line with no value, then one line per piece with the piece's name and armour value,
in item order: leg, body, right arm, left arm, head. For the Megapol set: Weight 55; 42, 45, 38,
38, 44.

Other items: Weight, Size, then

- thrown weapons and mines (a weapon with its own ammunition): Power, Damage Type;
- a weapon with one clip type: Power, Damage Type, Range, Fire Rate of that clip;
- a weapon with several clip types: the same four lines, each "Depends on clip";
- a clip: Power, Damage Type, Range, Fire Rate;
- anything else: nothing more.

There is no storage-space line.

### 3.4 Organisations

Balance, Income, the relation sentence and Alien Infiltration (as a percentage, half the stored
value) for organisations other than the aliens. Unchanged from OpenApoc.

### 3.5 Buildings

When the building function's infiltration speed (table `0xE0D48`, one value per function) is not
0, one line: "Alien infiltration potential: " and, right-aligned, the word for the speed: 1 Very
low, 2 Low, 3 Average, 4 High, 5 Very high. In the data the Senate has 5, Corporate HQ 4, the
offices, homes, shops and public buildings 3, factories, utilities, slums and the Rescue Station
and Astrodome 2, and the People Tubes 0 (no line). No function has 1.

## 4. Pages open at the start

An entry is shown only when its byte at `0x1302C6` is set. The initial values come with the table;
research sets them when a topic completes (`0xACA00`). Besides the section titles, organisations,
facilities and buildings, the X-COM and civilian vehicles and the equipment on sale at the start,
the **Bio-Transport Module** (entry 151) starts open, although it also has a research topic
(Bio-Transport Module, available from the start). In the pre-release beta it started locked.
Every other entry's starting state matches OpenApoc's research links.

## 5. OpenApoc

- The section order is kept in `UfopaediaCategory::getSectionOrder` (categories not in the list
  follow in key order); the entry lists in `data/common_patch/gamestate/ufopaedia.xml` are in the
  original's order.
- Building pages find their building function through its `ufopaedia_entry`.
- Armour pages list the pieces with the same damage modifier as the set's body piece.
- Money: the original writes plain "$" and digits; OpenApoc adds thousands separators while the
  option `OpenApoc.NewFeature.formatAsCurrency` is on (an OpenApoc extra, options lane).
- Not matched: the vehicle equipment "Ammo capacity" shows the maximum ammunition, because the
  per-shot field (+0x0A of the item record at `0x1296A4`, 24 bytes per item) is not extracted. It
  is 1 for every weapon with ammunition except the Rendor Plasma Gun (2: 140 shown as 70) and the
  Plasma Multi-System (3: 90 shown as 30). Firing takes one unit per shot in both games
  (`0x5A378`), so this changes only the page.

## Addresses (GOG city program)

| Address | What |
|---|---|
| `0x12F9FE` | Ufopaedia table, 8 bytes per entry: section, data index, picture, text |
| `0x12F55C` | Number of entries (281) |
| `0x12F9E8` | Size of each section, one value per section |
| `0x1302C6` | Open flag per entry (initial values in the program, saved) |
| `0xF6114` / `0xF6138` | Section order and its inverse |
| `0x89980` | Viewer: navigation |
| `0x89360` | Page draw: picture, title, text, stat page by kind |
| `0x8A420` / `0x8A900` / `0x8AAF0` / `0x8B750` | Vehicle, facility, vehicle equipment and equipment stat pages |
| `0xE0D48` | Infiltration speed per building function |
| `0x139D34` | Armour records, 10 bytes each; the first byte is the armour value |
