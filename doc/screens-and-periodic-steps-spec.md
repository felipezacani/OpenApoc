# End, switch and takeover screens; score category 7; healing, training, repair; music

A companion of [game-sequence-spec.md](game-sequence-spec.md), written from the reverse-engineered
GOG programs on 2026-12-23 (behaviour in our own words; no original code).

GOG city program (`UFO2P_GOG`) unless stated; battle program `TACP_GOG` for the battle music.

## 0. Text drawing (needed to read the screens)

`0x27020` draws a string: EAX text, EBX x, ECX y (top of the first line), EDX colour value, one
stack byte = font. Four globals, cleared again after every call, change the layout:

| Global | Meaning |
|---|---|
| `0xD4D12` | wrap limit: a line breaks at a space when x + line width would pass this absolute x |
| `0xD4D14` | centre x: each line is placed at centre - width / 2 (x argument ignored) |
| `0xD4D16` | centre y: the block is centred vertically on this y |
| `0xD4D18` | right edge: each line ends at this x |

After drawing, `0x183ADE` holds the y below the last line (next line position).

| Font | File | Line step | Colour |
|---|---|---|---|
| 0 | `UFODATA/SMALFONT.DAT` + `.SPC` (glyphs 14 x 15) | 14 px | glyph pixel 1..2 looked up in the 3-byte scheme `0xE69F0 + 3 x EDX`; schemes 0 and 1 both give palette indices 1 and 2 |
| 1 | `UFODATA/SMALLSET.DAT` (sprite glyphs, widths at `0xE6925`) | 12 px | the sprite's own colours |
| 2 | `UFODATA/BIGFONT.DAT` + `.SPC` (glyphs 14 x 24) | 28 px | glyph pixel + (EDX - 1) |

These are OpenApoc's `smalfont`, `smallset` and `bigfont`.

The date text (`0x988C0`, arguments weekday, day, month, year) is built as
weekday name (group 36: "Monday".."Sunday") + ", " + ordinal day (group 35: "1st".."31st") +
month (group 26, stored with a leading space and a trailing ", ": " March, ") + the year in decimal,
giving e.g. **"Tuesday, 7th March, 2084"**. Weekday 0 is Monday; the month index is 0-based.

Numbers are plain decimal with a leading "-" when negative, no thousands separators (`0xC0769`).

## 1. Defeat and victory screens (`0x60C80` LOSE.PCX, `0x60F50` WIN.PCX)

Both are built the same way:

1. The screen is cleared, the palette set to black, `ufodata/lose.pcx` or `ufodata/win.pcx`
   (full 640 x 480) loaded and copied to the screen.
2. Texts, all on top of the picture:

| Text | String | Position | Font | Layout |
|---|---|---|---|---|
| Title (defeat) | 44.17 "X-COM IS DEFEATED" | y = 6, centred on x = 320 | 2 (big) | colour value 0xE6: palette index = glyph pixel + 229 |
| Title (victory) | 44.18 "THE ALIENS ARE DEFEATED" | same | same | same |
| Date | the current date, e.g. "Tuesday, 7th March, 2084" | x = 24, y = 388 | 0 (small) | left aligned, colour scheme 0 |
| Score | 44.19 "Final Score> " followed by the number, e.g. "Final Score> 12345" | x = 24, 4 px below the date (y = 406) | 0 | same |
| Reason (defeat) | 44.20 if reason 1 (bad debts), 44.21 if reason 2 (no bases); nothing for any other value | x = 24, 4 px below the score (y = 424) | 0 | wraps at x = 576, 14 px per line |
| Text (victory) | 44.22 | same as the reason | 0 | same |

   The title sits in the metal bar at the top of the picture. The texts are:
   - 44.20: "Due to bad debts the X-COM organization has been closed down. All operations have
     ceased, bases dismantled and personnel discharged. With no other hope for humanity the Aliens
     will inevitably conquer Earth."
   - 44.21: "All X-COM bases have been destroyed. All research data is lost and all personnel have
     left. With no other hope for humanity the Aliens will inevitably conquer Earth."
   - 44.22: "The Aliens have been defeated. With all Dimension Gates closed and their homeworld
     destroyed the Aliens cannot get through to our Dimension. We are victorious."
3. **Final score**: the sum of week value + total of categories **0 to 6 only** (the loop stops at
   7, `0x60CCF`). Category 7, alien buildings destroyed, is left out of the final score, although
   the score screen's own total (`0x98838`) adds all 8. This is the same in both screens.
4. Two click areas, both the rectangle x 602..639, y 443..479 (the round "OK" button drawn in the
   bottom right corner of both pictures); one also answers the Enter key, the other Escape. The
   palette fades in (10 steps of 12 ms), then the screen waits. **Only a click on the OK button,
   Enter or Escape closes it**; a click elsewhere does nothing.
5. On closing, the speed is set to 1 and a redraw requested (irrelevant: the caller then ends the
   program with exit code 0x33 for defeat, 0x34 for victory, and the launcher plays the video).

Confidence: high for strings, fonts, positions, score loop and the close input (read from
the code; the OK button checked against the pictures). The exact wrap rule (absolute x 576, not a
width of 576) is read from the line-break test; medium. Open: none.

## 2. City switch screens in `0x6E080` (ENTDIM.PCX, RETDIM.PCX)

`0x6E080(new city)`; new city 1 (alien dimension) uses `UFODATA/ENTDIM.PCX` and text 22.108
**"Switching to Alien Dimension"**; new city 0 uses `UFODATA/RETDIM.PCX` and 22.109
**"Returning to city"**.

1. Screen cleared, palette black, the picture loaded (full screen).
2. The text goes through `0x2F160`, a status-bar helper: it draws a framed panel (style 2) across
   the bottom of the screen, x 0..640, y 440..482, then draws the text with font 0 (small),
   colour scheme 1 (same colours as 0), centred horizontally on x = 320 and vertically on
   y = 461, clipped to that strip.
3. The palette fades in (10 steps x 12 ms).
4. With the picture showing, the program saves the city it leaves and loads the other one (map,
   buildings, vehicles; for the alien dimension also the UFOs per type, see section 7).
5. Palette fade-out (10 x 12 ms), screen cleared, the city view redrawn.

There is no wait and no input: **the screen stays up exactly as long as the load takes**, plus
the two fades. Afterwards **the speed is 1** (`0xD4D58 = 1`, the first running speed, the same
value the first speed button sets). The day loop that calls it (`0x105D0`) also sets speed 1 after
a switch into the alien dimension.

OpenApoc (be7ae149) shows the picture for 1.5 seconds, since its switch takes no loading time,
without the fades. The framed panel (settled 2026-12-24): `0x2F160` calls `0x28AC0` with (0, 440,
640, 42, style 2); the style table at `0xD5094` gives tile block 2 of `UFODATA/BUTGRAF.DAT` (4x4
pieces, counted w/4 x h/4, so the frame covers y 440..479) and fill colour 240 over x 4..635,
y 444..477. In the picture's palette (ENTDIM = RETDIM): a 1-pixel black outline 244 (16,16,16);
top and left a light line 234 (182,182,181) then a dark groove 243 (33,33,33); bottom and right
mid grey 236 (150,150,150); fill 240 (82,84,84). A dark grey bevelled bar. OpenApoc draws the
text on the picture without it.

Confidence: high for files, strings, font, centring, no input and the speed. The panel rectangle
is from the call arguments (EAX 0, EDX 440, EBX 640, ECX 42); medium on the exact frame shape.

## 3. Alien takeover screen in `0x6FE10` (INFILT.PCX)

**When**: `0x6FE10` is part of the 5-minute bundle (`0x4A9D0`), human city only (it returns at
once in the alien dimension). Each call checks a single organisation index taken from a rotating
counter (`0xF3DB4`): after the check the counter goes up by 1 and wraps from 61 back to 2. Only
indices 2..26 are organisations (27 and above do nothing), so **each organisation is checked once
every 60 calls = every 5 game hours**. It is not a weekly event.

**Check**: the organisation is not already alien-controlled (byte +0x11 of its record, `0x17FB4C`
table, 0x1B6 bytes each, is 0) and `random(0..100) < infiltration - 100`, where infiltration is the
int32 at `0x13F4C8 + org x 0xE0`. So nothing happens at 100 or below, and the chance per check is
(infiltration - 100) / 101.

**Effects** (before the screen): infiltration set to 200; the alien-controlled flag set;
relations org->X-COM and X-COM->org set to -100, org->Aliens and Aliens->org set to +100; then for
every other organisation that is already alien-controlled, both directions set to +90 (relation
matrix `0x16EC28`, 28 x 28 signed bytes).

**Screen**: palette black, screen cleared, `ufodata/infilt.pcx` loaded, then:

| Text | String | Position | Font |
|---|---|---|---|
| X-COM funds | the X-COM balance as a number | x = 569, y = 10 (next to the "$" of the picture) | 0, colour scheme 0 |
| Title | 22.78 **"ALIEN TAKEOVER"** | y = 6, centred on x = 320 | 2 (big), colour value 0xE6 |
| Date | current date ("Tuesday, 7th March, 2084" form) | x = 28, y = 85 | 0 |
| Organisation | its name from group 9 (index = organisation index, e.g. 9.3 "Megapol") | x = 28, y = 110 | 0 |
| Body | 22.79 (below) | x = 28, y = 150, wrap at x = 568 | 0 |

The organisation name is **its own line**, not inserted into the text. 22.79 reads: "Our
intelligence sources have informed us that the Aliens have taken control of this organization.
This means that they will actively assist the Aliens and oppose the work of X-COM. We will be
forced to stop all trade relations with them and must be cautious when conducting operations
within their buildings. Right and wrong no longer exists for these people, we must do all we can to
protect the city from them. This must not be the end. We will fight on."

**Closing**: the same OK button as the end screens (x 602..639, y 443..479) plus Enter and Escape.
The palette fades in, the loop redraws the right-hand button column when asked, and ends on the
OK click or either key; then palette fade-out, screen cleared, city redrawn.

**Pause**: the screen is modal, so the game is frozen while it is up, but **the speed is not
changed**: play continues at the previous speed afterwards. It is not logged as a message.

**Fixed (f2d04ee2):** `TakeoverScreen` shows the picture and texts above, over the city view, and
closes on OK, Enter or Escape. Play goes on at the same speed.

Confidence: high. The Aliens organisation's own +0x11 flag is never set (settled 2026-12-24): only
new game (0 for all, `0x1522F`), the takeover (indices 2 to 26 only) and a routine nothing calls
(`0x7AD50`) write it, so the +90 loop never overwrites the +100 towards the Aliens.

## 4. Score category 7 table

`0x1304D8`: 10 x int32 = **400, 400, 300, 500, 300, 250, 250, 350, 300, 500** (confirmed in both
builds).

| Build | File offset |
|---|---|
| `bin/UFO2P_GOG.EXE` | **0x19297C** (1649020) |
| `bin/UFO2P.EXE` v1.0 | **0x191B7C** (1645436) |

**Index**: the after-battle code (`0xB3FA0`, at `0xB4002`..`0xB4030`) takes the battle building
index (`0x244044`), reads that building record's **function field** (+0xAA of the 0xE2-byte
building record at `[0x18276C]`), and uses it as the table index: score category 7 (week value,
via `0x989C0`) += `0x1304D8[function]`. It is **not** the building's position in ALBUILD.BLD. So a
Sleeping Chamber (record 0) with function 2 scores 300. Only for a won battle (`0x244084 == 1`) in
the alien dimension (`0xD5060 != 0`) of scenario kind 1 or 4, right after the building is cleared
(`0xB4A50`).

Confidence: high.

## 5. Healing and training

Agent records: 180 x 0xCE bytes at `0x144918` (all staff: agents, scientists, engineers).
Progress counters: 180 x 12 bytes at `0x13EBD0`: +0 healing, +4 physical training, +8 psi
training. Facility types (16-byte records, `0xDC0F0` = type 14 "Earth"): 20 Medical Bay, 21
Training Area, 22 Psi-gym, 25 Vehicle Repair Bay; each has capacity 10 except the repair bay (1).
Stats in the agent record (current block): +0x3A speed, +0x3B maximum health, +0x3C current health,
+0x3E stamina, +0x3F reactions, +0x40 strength, +0x41 bravery, +0x42 psi energy, +0x43 psi attack,
+0x44 psi defence, +0x46 accuracy (stored inverted: lower is better, displayed as 100 - value).
Initial values are 13 bytes earlier (+0x35 psi energy, +0x36 psi attack, +0x37 psi defence).

### Every 30 minutes (`0x4A940`: when the minute counter is divisible by 30, human city only)

`0x6BD50` is called twice (each call rebuilds the same counts, so twice changes nothing), then
`0x6BEC0` twice (so progress is added twice).

**Counting (`0x6BD50`)**: for each active base, for each of its 64 tiles: a finished tile
(build days 0) whose type is 16 or more counts one facility of that type. Big facilities store
their type only on one tile (the other three hold markers 201..203), so a facility counts once.

Who is an **occupant**: an agent record that is in use (+0x7D != -1), +0x21 = 0, and **at its home
base** (+0x24): either inside a building (+0x7D = 1) that is also its destination (+0x7E = +0x80)
and belongs to that base, or in a vehicle (+0x7D = 3) docked at that base's building. Then:
- current health below maximum -> occupant of the **medical** count (any staff, assignment ignored);
- otherwise, if +0x21 = 0 and +0x23 = 0: training assignment +0xC8 = 1 -> **psi** count,
  +0xC8 = 2 -> **physical** count; 0 -> none.
Agents away from their base, wounded or not, are not counted and get nothing.

**Progress (`0x6BEC0`)** for the same agents (same location test, +0x21 = 0):
- wounded: healing += min(10, capacity(10) x 10 x medical bays / medical occupants);
- not wounded, +0xC8 = 2: physical += min(10, 10 x 10 x training areas / physical occupants);
- not wounded, +0xC8 = 1: psi += min(10, 10 x 10 x psi-gyms / psi occupants).
Integer division, no lower limit (one bay with 101 or more patients gives 0). This call does not
test +0x23, so an agent with +0x23 set trains without being counted as an occupant. A wounded
agent assigned to training gets only healing until healed.

Maximum: 10 per call, 2 calls per half hour = 40 an hour = 960 a day.

### Daily (`0x6C020`, from the daily construction step `0x6BC00`; all 180 records, no location test)

1. Records with +0x21 = 0: **+0x26 "Days service"** (shown on the service record screen with 29.14)
   and **+0x2C**, the commendation points, each +1.
2. **Healing**: current health = min(current + healing / 48, maximum), integer division (the rest
   is lost); healing progress reset to 0. Full capacity gives 960 / 48 = 20 health a day.
3. Records whose +0xB3 is 2 (the Android agent type; +0xB3 is the gender byte, 2 for androids)
   skip training. (The assignment UI also refuses to assign them.)
4. **Physical**: if physical progress >= 160, it is **reset to 0** (not reduced by 160, so at most
   one rise per day) and each of these is rolled once, r = random number:
   - accuracy: r in 0..99; if r < stored - 4, stored -1 (displayed accuracy +1; chance
     (96 - displayed) / 100);
   - reactions, speed, strength: r in 0..99; if r >= value, value +1 (chance (100 - value) / 100);
   - stamina: r in 0..199; if r >= value, +1 (chance (200 - value) / 200);
   - health: r in 0..99; if r >= maximum, maximum +1 and current +1.
   No caps besides the chances. Bravery and psi are not trained here.
5. **Psi**: if psi progress >= 160, reset to 0, then in this order:
   - psi attack: if random(0..99) < 3 x initial attack - current attack, current attack +=
     current energy / 20 (integer), capped at 100;
   - psi defence: same with defence, capped at **99**;
   - psi energy: if random(0..99) < 3 x initial energy - current energy, +1, capped at 100.
   An agent with psi energy below 20 cannot gain attack or defence.

So progress only matters as "reached 160 by midnight": a physical or psi trainee gets one set of
rolls per day if the facility gave him at least 1/6 of the full rate.

OpenApoc (af037fa1) follows this: `GameState::updateAgentFacilities` every half hour,
`Agent::updateDaily` at midnight. It keeps stamina x 10, so the stamina roll is against stamina / 10
and adds 10; accuracy is stored as displayed, so the roll is r < 96 - accuracy.

The record fields (settled 2026-12-24):

- **+0x21** is the organisation the person belongs to, 0 = X-COM: set at creation (`0x79350`), 0 on
  hiring (`0x7ED3A`), and 1 just before a record is freed (`0x7AED0`: sacked, a failed hire, lost
  in battle, new game), which only keeps the "agent lost" message, posted for X-COM members, away.
- **+0x23** is the staff type: 0 agent, 1 to 3 the three kinds of scientist (`0x79350`; hybrids
  and androids reset to 0 by `0x7A5D0`). So training counts agents only.
- **+0x2C** is the commendation points: 0 at creation, +1 a day, +10 per battle survived
  (`0xB2E80`). In battle it is the unit's +0x40, which grows by the damage the unit takes on every
  hit (`0x5F240`) and by the victim's +0x44 for each hostile unit it kills (`0x6025D`). The service
  record shows one medal per threshold reached, 200, 400, 700, 1000 and 1500 (`0x86D02`; the
  battle screen the same, `0x55A15`). +0x28 is the kills and +0x2A the missions (+1 per battle
  survived). OpenApoc has the same thresholds (`Agent::getMedalTier`).
- **The victim's value** (unit +0x44, settled 2026-12-24): a unit made in battle starts with its
  agent type's value byte (type record +0, plus `random` of the +1 byte, which is 0 for every
  type): 10 for every human and android, Multiworm egg 4, Brainsucker 4, Multiworm 8, Hyperworm 5,
  Chrysalis 3, Anthropod 10, Skeletoid 14, Spitter 8, Popper 8, Megaspawn 30, Psimorph 30,
  Queenspawn 50, Micronoid 15 (`0x1F2DD`, `0x1FA75`). An X-COM agent brings its own value from the
  city (agent record +0x38, unit file +0x28, `0xAD77B`, `0x150D4`), and each promotion adds 2
  (`0xB2809`). OpenApoc counts this as the type's `score` + 2 per rank. Before 2026-12-24 a kill
  added 1 point in OpenApoc; it now adds the victim's value (`BattleUnit::recordKill`).

Confidence: high for formulas, thresholds, rolls, caps and the fields. Open: the minute counter
passed to `0x4A940` assumed to be the minute of the hour.

## 6. Repair (`0x6CA40`, hourly, human city only)

For each active base:
1. B = number of **finished Vehicle Repair Bays** (type 25 tiles with build days 0; one per
   facility, see 5).
2. V = number of vehicles that are in use, **X-COM owned** (+0x12C = 0), +0x174 = 0, docked in a
   building (+0x10A != -1) belonging to this base (`0x70650`), and below the type's maximum health
   (vehicle type table `0x128616 + type x 0x7E`).
3. If B and V are both non-zero: amount = B x 12 / V (integer), at most 12, at least 1.
4. Every X-COM vehicle (+0x12C = 0, +0x174 = 0) whose docked building is the base's building and
   which is damaged gets health += amount; on reaching the maximum it is set to the maximum and the
   message **24.33 "Vehicle Repaired: " + vehicle name** is posted, type 10 (toggle 45.10 "Vehicle
   repaired"), with the vehicle's tile x/y as location and no vehicle id.

So the repair is shared: 12 points an hour per bay, divided among the damaged craft docked there,
capped at 12 per craft. Nothing else repairs: craft away from base or in the alien dimension get
nothing (the step does not run there at all), and **there is no repair for organisation vehicles**
anywhere in this routine (owner must be 0). Organisations replace lost vehicles through purchases
(`0x967E0`, `0x10390`), which is the only "repair" they get. The facility's own capacity field (1)
is not read; 12 is a constant in the code.

OpenApoc (af037fa1) follows this in `City::repairVehicles`; its repair bay has capacity 12, so the
bays' total capacity is B x 12.

Confidence: high for the formula and the message. +0x174 is the city the vehicle is in (settled
2026-12-24): 0 the human city, 1 the alien dimension, 0xFF while crossing a gate (+0x172 then holds
the city it is going to); so only craft in the human city are repaired. I did not search the whole
program for other writers of organisation vehicle health, only the repair routine and the hourly
step.

## 7. Music

### City (`UFO2P_GOG`)

**Counters**: `0x143A6C` is, per city (stride 0x2D4; city 0 at `0x143A6C`), 10 x uint16 = the
number of **alien UFOs (owner 1) of each UFO type 0..9 present in that city**: +1 when the
incursion launcher creates one (`0x6D3F0`, `0x6DAA0`), +1 when one arrives in a city (`0x3AC90`),
-1 when one is removed (`0x58040`, using the current city), all zeroed at new game (`0x6CDD0`).

**Group choice**: at the top of every pass of the main city loop (`0x10940`, around `0x109DE`):
alien dimension -> group 4; otherwise total = sum of the human city's 10 counters: 0 -> group 1,
1..5 -> group 2, 6 or more -> group 3. So it is re-evaluated continuously, not only at track end.

**Music service** (`0xB5FD0`, called from every screen loop):
- In the alien dimension a flag (`0x135824`) is set that is never cleared while the program runs:
  from then on a wanted group 1 is played as **group 4** even back in the human city, until the
  city program restarts (after a battle, or reloading).
- **Action music option** (Options screen checkbox 44.63 "Action music"; stored inverted in
  `0xD4C82`, 1 = off, saved in OPTIONS.DAT): when off, a wanted group 3 becomes group 2. Toggling
  it forces an immediate change (current track marked none, counter set to 51).
- **When the track changes**: if the wanted group is **higher** than the playing group, the
  current track is cut at once: a fade-out starts (fade value 2000 x new group), and when the fade
  ends a new track of the wanted group starts (with a matching fade-in). If the wanted group is
  **lower**, the change waits until more than 50 buffers of 48 KB (0xC000) have been streamed since
  the track started (about 28 seconds at 22050 Hz 16-bit stereo) or the track ends. At a track's
  end the next one is picked from the then wanted group.
- **Track pick**: index = random(0..n) with n = 9, 9, 7, 4 for groups 1..4, looked up in the rows
  at `0x131C0C`; if the group is the same as last time, re-rolled up to 100 times to avoid the same
  track. Rows: group 1: index 0-5 AMBIENCE, 6-9 SILENCE; group 2: EVILNEAR, SCARY, DARKWIND,
  NOTALONE, HUNTING, EVILNEAR, TROUBLE, HYPE_UP, ORGANIC, SLOWMO (UNSETTLE never); group 3: all 8;
  group 4: all 5. Group 1 has an extra rule: when the previous pick was a normal one, 1 time in 5
  the track comes instead from `0x131CC0`[random(0..16)] = BODYBAG, MOODY, CREEPY 5/17 each,
  DANGER 2/17, and the next pick is then always normal. BIGDARK, EERIE, HOLLOW and SEWER are never chosen in the city.
- When Action music is off, a picked track flagged in `0x131AB8` (group 3: ACTION, CHASE, HORROR1,
  ACTION1) is re-picked; since group 3 is never wanted with the option off, this has no effect.

### Battle (`TACP_GOG`)

`0x24030` runs in the main battle tick (`0x116B0`, at `0x117B8`) in every update where game time
advances (skipped while `0xE6C24` is 0, i.e. paused). It counts units that are in use, have health
above 0 and above their stun damage (+0x64 > +0x80, not unconscious), do not belong to the
player's organisation, are **seen by the player's side** (+0x25E + player org), and are hostile in
either direction (`0x21B30`). Any such unit -> group 3, else group 2.

The battle music service (`0xAFDF0`) works exactly like the city's: group 3 wanted while group 2
plays cuts the track at once with a fade-out; group 2 wanted while group 3 plays waits for 51
buffers or the track end; the battle's Action music option (`0xE4B75`) turns group 3 into group 2;
the group is never below 2 (no calm group 1, and group 4 is not reachable in battle).

Confidence: high for thresholds, counters, the option, cut versus wait, and the battle test.
Medium for the "about 28 seconds" (depends on the stream format).
The fade unit is settled in music-spec.md 1: 2000 x the group, of a full 32767, per pass of the main
loop, which runs at most once per BIOS clock tick (18.2 a second). Nothing sets the battle's own
"alien dimension" flag `0x2ACA04` (one read, no write, built-in value 0): dead code.

**Fixed (e9194594, b31b62e4):** OpenApoc follows these rules, the original's track choice and its
fades; music-spec.md has the details.
