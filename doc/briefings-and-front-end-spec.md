# Briefings, front-end menus, loading picture, battle screens, battle palettes

A companion of [game-sequence-spec.md](game-sequence-spec.md), written from the reverse-engineered
GOG programs on 2026-12-23 (behaviour in our own words; no original code).

Reference: GOG build. TACP = battle program (`TACP_GOG`), UFO2P = city program (`UFO2P_GOG`).
Screen coordinates are on the 640x480 screen; rectangles are given as (x1,y1)-(x2,y2), inclusive.

## Text drawing and string tables (both programs)

Both programs use the same text routine (TACP `0x32BA0`, UFO2P `0x27020`): string, colour, x, y,
and a font selector pushed on the stack. Font 0 = `UFODATA/SMALFONT` (14-pixel lines), 1 =
`UFODATA/SMALLSET` (12-pixel lines, no colour), 2 = `UFODATA/BIGFONT` (28-pixel lines). The colour
picks a shade set for fonts 0 and 2. Four one-shot settings change the layout of the next call and
are then reset: wrap at an absolute x (TACP `0xE60A8`, UFO2P `0xD4D12`), centre each line on an x
(`0xE60AA` / `0xD4D14`), centre the block vertically on a y (`0xE60AC` / `0xD4D16`), and a line
limit (default 100). Words break at spaces and hyphens. Every screen title in both programs is
BIGFONT, colour 0xE6, centred on x = 320 at y = 6.

TACP string lookup `0x5B360(group, item)`: group pointer table at `0x292D18`, then skips `item`
NUL-terminated strings (the same scheme as UFO2P `0x63800`). Groups used below: 24 battle messages,
35 options/save texts, 36 tooltips, 39 briefing texts, 40 briefing titles, 50 ordinals, 51 weekdays,
26 month names.

## 1. Battle briefings

### Where the texts are

In TACP.EXE itself, not in a data file. Group 39 holds 23 texts (items 0-22), group 40 the 23
matching titles. Both are indexed by the same **briefing index**. TACP_GOG.EXE file offsets (VA =
offset - 0x2DE323 + 0x290A7F):

| Index | Kind | Text start (file offset), length | Title (group 40) | Picture (table `0xB2040`) |
|---|---|---|---|---|
| 0 | Investigate a building in the human city (alien extermination) | `0x2DE323`, 597 | MISSION BRIEFING | `TACDATA/BRIEF.PCX` |
| 1 | Raid on an organisation's building | `0x2DE579`, 439 | MISSION BRIEFING | `BRIEF2.PCX` |
| 2 | Alien attack on an X-COM base, more than one base left | `0x2DE731`, 328 | BASE ATTACK | `BRIEF4.PCX` |
| 3 | Alien attack on the last X-COM base | `0x2DE87A`, 354 | BASE ATTACK | `BRIEF4.PCX` |
| 4 | Placeholder "NOT USED! - you should not see this message" | `0x2DE9DD`, 43 | MISSION BRIEFING | `BRIEF5.PCX` |
| 5 | Incubator Chamber (function 0) | `0x2DEA09`, 251 | MISSION BRIEFING | `ALIENM6.PCX` |
| 6 | Spawning Chamber (1) | `0x2DEB05`, 490 | MISSION BRIEFING | `ALIENM10.PCX` |
| 7 | Food Chamber (2) | `0x2DECF0`, 481 | MISSION BRIEFING | `ALIENM4.PCX` |
| 8 | Megapod Chamber (3) | `0x2DEED2`, 444 | MISSION BRIEFING | `ALIENM1.PCX` |
| 9 | Sleeping Chamber (4) | `0x2DF08F`, 472 | MISSION BRIEFING | `ALIENM9.PCX` |
| 10 | Organic Factory (5) | `0x2DF268`, 399 | MISSION BRIEFING | `ALIENM8.PCX` |
| 11 | Alien Farm (6) | `0x2DF3F8`, 528 | MISSION BRIEFING | `ALIENM3.PCX` |
| 12 | Control Chamber (7) | `0x2DF609`, 262 | MISSION BRIEFING | `ALIENM2.PCX` |
| 13 | Maintenance Factory (8) | `0x2DF710`, 357 | MISSION BRIEFING | `ALIENM7.PCX` |
| 14 | Dimension Gate Generator (9) | `0x2DF876`, 546 | MISSION BRIEFING | `ALIENM5.PCX` |
| 15-18 | Placeholders "NOT USED! ..." (43 each, `0x2DFA99`, `0x2DFAC5`, `0x2DFAF1`, `0x2DFB1D`) | | MISSION BRIEFING | `ALIENM1`, `ALIENM5`, `ALIENM1`, `ALIENM5` |
| 19 | Battle not set up by the city campaign (raiders vs defenders) | `0x2DFB49`, 271 | TACTICAL SCENARIO | `BRIEF2.PCX` |
| 20 | Crashed UFO (both cities) | `0x2DFC59`, 362 | MISSION BRIEFING | `BRIEF3.PCX` |
| 21 | Organisation raid on an X-COM base, more than one base left | `0x2DFDC4`, 332 | BASE ATTACK | `BRIEF4.PCX` |
| 22 | Organisation raid on the last X-COM base | `0x2DFF11`, 323 | BASE ATTACK | `BRIEF4.PCX` |

Group 40 titles start at file `0x2E0056`. The texts contain the original's typos ("destruction of  the", "exit the as soon as possible",
"disable the  building", "forever.Victory", "die  than"), which a faithful copy keeps. The 2/3
and 21/22 pairs differ only in "The Aliens" vs "Hostile troops" (2/21: lose the base if you
retreat; 3/22: "the fate of humanity"; 22 also drops "by eliminating all invading forces").

### How the kind reaches the battle program

The city program chooses the index and writes it into `scenario/scenario.dat` at **+0xB4** (UFO2P
`0x2440A0`, the block at `0x243FEC`; TACP reads the file to `0x1ED294`, so `0x1ED348`). TACP does
nothing else with it. The chooser is UFO2P `0xB5110`, called from the scenario set-up `0xB0B90`
(called from the battle set-up `0xACDC0`, from `0xACB00`) with the attacking organisation as its
argument:

1. If the scenario flag (+0x34, `0x244020`) is not 1 -> 19. The campaign set-up always writes 1,
   so 19 only appears for battles whose `scenario.dat` was written by something other than the
   city campaign.
2. In the alien dimension: UFO battle -> 20; otherwise, if the building's research topic
   (88 + function, "complete" byte at `0xDE2B8 + 10*(88+f)`) is not complete -> 4, else 5 + function.
   (A building can only be raided once that topic is complete, so 4 should never show.)
3. In the human city: UFO battle (city kind 1) -> 20; base defence (city kind 5): count the active
   bases (16 slots at `0xD9443`, stride 0x2BE); attacker is the Aliens (organisation 1) -> 3 when
   only one base is left, else 2; any other attacker -> 22 / 21; raid on a building (city kind 3)
   -> 1; any other building battle (kinds 0, 2, 4: investigations, "Commence Investigation") -> 0.

City battle kinds at the callers of `0xACB00`: 5 with attacker 1 from a UFO attacking a base
(`0x3B1A8`, `0x3B39A`); 5 with the organisation from the raid queue (`0x9A449`); 1 for a UFO
(`0x3B575`); 2 from the "Commence Investigation" dialog (`0x60B6F`); 0 in the alien dimension and
3 in the city from the building order at `0x718DA`; `0x7157E` passes a computed kind.

The scenario block also carries what the screen prints: date and time (+0x3C year, +0x40 month,
+0x44 weekday, +0x48 day, +0x4C hour, +0x50 minute) and, for a building with a base, the base's
name at +0xC0 (UFO2P copies it from the base record, `0xD9430 + 0x2BE*base`).

### The screen (TACP `0xB2B20`)

- Background: the picture for the index (table `0xB2040`, 23 entries). Its own palette is loaded
  for the screen and the previous palette restored afterwards. (If an entry were empty it would
  use `tacdata/brief.pcx` at battle start or `tacdata/debrief.pcx` from Review briefing; all 23
  are filled.)
- Title: group 40 item = index; BIGFONT, colour 0xE6, centred on x = 320, y = 6 (clip 0..640 x 6..30).
- Then, clipped to x 341..630, y 30..470:
  - Date line at (341, 59), SMALFONT colour 1: weekday (group 51), ", ", ordinal day (group 50,
    "1st".."31st"), month (group 26, " March, " with its spaces), year: e.g.
    "Tuesday, 7th March, 2084". Then 16 pixels further right on the same line the time "HH:MM",
    both with a leading zero below 10.
  - Base attacks (2, 3, 21, 22): the base name at (341, 83), wrapped at x = 591, then the text at
    (341, 115). All other kinds: the text at (341, 83).
  - Text: SMALFONT colour 1, wrapped at x = 591 (lines at most 250 pixels), 14-pixel lines.
- Status lines while the battle loads ("Loading", "Initializing", "Deploying Units"; group 35
  items 13-16): `0x39C40`, SMALFONT centred on x = 320 and on y = 461 (area y 440..482).

### When it is shown and the buttons

- Battle start (`0x102A0`, call at `0x105D8`): after the scenario files are read, unless the
  program runs in DEMO mode (`0x27A805`), the flag `0x27F69D` is set (meaning not traced), or is
  loading a saved battle (`0x27F69F` != -1; that path goes straight to `ENTTACT.PCX`). The
  briefing is drawn, the "Loading"/"Initializing" lines appear on it, then `0x10AF0` adds the
  buttons and waits:
  - Start real time game: (473,432)-(522,481), tooltip 36/62.
  - Start turn-based game: (561,432)-(610,481), tooltip 36/63.
  - Multiplayer game: (542,438)-(573,469), tooltip 36/64, only when `0x27F69E` is set.
  - Button pictures come from the battle icon set (`0xE6138` slots +0xA8/+0xB4 and +0xAC/+0xB8,
    normal/pressed). No hotkeys. If `0xE6D66` is set the choice is made at once (real time).
  Then fade out, `UFODATA/ENTTACT.PCX` with "Loading" and "Deploying Units", deployment, and the
  battle view.
- Review briefing (tooltip 36/85, handler `0xA7000`, from the battle screen): the same screen
  (index from the scenario), one OK button at (561,432)-(610,481) bound to ENTER; ESCAPE also closes.
  Read again on 2026-12-25: the button does nothing in a multiplayer battle (`0x1B7BAC`). In real
  time (`0x27A0EA` = 0) it first sets the game speed (`0xE6C24`) to 0, so the battle is paused
  while the screen shows and stays paused after it; in turn-based play the speed is left alone.
  The OK button's pictures are `TACBUT.PCK` images 44 and 47 (the icon set's offsets +0xB0 and
  +0xBC, `0xA709E`/`0xA70B0`; the set is `TACBUT.PCK`/`.TAB`, loaded at `0x148CB`/`0x148DA`).
  The screen is drawn with the scenario's date and time, those of the battle's start.

**Fixed (2026-12-25, branch `feat/e2e-misc`):** OpenApoc's "Review briefing" button had no
handler. It now opens the briefing again (`BattleBriefing(state)`): the battle's briefing,
chosen again from the battle (mission type, building and, for a base defence, the attacker:
the Aliens if they take part), the date and time the battle was set up
(`gameTimeBeforeBattle`), and one OK button (`TACBUT` 44/47 at the original's place), closed by
ENTER or ESCAPE. In real time the battle is paused first. OpenApoc has no multiplayer battle;
its hotseat battles show the review too.

**Fixed (3dd6ff41):** the extractor reads both groups from `TACP.EXE` (v1.0 offsets 0x2E0523 and
0x2E2256, identical to GOG's), `BattleBriefing` chooses the index as above and lays the screen out
as above. Battles not set up by the campaign (19) do not occur in OpenApoc: skirmishes use the
campaign's choice. Saves made before this change have no texts. Before: **OpenApoc**
(`battlebriefing.cpp`): same pictures for each kind (its ALIENMn mapping matches the
table above), placeholder texts, no base name, no "BASE ATTACK"/"TACTICAL SCENARIO" titles, no
last-base variants for organisation raids; its form puts the date at (343,61) and the text at
(343,85) with width 280 (the original wraps at 591, i.e. 250 wide). `seq_assets_inventory.tsv`
lists `ALIENM*.PCX` as unused because the briefing builds their names with a format string.

Side finding: in the alien dimension the scenario set-up also fills +0xB0 (`0xB50A0`,
reinforcement timer, `0x24409C`) = 36 x {f0: 20, f1: 18, f2: 35, f3: 10, f4: 40, f5: 20, f6: 12,
f7: 10, f8: 30, f9: 5}.

**Confidence/open:** high for the texts, the table and the chooser (read from code at both ends).
Settled 2026-12-24: `0x7157E` (in `0x71460`, the "Investigate building for Alien activity"
button, 38/117) passes kind 0: EDX is cleared at `0x7156B` and the call in between (`0x940E0`)
leaves it alone. The value worked out there is the owner's relation category before the battle,
used afterwards for the "No Hostile Forces Discovered" messages (37/332, 29/31-33). So an
investigation in the human city always gives briefing 0. TACP's flag `0x27F69D` is the command-line
switch `CONNECT` (set at `0x10432`), which skips the briefing, map preparation, the real-time /
turn-based choice and deployment; the launcher passes only `TACTICAL` and `SAVEGAME`, so it is
always 0 in the shipped game. Shade set 0xE6 is a BIGFONT colour, not a SMALFONT one (see 3). v1.0
not compared.

## 2. Loading picture CAR.PCX (UFO2P `0x12A90`)

`0x12A90` is the video/memory start-up step of the city program (called once from `0x10010`).
At its end it sets the whole palette to black, loads a 640x480 picture into the back buffer,
copies it to the screen and fades in (`0x88150`: ten steps 0, 10, .. 90 % with a 12 ms delay
each, then the full palette):

- `UFODATA/CAR.PCX` when the program was started to come back from a battle (launcher argument
  `TACTICAL`, `0xD4CBC` = 2) or to load a save (launcher codes 20-29, argument `SAVEGAME n`,
  flag `0xD4C81`, cleared here).
- `UFODATA/TITLES.PCX` on a plain start (before the main menu).

Nothing is drawn on it. There is no timed wait: the picture simply stays on screen while the rest
of the start-up runs (fonts, tables, then reading the city save and the battle results in
`0xB2A90`, or loading the save in `0xA49D0`) until the first city screen is drawn. If the
returning battle's scenario flag is 2 (not a campaign battle) the program goes to the main menu
instead of the after-battle step.

**Fixed (1ae60a0c):** loading a saved game shows CAR.PCX. OpenApoc does not show it on the way back
from a battle, where it loads nothing. Before: **OpenApoc** used its own loading screen; never
showed CAR.PCX. It did show TITLES.PCX behind its main menu.

**Confidence/open:** high. No message box appears over CAR.PCX (settled 2026-12-24): `0xB2A90`
loads the save, draws the city view (`0x4DFF0`) and the bottom border (`0x4A360`) and copies the
whole screen (`0x16864`) before any after-battle step. The only dialogs on that path come from
`0x91AF0` after a base defence with a loot vehicle ("No Alien Containment Facility", Destroy / Keep
on board; "Alien Containment space exceeded", Destroy / Alien Containment), and the defeat screen
after the last base is lost (`0xB3DE0` -> `0x60BD0`); all are drawn over the city view.

## 3. Main menu and difficulty menu

### Main menu (UFO2P `0xBA010`)

- Background `UFODATA/B-SETUP.PCX` (three empty grey bars are part of the picture), fade in.
- Labels, SMALFONT, colour 1, centred on x = 320: "Start Campaign Game" (41/1) at y = 178,
  "Load Saved Game" (41/2) at y = 216, "Quit" (41/4) at y = 254. Items 41/0 "X-COM III Setup
  screen" and 41/3 "Scenario Generator" are never drawn.
- Buttons (invisible hit areas over the bars):

| Rectangle | Hotkey | Action |
|---|---|---|
| (188,173)-(447,200) | ENTER | Start Campaign Game: difficulty screen, new game (`0xBA360`), "Welcome to X-COM Apocalypse" (24/25) in the message log, fade, centre on the first base (`0x61F50`) |
| (188,211)-(447,238) | L | Load Saved Game: load dialog `0xA31E0(1)`; loaded -> into the game; cancelled -> menu redrawn. **Only created when at least one `savegame/savegame.0n` or `savegame/tactgame.0n` exists** (`0xA3980`) |
| (188,249)-(447,276) | ESCAPE | Quit: exit code 0, back to DOS |

- Low disk space: once per run, before the first input, if free space is below 0x1E07800 bytes
  (31,488,000), a dialog: title "Warning" (41/5), text 41/6, buttons "CONTINUE" (41/7) and "QUIT"
  (41/8). CONTINUE redraws the menu; QUIT leaves the game.
- The v1.0 build (`0xB9178`) has the same three entries.

**Correction to game-sequence-spec.md section 2:** there is no Scenario Generator entry in the main
menu (v1.0 or GOG). And `0x61550` is not the scenario generator: it is the city **Options**
screen (title 44/33 "OPTIONS"), opened by the city's Options button (hotkey O, tooltip 38/49,
wrapper `0x61200`, created in `0x52150`). The group 41 scenario generator texts (items 10-50) are
not used by any code in the city program.

### Difficulty menu (UFO2P `0x62520`)

- Background `UFODATA/DIFFIC.PCX` (same art with five bars). The title 44/27 "SELECT DIFFICULTY"
  is not drawn.
- Labels SMALFONT, colour 0, centred on x = 320: Novice (44/28) y = 178, Easy (44/29) y = 216,
  Medium (44/30) y = 254, Hard (44/31) y = 292, Superhuman (44/32) y = 330.
- Buttons x 188..447, no hotkeys: (188,173)-(447,200) Novice, (188,211)-(447,238) Easy,
  (188,249)-(447,276) Medium, (188,287)-(447,314) Hard, (188,325)-(447,352) Superhuman. Each
  sets the difficulty (`0xE0C9C`) to 0..4; the screen ends on the first button press (there is
  no cancel button). Fade out, then the new game.

**Fixed (6cde8c07):** both menus use the original's pictures, bar positions, labels and the main
menu's Enter and L keys. OpenApoc's arenas and credits are smaller buttons below the bars; the Load
entry is always there. Before: **OpenApoc** drew both menus on TITLES.PCX with its own buttons. The
version line in the top left corner reads "OpenApoc" and the version, so the original's picture is
never shown without the name of the program using it (asked on upstream #1807, 2026-12-24).

**Confidence/open:** high (read from code and checked against the pictures; overlay renders were
made in the scratchpad, not kept). Font colours (settled 2026-12-24): SMALFONT (`0x27B60`) maps
pixel p of colour c to palette index `0xE69F0`[3c + p]; colours 0 and 1 both give the stroke
index 1, white ((252,252,252); (255,255,255) in the screen pictures), and the edge index 2
((136,136,128); (196,208,216) in PAL_02); TACP's table `0x284CA3` is the same for 0 and 1.
BIGFONT's index is pixel + colour - 1, so colour 0xE6 uses 230 and 239-243: in the screen
pictures (239,239,239), (96,103,104), (82,84,84), (66,66,66), (51,49,52), (33,33,33), dark grey
shaded titles on the light metal header.

## 4. Battle screens (TACP)

- `TACDATA/MENUOPT.PCX`: the battle **Options** screen (`0xAE470`; called from `0xAE0A8` and
  three places in `0xAEE40`..`0xAEF14` after sub-screens). Title 35/55 "OPTIONS". Left column of
  buttons x 18..277: Save Game (35/83) (18,48)-(277,75), Load Game (35/84) (18,76)-(277,103),
  Delete Old Saved Game (35/85) (18,112)-(277,139), Abandon and Restart Game (35/79)
  (18,167)-(277,194), Quit X-COM Apocalypse (35/86) (18,195)-(277,222); labels SMALFONT colour 1
  centred on x = 147 and on y = 61, 89, 125, 180, 208. Right column centred on x = 435: Message
  Toggles (35/64), then check boxes drawn by `0x393E0` for Auto-scroll (35/58), Tool tips
  (35/101), Auto-execute remaining orders (35/102) and further labels, as on the city's options
  screen. Not traced further.
- `TACDATA/MESSAGET.PCX`: the battle **Message history** screen (`0x35C40`; from the battle
  screen `0xA7440` and `0xBA320`). Title 36/31 upper-cased ("MESSAGE HISTORY"), BIGFONT colour
  0xE6. List area (26,72)-(541,447). Buttons: OK (602,443)-(640,480) key ENTER (also ESCAPE),
  scroll up (555,58)-(577,82) key UP, scroll down (555,441)-(577,463) key DOWN. Its redraw path
  asks for title 37/380, which does not exist in TACP's tables (an empty string; harmless leftover).
- `TACDATA/SAVEGAME.PCX`: the battle **save / load / delete** screen (`0x77CD0`, called by the
  three screens at `0x77CB0`, `0x77E07`, `0x78362`, `0x78478`). Title by mode `0x293024`: 0
  "SAVE GAME" (35/94), 1 "LOAD GAME" (35/95), 2 "DELETE OLD SAVED GAME" (35/96).
- `TACDATA/TACBORD4.DAT` (640x128 raw, 0x14000 bytes) is **not a real-time pause border**: it is
  the **message pause panel** (`0x37780`, from `0x375F3`). When a battle message whose toggle is
  set (per-type flags at `0x27EFE4`) fires in real time, outside multiplayer, the lower 128 rows of
  the screen (y 352..479) are replaced by TACBORD4, the message is drawn SMALFONT colour 0 centred
  on x = 320 and on y = 378 (wrap at x = 480), and "Always pause to display this message?" (24/32)
  at (137,437). Palette entries 252-255 are set from the table at `0x284D24` while it is up. The
  game waits for the player; afterwards the normal border comes back: `TACBORD2.DAT` if
  `0xE4D54` (psionic mode) is set, `TACBORD3.DAT` if `0xE9E40` != -1 (the priming panel below),
  else `TACBORD.DAT`; in turn-based play (`0x27A0EA`) the same three are `TACBORD6`, `TACBORD7`
  and `TACBORD5` (`0x3BC18`-`0x3BD13`).
- `UFODATA/ENTTACT.PCX` is the TACP loading picture after the briefing (and when a saved battle is
  loaded), with the "Loading"/"Deploying Units" status lines.

**Fixed (50994ab9, f33b662f):** in battle, OpenApoc's options, message history and save screens
show the three TACDATA pictures, and its pause notification uses TACBORD4 with the text positions
above (its buttons and check box keep OpenApoc's positions, which match the picture). Not done: the
"Loading"/"Deploying Units" lines on ENTTACT.PCX.

**Correction to game-sequence-spec.md section 11:** TACBORD4 is the message pause panel (with
the "Always pause" option), not a real-time pause border.

**Options and save screen layout** (settled 2026-12-24). The right column is not the city's:

- Single player: "Message Toggles" centred on x 435 at y 51; 17 check boxes at x 316, y 71 + 20i
  (values at `0x2A8150`[i]), labels group 38 items 0-16 ("Hostile unit spotted" ... "Unit freed
  from Psionic control") at x 342; "Options" (35/88) at y 411, Auto-scroll at (316,431), Tool tips
  at (316,451); past y 451 the column wraps to x + 119, so Action music is at (435,431).
- Multiplayer: no toggles; Options at y 51, then Auto-scroll 71, Tool tips 91, Auto-execute 111,
  Action music 131.
- Check box 18x16, `TACDATA/ICONS.PCK` 99 off, 98 on.
- Sound block, only with a sound card: Test Left / Test Right / Swap at (18,379), (18,407),
  (18,435) to x 277, 27 high; three volume rows at y 262, 290, 317, each with arrows at x 61-76 and
  221-236 (TACBUT 35/36, tooltips Softer / Louder), a 20-step slider with knob TACBUT 21 and a
  check box at x 240.
- OK (602,443)-(636,477), TACBUT 5, key Enter; the save screen has the same OK, 10 slot rows of
  32 pixels in (38,95)-(548,415), text at x 48 and x 293, no check boxes.

`0xE4D54` is psionic mode: set on entering psionics (`0xA9720`) and to the attack + 1 by the psi
buttons, cleared by "Exit Psionics" (`0xA8990`); TACBORD2 is the psionics panel (checked by
rendering it). **TACBORD3 / TACBORD7, the priming panel** (settled 2026-12-24). `0xE9E40` is the object
(`0xEA2BE`, 750 records of 48 bytes) of the explosive being primed, -1 for none. A click on an item
in hand that is an explosive (a weapon whose record has a payload: the three grenades, the
Proximity Mine, High Explosive, the Alien Gas, Psi- and Incendiary Grenades, Boomeroid, Vortex
Mine) starts a throw with the right button (`0x1B25C1`) and opens the panel with the left one
(`0x3CBBA`, `0x58D60`). The panel (`0x591F0`, drawn at x 264-376 by `0x58DD0`) has two sliders,
112 pixels wide at x 264:

- Delay, y 430: from 1 to 30 in real time, each step a quarter second (9 battle ticks; text
  "Delay = %i" with the whole seconds, then ".25", ".5" or ".75", then "s."); from 1 to 6 in
  turn-based play: 1 "Activates now.", 2 "Activates at end of turn.", then "Turns before
  activation: " and the value - 2 (35.11, 35.52-35.54). It keeps its last value.
- Range, y 460, only for a payload with a trigger type (`+0x22`: 1 the Proximity Mine, 2 the
  Boomeroid): from 1 to the payload's damage / falloff (8 for the mine, 7 for the Boomeroid),
  set to half that each time the panel opens; text "Range = %2.1fm." with the value x 1.5
  (35.12).

The tick (`0x59310`) primes it: in real time with a delay of 9 x the value ticks; in turn-based
play a value above 2 becomes (value - 2) x the number of sides in the battle + 1 part-turns. The
cross (`0x594D0`) cancels. Changing the selected unit cancels too (`0x40A46`).

**OpenApoc** (fixed 2026-12-24): it has the same panel (`battle_rt_tab3.form`,
`battle_tb_tab3.form`). Its real-time delay started at 0 ("Activates now.", which the original
offers only in turn-based play) and its text lacked the closing full stop; its range slider ran
from 0 to 6 for every explosive, kept its last value, and showed and primed (value + 1) x 1.5 m.
Now the real-time delay starts at 1 (OpenApoc's "now" in real time is kept as the option
`InstantPrimingRealTime`, off by default; with it on the slider still opens at a quarter
second, [openapoc-extras.md](openapoc-extras.md)), and the range runs from 1 to damage / falloff, opens halfway
and gives value x 1.5 m. Also fixed: a test meant to prime a range explosive with "now" was always
true, so a Proximity Mine set to activate at once in turn-based play was primed as a contact
explosive and went off where it landed. Not checked
in a running battle; the turn-based part-turn count was not compared.

**Confidence/open:** high for which screen uses which file, the titles, the layout above and the
priming panel. OpenApoc's battle options screen keeps its own layout.

### Alien Detector, Structure Probe, Vortex Analyzer (read 2026-12-25)

These three have no use in the battle program. Every place TACP reads an item's general type (the
general item table at `0x2B2E70`, 12 bytes an entry, the type in byte +0xA; entry 14 the Structure
Probe with type 2, 15 the Vortex Analyser with type 3, 22 the Alien Detector with type 7) tests
other values only:

- the hand-item click (`0x3CC24` and `0x3CE9A`): 6 opens the psi panel, 9 the teleport, 12 the
  medikit; anything else does nothing;
- the status line (`0xBC7D7`, `0xBC9DF`): 1, 9 and 12;
- the motion scanner (`0xA1081`, type 1), the multi-tracker (`0xA1561`, 4), the mind shield
  (`0x65BF2`, `0x65C61`, 5), the mind bender (`0x8887D`, 6), the teleporter (`0x93B1C`,
  `0x90B36`, `0x937F1`, 9), the disruptor shield (type 8, several places) and the cloaking
  field (`0x8E2EE`, 10);
- the AI's list of the general types a unit holds (`0x89839`, flags at `0x3057F4` + 4 x type) is
  read for types 1, 5, 6, 8, 9, 10 and 12 only.

So in battle they are carried, dropped, picked up and recovered like loot, and nothing else.
The city program's copy of the table (UFO2P `0x13A624`) is never read for the type byte either;
what the city does with these items (if anything) was not part of this check.

**OpenApoc** does the same (`BattleView` and `BattleUnit::useItem` list them as items that do
nothing), so nothing was changed.

## 5. Per-map battle palettes

- **TACP does not load `MAPS/xx/MAPUNITS/PALETTE.PAL` during play.** Its only reference to
  `mapunits/palette.pal` (`0xE01A0`) is in `0x11F40`, a developer routine with no callers that
  draws a map's tile sets on screen and writes them out as PCX screenshots (`0x310F0`) using that
  palette. The battle runs on `TACDATA/TACTICAL.PAL` (loaded in `0x14030`).
- The city program copies the map's `MAPUNITS` files (`*.DAT`, `*.PCK`, `*.TAB` and
  `PALETTE.PAL`) for the battle (`0xB23F0`, called from `0xB0F70`), so the file travels with the
  map but is not used.
- The files: 8-bit RGB (TACTICAL.PAL is 6-bit). In 47 of the 48 maps they equal TACTICAL.PAL
  except index 0 and 240-244. Index 0 is a per-map background colour
  (mostly (100,120,150) in the city, (63,138,96) in alien buildings, blue or green in UFOs);
  240-244 are saturated marker colours (typically green, blue, black, light grey, grey).
  `35TUBES` holds a different, all-green palette. These look like map editor colours. In
  TACTICAL.PAL, 0 is black and 240-244 are dark greys (20,21,21)..(4,4,4).
- Palette animation in battle: no code writes indices 240-244. Index 251 is cycled by `0x10E50`
  through 12 steps (6-bit RGB table at `0x27F6A4`: (0,30,40), (0,35,35), (0,40,30), (0,45,35),
  (0,50,30), (0,55,25), (0,50,30), (0,45,35), (0,40,30), (0,35,35), (0,30,40), (0,25,45)), one
  step per pass of the battle main loop (`0x10F40`, also `0xB9BA6`). Entries 252-255 are set by
  the message panel (section 4).

**Correction to game-sequence-spec.md section 11:** the per-map palettes are not a missing
feature; OpenApoc is right to use one battle palette. The colour cycling of index 251 may be worth
checking in OpenApoc.

**OpenApoc:** one battle palette, as the original. Index 251 (OpenApoc's "lift colour") pulses in
16 steps back and forth from (0,95,159) to (0,255,127); the original steps through the 12 colours
above once per main loop pass, at most 18.2 a second (the BIOS clock, music-spec.md 1). Left as it
is.

**Confidence/open:** high that play never loads the per-map palette (single reference, in a
routine nothing calls). Colour 251 (settled 2026-12-24, every compressed sprite file on the CD
decoded) is only in map tiles: in 45 of the 47 maps exactly the feature and wall parts flagged as
gravity lifts (+72 of the 86-byte `*MAP.DAT` records), a checkerboard stipple over the lift field,
and the lifts' icons in the map view; the exceptions are 48GATE's gate generators and 40SPAWN's
wall 6 (35TUBES' lifts and all ground lift parts do not use it). No unit or TACDATA sprite uses it
(about 14% of unit images are in other formats and were not decoded). OpenApoc's "lift colour" is
right.
