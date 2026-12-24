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

- A higher group than the one playing starts a change at once.
- A lower group waits until the playing track has streamed more than 50 buffers of 48 KB, about
  28 seconds of 22050 Hz 16-bit stereo, or until it ends.
- A change fades the playing track out; then a track of the group wanted by then is picked and
  fades in. While the track fades out, no other change starts.
- When a track ends, or after the Action music option changes, the next track comes at once from
  the group then wanted, and fades in.

**Fades** (`0xB7190` starts one, `0xB7070` moves it on; the music service calls it once per pass):

- The music's volume runs from 0 to V = 32767 x music volume / 1000 x master volume / 1000 (the
  options screen's sliders).
- A fade moves the volume by 2000 x g each pass, g being the group the change is for: down to 0
  for a fade out, up from 0 to V for a fade in. So a fade at a lower volume is shorter.
- Both programs run their main loop at most once per tick of the BIOS clock (interrupt 1Ah, 18.2
  ticks a second): the city program waits for the next tick at the end of each pass (`0x10940`),
  the battle program likewise, except during the player's own turn in turn-based play (`0x11904`).
  At full volume and full speed a fade takes 17 passes for group 1 (0.93 s), 9 for group 2
  (0.49 s), 6 for group 3 (0.33 s) and 5 for group 4 (0.27 s).
- Before a battle the city program starts a fade out of 4000 a pass (`0xACD29`), runs the music
  service once and shows "Loading": the music in effect stops.

**OpenApoc** (fixed): `JukeBox::request` follows these rules, with the 28 seconds measured on the
clock from the track's start; `GameState::getCityMusic` and `BattleView::update` choose the group.
The fades are kept in the sound backend (`SoundBackend::fadeMusicIn` and `fadeMusicOut`), at the
original's full-speed rate: 2000 x g / 32767 x 18.2 of full volume a second. The main menu and
each screen's start choose a group at once, and its track fades in. Before: the city always played
group 1 (group 4 in the alien dimension), the battle always group 2, group 3 never played, the
Action music option was saved but never read, and there were no fades.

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

For damage type 6 the routine returns before it plays a sound or makes the explosion
(`0x7E118`). The only payload of that type is the Psi-Grenade's, and the Psi-Grenade has no price,
so the market never sells it. PSIGRNAD, index 0x95, is played nowhere: the one place that loads
0x95 (`0x4479E`) passes it to a drawing routine as a colour.

**OpenApoc** (fixed): DAMAGETYPE_STUN plays STUNGRND; before, the Stun Grapple's explosion was
silent. OpenApoc also plays PSIGRNAD for the psionic blast; not changed, since the original's
game never offers the item.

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

Type 0, every human, has HPAINM1-3 when hurt and HDETHM1-3 at death, and walks with the floor's
footsteps (walk entry -2). The Multiworm's GUNK is a file of the deaths folder.

- Cries (`0x65D70`, a unit's periodic update): it runs for each live, conscious unit once every 18
  battle ticks, half a second of game time (the battle clock counts 36 ticks a second), the units
  spread over the 18 ticks by their number (`0x64B60`). In turn-based play it runs only for the
  units of the side whose turn it is. Each time, a type 1 to 13 with cries cries 1 time in 151,
  one of its cries at random: on average once every 75 seconds of game time. The unit's owner is
  not checked.
- Deaths (`0x60100`): one of the type's death sounds at random; the Multiworm's entry is -1, so it
  dies silently.
- Attack: read only when a leaping Brainsucker lands on a unit (`0x84890`, entered for type 2
  only), which plays BRAINSUK. WORMSPIT, WRMATTAK, QUEENWHP and SPITTER are played all the same, as
  the fire sounds of the aliens' own weapons (the payloads' fire sound, +0x1C). PSIMORPH is in no
  payload and is never played: the Psimorph's attack sound is not a difference.
- Walk (`0x6D5D0`, from the same update): only the first sound of the walk entry; the count is
  never read, so SKELSTP2, SPITTER2, POPPER2 and MEGTRON2 are never played. The step comes from
  the unit's progress through its current tile (+0xEC, 0 to 240 per tile):
  - Multiworm, Hyperworm, Spitter, Popper and Megaspawn: one step a tile, at its start, whatever
    their speed. The Brainsucker counts two a tile, but it has no walk sound.
  - Every other type (humans, Anthropod, Skeletoid and the rest): two steps a tile, at 3/8 and 7/8
    of it; above half its top speed one a tile, on alternate halves by the tile's position. Humans
    alternate the two footstep files of the floor (FTCONC1/2 and the like). No step while the unit
    flies.

**OpenApoc** (fixed): the extractor gives the Brainsucker its third cry, the Multiworm MWORM2 only
and no death sound, and the Hyperworm MWORM1. Each alien type has only its first walk sound, the
Multiworm's being GUNK, and the five types above step once a tile (`AgentType::walkSfxOncePerTile`).
`BattleUnit::updateCrying` checks every 18 ticks of game time and cries 1 time in 151, in turn-based
play only on the unit's side's turn. Before: the Brainsucker had two cries, the Multiworm both MWORM
cries, GUNK as its death and MULTWORM as its walk sound (never played by the original), the
Hyperworm no cry; the Skeletoid, Spitter, Popper and Megaspawn alternated two walk sounds, every
type stepped twice a tile, and every alien not on the player's side cried on a timer of 8 to 24 x
144 screen updates, whatever the game speed (at 60 frames a second, every 19 to 58 seconds), also 7
times in 8 on the other side's turn.

**Other sounds with no play site**: the battle program plays DOORWHSH when a door opens (`0x4E1A0`)
and the floor's OB sound when an object lands (`0x851F9`, index 0xBA + the map part's sound
number). It never plays DOOR1-5, ALERT1-4, GRAVLIFT, HIT1-3 or SCUTTLE: no fixed index and no
computed one reaches them. PSIONIC1, 2 and 4 and PSIONIC5-7 are played at random for psionic
attacks (`0x87A11`, `0x8897F`). OpenApoc's gravity lift sound is its own new feature, off by
default.

**Buttons**: both programs play BUTTNDRP (index 0x31) when a button goes down, from each screen's
generic button handler (city `0x28564` and seven more, battle `0x39B14` and three more). Neither
plays BUTTON1 (index 0x32 or 0x99). **OpenApoc** (fixed): its buttons and check boxes play BUTTNDRP
on mouse down; before, BUTTON1.

Confidence: high for the tables, the group rules, the fades, the play sites, the step and cry
rules. Medium for "above half its top speed" (the test compares the unit's +0xF8 with half its
+0xFE, read as speed and top speed) and for the side test of turn-based cries. The fade times
assume the original at full speed: on a slow machine a pass takes longer than a BIOS tick.
