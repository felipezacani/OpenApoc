# Test arenas

Two test arenas start a fight straight away, for checking how a unit, weapon, vehicle or piece of
equipment behaves in combat. Each arena builds a fresh game (the difficulty from the file),
fights, and goes back to the main menu. Nothing is saved, scored or learned.

Starting one:

- **Debug Menu**: press **D** on the main menu (debug builds also show a "Debug Menu" button),
  then **Ground Combat Arena** or **Vehicle Combat Arena**.
- **Command line**: `--Game.Arena=ground` or `--Game.Arena=vehicle` starts the arena as soon as
  the main menu first appears (add `--Game.SkipIntro=1` to skip the intro video). The option is
  not written to the settings file, so it applies to that run only. Any other value logs a
  warning and stays on the main menu.

- **Ground Combat Arena**: two squads in a closed room of 24 x 24 tiles with three floor levels
  (`37base` tiles, the alien building set): the ground floor with low cover and pillars, a
  mezzanine 6 tiles deep along the north wall (level 1), and two galleries 3 tiles deep on the
  north-west and north-east corners (level 2). Two staircases go up to the mezzanine and one to
  each gallery. The player side starts on the west side of the ground floor, the enemy on the east
  side. The whole room is revealed and the battle runs at normal speed from the start; messages
  go to the ticker only and do not pause the game. It ends with OpenApoc's usual "you win / you
  lose" box; OK goes to the main menu, as does "abort mission" in the options.
- **Vehicle Combat Arena**: two groups of vehicles in a 40 x 40 tile city, a copy of a corner of
  Mega-Primus (tiles x 40..79, y 78..117) with roads, tubes and the low buildings, without
  anything above level 4 or cut by the window's edge. The player side starts on the west edge, the
  enemy on the east edge. Every vehicle keeps attacking the nearest vehicle of the other side.
  When one side has nothing left flying or driving, a box says who won; OK goes to the main menu.

Neither arena ever pauses for a game event: messages go to the news ticker only, whatever the
notification settings say, and the city's reports, research and other screens never open.

The **Sound: On / Off** button in the main menu's bottom-right corner mutes all sound (music and
effects) without touching the volume levels. The choice is saved in the config file as
`Framework.Audio.Mute`, so it stays until switched back; `--Framework.Audio.Mute=1` on the command
line mutes one run only. While muted, the in-game options' global volume slider stays silent.

The code is in `game/ui/arena/` (`arena.cpp` builds both, `vehiclearenaview.cpp` runs the vehicle
fight) and `Battle::beginArenaBattle`. The file is read with the small JSON reader in
`library/json.cpp`.

## The file: `data/arena.json`

Read every time an arena starts, so it can be edited while the game runs. A mistake (unknown id,
item that does not fit, bad JSON with its line number) is shown in a message box instead of
starting the arena.

```json
{
  "difficulty": 2,
  "ground": {
    "turn_based": false,
    "ai_controls_player": true,
    "player": { "units": [ { "type": "AGENTTYPE_X-COM_AGENT_HUMAN",
                             "equipment": [ "AEQUIPMENTTYPE_MEGAPOL_HELMET", "..." ] } ] },
    "enemy": { "organisation": "ORG_ALIEN",
               "units": [ { "type": "AGENTTYPE_ANTHROPOD",
                            "equipment": [ "AEQUIPMENTTYPE_TOXIGUN", "..." ] },
                          { "type": "AGENTTYPE_SPITTER" } ] }
  },
  "vehicle": {
    "ai_controls_player": true,
    "player": { "vehicles": [ { "type": "VEHICLETYPE_HAWK_AIR_WARRIOR",
                                "altitude": "standard", "attack_mode": "aggressive",
                                "equipment": [ "VEQUIPMENTTYPE_SD_ELITE", "..." ] } ] },
    "enemy": { "organisation": "ORG_ALIEN",
               "vehicles": [ { "type": "VEHICLETYPE_ALIEN_PROBE", "altitude": "high" } ] }
  }
}
```

| Key | Meaning | Default |
|---|---|---|
| `difficulty` | 0 (easiest) .. 4 (hardest), as for a new game; enemy ground units get the difficulty's stat scaling | 2 |
| `ground.turn_based` | turn-based instead of real time | false |
| `ground.ai_controls_player` | the battle AI also plays the player's units; false to play them yourself | true |
| `*.enemy.organisation` | the enemy side's organisation id; it and the player are set hostile to each other | `ORG_ALIEN` |
| `ground.*.units` | 1 to 36 units per side; `type` is an agent type id (`AGENTTYPE_...`) | |
| unit `equipment` | agent equipment ids (`AEQUIPMENTTYPE_...`), put where they fit in list order (armour to its body part, a clip loaded into a carried gun that takes it when there is one, the rest in the first place it fits); replaces the type's generated equipment. Left out: the equipment the game would give it. Types without an inventory (spitters, multiworms, poppers...) have fixed built-in weapons and must not list any | generated |
| `vehicle.ai_controls_player` | the player's vehicles get attack orders too; false to command them yourself | true |
| `vehicle.*.vehicles` | vehicles per side; `type` is a vehicle type id (`VEHICLETYPE_...`) | |
| vehicle `equipment` | vehicle equipment ids (`VEQUIPMENTTYPE_...`); replaces the type's default list. It must include an engine for types that have an engine slot | type's default |
| vehicle `altitude` | `low`, `standard`, `high` or `highest` (flying vehicles) | `standard` |
| vehicle `attack_mode` | `aggressive`, `standard`, `defensive` or `evasive` | `aggressive` |
| vehicle `ai_profile` | one of the original's 15 behaviour profiles, 0-14 ([vehicle-ai-spec.md](vehicle-ai-spec.md) section 1), in place of `attack_mode`: 0-3 are the attack modes, 5 / 7 / 8 / 10 / 11 the UFO waves, 6 organisation fighters | from `attack_mode` |

Ids are those of the game data: `data/` after extraction holds `gamestate` with
`agent_types.xml`, `agent_equipment.xml`, `vehicle_types.xml` and `vehicle_equipment.xml`
(inside the base game state archive). The equipment a gun takes is in each clip's `weapon_types`
in `agent_equipment.xml`.

Ground vehicles are put on the nearest free road tile to their start spot; flying vehicles start at
their altitude above it.

## OpenApoc details found while building it

- `BattleMap::fillMap` sets a tile's ground type only when the tile "can exit" (the map's exit
  levels and edges), so a hand-built map must allow exits on every level and edge it uses, or its
  floor tiles are not seen as ground. The arena sets `allow_exit` everywhere and the exit level
  range to the whole height.
- `Battle::initialUnitSpawnOriginal` deploys walking units only on blocks with
  `spawn_walking_units`; otherwise walkers come only as squadmates of a flying leader. The arena's
  spawn blocks set it, so a side of brainsuckers or of walking aliens alone is deployed.
- `Battle::finishBattle` assumes a mission building (`getPlayerVehicles` reads
  `mission_location_building`), and `Battle::exitBattle` for skirmishes assumes the
  `BASE_SKIRMISH` base. Neither exists in the arena, so arena battles skip both, and
  `GameState`'s destructor drops an arena battle instead of finishing it.
- `CityView` always starts paused (`DEBUG_START_PAUSE` is defined in `cityview.cpp`); the
  vehicle arena view sets normal speed itself, and sets `CityView::arena`, which makes
  `handleGameStateEvent` stop after the ticker. Arena battles skip notification screens through
  `Battle::arena`.
- The battle AIs (`BattleAIOriginal`, `AIBlockTactical`, `UnitAIDefault`) skip the player's
  organisation; `Battle::aiControlsPlayer` (not saved) lifts that for arena battles.

## Not checked yet

- Turn-based ground arena (`"turn_based": true`) and `ai_controls_player: false` in either arena
  were not run.
- Large (2 x 2) aliens: the enemy spawn block allows them, but none was placed in a test run.
