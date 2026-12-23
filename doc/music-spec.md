# Music and sound

How the original X-COM: Apocalypse chooses its music, and which sounds it plays for alien cries
and deaths, explosions and buttons. Worked out from the patched GOG programs: `UFO2P.EXE` (the
city program) and `TACP.EXE` (the battle program); CD v1.0 behaves the same. This describes
behaviour only, in our own words. Addresses are those of the GOG programs. The music findings
were first written in screens-and-periodic-steps-spec.md 7; this document adds the track choice
and the sounds.

## 1. Music groups

The `MUSIC` file holds 33 tracks in four groups, the original's `/MUSIC/GROUP_n/` names:

| Group | OpenApoc playlist | Tracks, in order |
|---|---|---|
| 1 calm | `city.xml` | AMBIENCE, BIGDARK, BODYBAG, CREEPY, DANGER, EERIE, HOLLOW, MOODY, SEWER, SILENCE |
| 2 tense | `tactical.xml` | DARKWIND, EVILNEAR, HUNTING, NOTALONE, SCARY, TROUBLE, HYPE_UP, ORGANIC, SLOWMO, UNSETTLE |
| 3 action | `action.xml` | ACTION, CHASE, DRAMA1, HORROR1, ACTION1, ACTION2, DRAMA2, HORROR2 |
| 4 alien | `alien.xml` | FEAR, LOWTONE, MINDMAZE, STRANGE, TEXTURE |

The city program's track length table (`0x193FA8` in the GOG file, 16 per group) gives the same
lengths, in the same order, as OpenApoc's playlist entries, so playlist index n is the original's
track n of the group.

**The group wanted**, asked for on every pass of each program's main loop:

- City: the alien group in the alien dimension. Otherwise, by the alien UFOs present in the human
  city (counted whether X-COM has seen them or not): none the calm group, 1 to 5 the tense group,
  6 or more the action group.
- Battle: the action group while the player's side sees a unit that is alive, conscious, not the
  player's, and hostile to the player or the player to it; otherwise the tense group. It is asked
  only while game time runs. The battle never asks for the calm or the alien group.
- Once the city has been in the alien dimension, a wanted calm group plays as the alien group
  until the city program restarts: after a battle, or a load.
- With the Action music option off, a wanted action group plays as the tense group. Changing the
  option starts a new track at once.

**Changing group** (`0xB5FD0` city, `0xAFDF0` battle):

- A higher group than the one playing cuts the track at once (with a fade).
- A lower group waits until the playing track has streamed more than 50 buffers of 48 KB, about
  28 seconds of 22050 Hz 16-bit stereo, or until it ends.
- When a track ends, the next one comes from the group then wanted.

**OpenApoc** (fixed): `JukeBox::request` follows these rules, with the 28 seconds measured on the
clock from the track's start; `GameState::getCityMusic` and `BattleView::update` choose the group.
The main menu and each screen's start still choose a group at once. Not done: the fades (their
length unit was not resolved). Before: the city always played group 1 (group 4 in the alien
dimension), the battle always group 2, group 3 never played and the Action music option was saved
but never read.

## 2. Track choice

Each group has a row of 10 entries at `0x131C0C`; a pick rolls an index from 0 to n inclusive
(n = 9, 9, 7, 4 for groups 1 to 4) and plays the row's track:

| Group | Row (track numbers) |
|---|---|
| 1 | 0 0 0 0 0 0 9 9 9 9 (AMBIENCE 6 in 10, SILENCE 4 in 10) |
| 2 | 1 4 0 3 2 1 5 6 7 8 (EVILNEAR twice as often, UNSETTLE never) |
| 3 | 0 1 2 3 4 5 6 7 |
| 4 | 0 1 2 3 4 |

- When the group is the same as the last pick's, it rolls again, up to 100 rolls in all, while the
  track is the last one.
- Group 1 only: after a normal pick, one pick in five (a roll of 0 from 0 to 4) comes instead from
  a list of 17 at `0x131CC0`: BODYBAG, MOODY and CREEPY five times each, DANGER twice. The next
  pick is then always a normal one, and does not roll again against the last.
- BIGDARK, EERIE, HOLLOW, SEWER and UNSETTLE are never played.

**OpenApoc** (fixed): `MusicPicker` makes the same choice. Before: each playlist was shuffled.

## 3. Sounds

Both programs share one sound table of 215 names, 64 bytes each (`TACP.EXE` file offset
`0x2F675C`). The play routine returns at once for -1.

**Explosions** (`TACP 0x7E000`): the explosion's kind is its payload's damage type (the byte at
+0x20 of the 38-byte payload record, OpenApoc's `AgentPayloadData::damage_type`):

| Damage type | Sound |
|---|---|
| 0 smoke, 1 alien gas, 3 stun gas | GASEXPLS |
| 2 incendiary | FIREXPLS |
| 4 explosive | EXPLOSN1 (radius 5 or more), EXPLOSN2 |
| 5 stun (the Stun Grapple) | STUNGRND |
| 6 psionic blast and above | none from this routine |

**OpenApoc** (fixed): DAMAGETYPE_STUN plays STUNGRND; before, the Stun Grapple's explosion was
silent. (OpenApoc also plays PSIGRNAD for the psionic blast; no play site for PSIGRNAD was found
in the battle program. Not changed.)

**Aliens** (`0x27A884`, 16 bytes per unit sound type: first sound and count for the attack, cry,
death and walk sounds):

| Type | Alien | Attack | Cries | Death | Walk |
|---|---|---|---|---|---|
| 1 | Multiworm egg | SPITTER | - | WORMEGG | - |
| 2 | Brainsucker | BRAINSUK | BRNSUKR1-3 | BRNSUKR2 | - |
| 3 | Multiworm | WORMSPIT | MWORM2 | - | GUNK |
| 4 | Hyperworm | WRMATTAK | MWORM1 | HYPWRM01 | HYPWORM1 |
| 5 | Chrysalis | - | SALISCRY | CHRYSALS | - |
| 6 | Anthropod | - | ANTHRPD1-2 | ANTHRPD1 | ANTHROP1 |
| 7 | Skeletoid | - | SKELETLD | SKELETD1 | SKELSTP1-2 |
| 8 | Spitter | SPITTER | SPITTR1-2 | SPITTR1 | SPITTER1-2 |
| 9 | Popper | - | POPPER1-2 | - | POPPER1-2 |
| 10 | Megaspawn | - | MEGTRON | MEGHOWL | MEGTRON1-2 |
| 11 | Psimorph | PSIMORPH | PSIMRPH1-2 | HOWL | - |
| 12 | Queenspawn | QUEENWHP | QUEENSP1 | QUEENSP2 | QUEENSPN |
| 13 | Micronoid | - | - | - | - |

- Cries (`0x65D70`): a type 1 to 13 with cries cries 1 time in 151 each time it is checked, one of
  its cries at random.
- Deaths (`0x60100`): one of the type's death sounds at random; the Multiworm's entry is -1, so it
  dies silently.
- Attack: read only when a leaping Brainsucker lands on a unit (`0x84890`, entered for type 2
  only), which plays BRAINSUK. So PSIMORPH, QUEENWHP, WORMSPIT and WRMATTAK in this column are
  never played: the Psimorph's attack sound is not a difference.

**OpenApoc** (fixed): the extractor gives the Brainsucker its third cry, the Multiworm MWORM2 only
and no death sound, and the Hyperworm MWORM1. Before: the Brainsucker had two cries, the Multiworm
both MWORM cries and GUNK as its death, the Hyperworm no cry. Not changed: walk sounds (the
Multiworm's GUNK step; the step sites `0x6D6E8` and others play on given animation frames, which
were not traced) and the cry timing (OpenApoc's own timer).

**Buttons**: both programs play BUTTNDRP (index 0x31) when a button goes down, from each screen's
generic button handler (city `0x28564` and seven more, battle `0x39B14` and three more). Neither
plays BUTTON1 (index 0x32 or 0x99). **OpenApoc** (fixed): its buttons and check boxes play BUTTNDRP
on mouse down; before, BUTTON1.

Confidence: high for the tables, the group rules and the play sites above. Open: the fade unit; the
step sound trigger; how often the cry check runs.
