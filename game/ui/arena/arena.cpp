#include "game/ui/arena/arena.h"
#include "framework/data.h"
#include "framework/framework.h"
#include "game/state/battle/battle.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/scenery.h"
#include "game/state/city/vehicle.h"
#include "game/state/city/vequipment.h"
#include "game/state/gamestate.h"
#include "game/state/rules/aequipmenttype.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/rules/battle/battlemapparttype.h"
#include "game/state/rules/battle/battlemapsector.h"
#include "game/state/rules/city/scenerytiletype.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/rules/city/vequipmenttype.h"
#include "game/state/shared/aequipment.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/doodad.h"
#include "game/state/shared/organisation.h"
#include "game/state/tilemap/tile.h"
#include "game/state/tilemap/tilemap.h"
#include "game/state/tilemap/tileobject_doodad.h"
#include "game/ui/arena/vehiclearenaview.h"
#include "game/ui/general/loadingscreen.h"
#include "game/ui/general/messagebox.h"
#include "game/ui/tileview/battleview.h"
#include "library/json.h"
#include <algorithm>
#include <limits>
#include <set>

namespace OpenApoc
{

namespace
{

// The arena settings, read from the data directory (data/arena.json in a source checkout)
const UString CONFIG_PATH = "arena.json";

// Ground arena: a room of 24x24 tiles in the X-COM base tileset. The ground floor is level 0, a
// mezzanine along the north wall is level 1 and two galleries above it are level 2. The map is one
// tile larger than the room on the east and south sides, to hold those walls.
const UString GROUND_MAP_ID = "BATTLEMAP_ARENA";
const UString GROUND_TILESET = "37base";
const UString GROUND_TILES_SOURCE_MAP = "BATTLEMAP_37base";
constexpr int ROOM_SIZE = 24;
constexpr int ROOM_LEVELS = 3;
constexpr int MEZZANINE_DEPTH = 6;
constexpr int GALLERY_DEPTH = 3;
constexpr int GALLERY_WIDTH = 8;

// Vehicle arena: a 40x40 window of Mega-Primus holding ten intact low buildings, its roads and
// tubes. Buildings taller than MAX_LEVEL (three levels above the ground) or cut by the window
// edge are left out.
const UString VEHICLE_CITY_ID = "CITYMAP_ARENA";
const UString VEHICLE_CITY_SOURCE = "CITYMAP_HUMAN";
const Vec2<int> VEHICLE_CITY_ORIGIN = {40, 78};
constexpr int VEHICLE_CITY_SIZE = 40;
constexpr int VEHICLE_CITY_MAX_LEVEL = 4;

class ArenaResult
{
  public:
	UString error;
	sp<GameState> state;
	StateRef<Organisation> enemy;
	bool aiControlsPlayer = true;
};

const JsonValue *member(const JsonValue *value, const UString &key)
{
	return value && value->isObject() ? value->find(key) : nullptr;
}

bool readConfig(JsonValue &config, UString &error)
{
	auto file = fw().data->fs.open(CONFIG_PATH);
	if (!file)
	{
		error = format("Cannot open \"{0}\" in the data directory", CONFIG_PATH);
		return false;
	}
	auto size = file.size();
	auto data = file.readAll();
	UString text(data.get(), size);
	UString parseError;
	if (!JsonValue::parse(text, config, parseError))
	{
		error = format("{0}: {1}", CONFIG_PATH, parseError);
		return false;
	}
	if (!config.isObject())
	{
		error = format("{0}: the top level must be an object", CONFIG_PATH);
		return false;
	}
	return true;
}

bool readBool(const JsonValue *section, const UString &key, bool defaultValue)
{
	auto v = member(section, key);
	return v && v->isBool() ? v->boolean : defaultValue;
}

UString readString(const JsonValue *section, const UString &key, const UString &defaultValue)
{
	auto v = member(section, key);
	return v && v->isString() ? v->string : defaultValue;
}

// A new game, as the difficulty menu starts one; extraRules runs once the rules are loaded. Null
// when the game's rules did not load (no human city), with the reason in error.
sp<GameState> newGameState(const JsonValue &config, std::function<void(GameState &)> extraRules,
                           UString &error)
{
	auto difficulty = member(&config, "difficulty");
	auto state = mksp<GameState>();
	state->difficulty = difficulty && difficulty->isNumber() ? (int)difficulty->number : 2;
	state->difficulty = std::clamp(state->difficulty, 0, 4);
	state->loadMods();
	if (state->cities.find(VEHICLE_CITY_SOURCE) == state->cities.end())
	{
		error = "The game data did not load: check the mod path (Game.ModPath) and the log";
		return nullptr;
	}
	if (extraRules)
	{
		extraRules(*state);
	}
	state->startGame();
	state->initState();
	state->fillPlayerStartingProperty();
	state->fillOrgStartingProperty();
	return state;
}

bool readEnemy(GameState &state, const JsonValue *side, StateRef<Organisation> &enemy,
               UString &error)
{
	auto id = readString(side, "organisation", "ORG_ALIEN");
	if (state.organisations.find(id) == state.organisations.end() || id == state.getPlayer().id)
	{
		error = format("Unknown enemy organisation \"{0}\"", id);
		return false;
	}
	enemy = {&state, id};
	// Both sides must fight whoever the enemy is
	state.getPlayer()->current_relations[enemy] = -100.0f;
	enemy->current_relations[state.getPlayer()] = -100.0f;
	return true;
}

// ---------------------------------------------------------------------------------------------
// Ground arena

StateRef<BattleMap> buildGroundMap(GameState &state)
{
	auto tile = [&state](const UString &name)
	{
		return StateRef<BattleMapPartType>(&state,
		                                   format("BATTLEMAPPART_{0}_{1}", GROUND_TILESET, name));
	};
	const auto floor = tile("GD_111");
	const auto leftWall = tile("LW_39");
	const auto rightWall = tile("RW_38");
	// Two-step stairs climbing northwards (towards -y): the low step is south of the high one
	const auto stairLow = tile("FT_39");
	const auto stairHigh = tile("FT_40");
	const auto pillar = tile("FT_1");
	const std::vector<StateRef<BattleMapPartType>> cover = {tile("FT_152"), tile("FT_153"),
	                                                        tile("FT_154"), tile("FT_155")};

	auto source = state.battle_maps[GROUND_TILES_SOURCE_MAP];
	auto map = mksp<BattleMap>();
	map->id = GROUND_MAP_ID;
	map->chunk_size = {ROOM_SIZE + 1, ROOM_SIZE + 1, ROOM_LEVELS + 1};
	map->max_battle_size = {1, 1, 1};
	// One chunk whatever the number of units
	map->sizes_by_unit_count = {{1, 1, 1}, {1, 1, 1}, {1, 1, 1}};
	for (auto direction :
	     {MapDirection::North, MapDirection::East, MapDirection::South, MapDirection::West})
	{
		map->allow_entrance[direction] = direction == MapDirection::West;
		// Ground parts only get their type where exits are allowed; with no exit tiles listed
		// (exitsX, exitsY) there are no exits anyway
		map->allow_exit[direction] = true;
	}
	map->entrance_level_min = 0;
	map->entrance_level_max = 1;
	map->exit_level_min = 0;
	map->exit_level_max = ROOM_LEVELS + 1;
	map->tilesets = {GROUND_TILESET};
	map->destroyed_ground_tile = source->destroyed_ground_tile;
	map->rubble_left_wall = source->rubble_left_wall;
	map->rubble_right_wall = source->rubble_right_wall;
	map->rubble_feature = source->rubble_feature;
	map->exit_grounds = source->exit_grounds;

	auto sector = mksp<BattleMapSector>();
	sector->size = {1, 1, 1};
	sector->occurrence_min = 1;
	sector->occurrence_max = 1;
	sector->sectorTilesName = "arena";
	sector->tiles.reset(new BattleMapSectorTiles());
	auto &tiles = *sector->tiles;

	// Ground floor, outer walls on every level
	for (int x = 0; x < ROOM_SIZE; x++)
	{
		for (int y = 0; y < ROOM_SIZE; y++)
		{
			tiles.initial_grounds[{x, y, 0}] = floor;
		}
	}
	for (int z = 0; z < ROOM_LEVELS; z++)
	{
		for (int i = 0; i < ROOM_SIZE; i++)
		{
			tiles.initial_left_walls[{0, i, z}] = leftWall;
			tiles.initial_left_walls[{ROOM_SIZE, i, z}] = leftWall;
			tiles.initial_right_walls[{i, 0, z}] = rightWall;
			tiles.initial_right_walls[{i, ROOM_SIZE, z}] = rightWall;
		}
	}
	// Level 1: the mezzanine, held up by the north wall and a row of pillars
	for (int x = 0; x < ROOM_SIZE; x++)
	{
		for (int y = 0; y < MEZZANINE_DEPTH; y++)
		{
			tiles.initial_grounds[{x, y, 1}] = floor;
		}
	}
	for (int x : {2, 11, 12, 21})
	{
		tiles.initial_features[{x, MEZZANINE_DEPTH - 1, 0}] = pillar;
	}
	// Level 2: a gallery in each north corner
	for (int x = 0; x < GALLERY_WIDTH; x++)
	{
		for (int y = 0; y < GALLERY_DEPTH; y++)
		{
			tiles.initial_grounds[{x, y, 2}] = floor;
			tiles.initial_grounds[{ROOM_SIZE - 1 - x, y, 2}] = floor;
		}
	}
	// Stairs, two tiles wide, ending under the edge of the floor above
	auto stairs = [&tiles, &stairLow, &stairHigh](int x, int topY, int z)
	{
		for (int i = 0; i < 2; i++)
		{
			tiles.initial_features[{x + i, topY, z}] = stairHigh;
			tiles.initial_features[{x + i, topY + 1, z}] = stairLow;
		}
	};
	stairs(6, MEZZANINE_DEPTH, 0);
	stairs(ROOM_SIZE - 8, MEZZANINE_DEPTH, 0);
	stairs(3, GALLERY_DEPTH, 1);
	stairs(ROOM_SIZE - 5, GALLERY_DEPTH, 1);
	// Low cover, east and west alike
	const std::vector<Vec3<int>> coverSpots = {
	    {8, 11, 0}, {8, 20, 0}, {5, 15, 0}, {11, 15, 0}, {10, 2, 1}};
	int coverIndex = 0;
	for (auto &spot : coverSpots)
	{
		tiles.initial_features[spot] = cover[coverIndex++ % cover.size()];
		tiles.initial_features[{ROOM_SIZE - 1 - spot.x, spot.y, spot.z}] =
		    cover[coverIndex++ % cover.size()];
	}

	// Line of sight blocks cover the whole room; the soldiers start on the west side, the enemy
	// on the east side
	auto block = [&tiles](Vec3<int> start, Vec3<int> end)
	{
		auto lb = mksp<BattleMapSector::LineOfSightBlock>();
		lb->start = start;
		lb->end = end;
		lb->ai_patrol_priority = 1;
		lb->ai_target_priority = 1;
		tiles.losBlocks.push_back(lb);
		return lb;
	};
	auto playerSpawn = block({0, MEZZANINE_DEPTH + 3, 0}, {5, ROOM_SIZE, 1});
	playerSpawn->spawn_type = SpawnType::Player;
	playerSpawn->spawn_priority = 1;
	playerSpawn->spawn_large_units = true;
	playerSpawn->spawn_walking_units = true;
	auto enemySpawn = block({ROOM_SIZE - 5, MEZZANINE_DEPTH + 3, 0}, {ROOM_SIZE, ROOM_SIZE, 1});
	enemySpawn->spawn_type = SpawnType::Enemy;
	enemySpawn->spawn_priority = 1;
	enemySpawn->spawn_large_units = true;
	enemySpawn->spawn_walking_units = true;
	block({5, MEZZANINE_DEPTH + 3, 0}, {ROOM_SIZE - 5, ROOM_SIZE, 1});
	block({0, 0, 0}, {ROOM_SIZE, MEZZANINE_DEPTH + 3, 1});
	block({0, 0, 1}, {ROOM_SIZE, ROOM_SIZE, 2});
	block({0, 0, 2}, {ROOM_SIZE, ROOM_SIZE, ROOM_LEVELS + 1});

	map->sectors["BATTLEMAPSECTOR_ARENA"] = sector;
	state.battle_maps[GROUND_MAP_ID] = map;
	return {&state, GROUND_MAP_ID};
}

bool equipAgent(GameState &state, Agent &agent, const JsonValue &list, UString &error)
{
	if (!list.isArray())
	{
		error = format("\"equipment\" of {0} must be a list", agent.type.id);
		return false;
	}
	if (!agent.type->inventory)
	{
		if (!list.array.empty())
		{
			error = format("{0} carries no items: its built-in weapons are fixed, so leave out its "
			               "\"equipment\"",
			               agent.type.id);
			return false;
		}
		return true;
	}
	while (!agent.equipment.empty())
	{
		agent.removeEquipment(state, agent.equipment.front());
	}
	for (auto &item : list.array)
	{
		if (!item.isString() ||
		    state.agent_equipment.find(item.string) == state.agent_equipment.end())
		{
			error = format("Unknown equipment \"{0}\" for {1}", item.isString() ? item.string : "?",
			               agent.type.id);
			return false;
		}
		if (!agent.addEquipmentByType(state, {&state, item.string}, true))
		{
			error = format("No room for {0} on {1}", item.string, agent.type.id);
			return false;
		}
	}
	agent.updateSpeed();
	agent.modified_stats.restoreTU();
	return true;
}

bool addAgents(GameState &state, const JsonValue *side, const UString &sideName,
               StateRef<Organisation> org, std::list<StateRef<Agent>> &agents, UString &error)
{
	auto units = member(side, "units");
	if (!units || !units->isArray() || units->array.empty())
	{
		error = format("ground.{0}.units must be a list of at least one unit", sideName);
		return false;
	}
	if ((int)units->array.size() > MAX_UNITS_PER_SIDE)
	{
		error = format("ground.{0}.units has more than {1} units", sideName, MAX_UNITS_PER_SIDE);
		return false;
	}
	for (auto &unit : units->array)
	{
		auto type = readString(&unit, "type", "");
		if (state.agent_types.find(type) == state.agent_types.end())
		{
			error = format("Unknown unit type \"{0}\" in ground.{1}.units", type, sideName);
			return false;
		}
		auto agent = state.agent_generator.createAgent(state, org, {&state, type});
		if (org != state.getPlayer())
		{
			agent->applyDifficultyScaling(state);
		}
		auto equipment = member(&unit, "equipment");
		if (equipment && !equipAgent(state, *agent, *equipment, error))
		{
			return false;
		}
		agents.push_back(agent);
	}
	return true;
}

void buildGroundArena(const JsonValue &config, ArenaResult &result)
{
	auto ground = member(&config, "ground");
	if (!ground || !ground->isObject())
	{
		result.error = format("{0} has no \"ground\" section", CONFIG_PATH);
		return;
	}
	auto &error = result.error;
	auto state = newGameState(config, nullptr, error);
	if (!state)
	{
		return;
	}

	StateRef<Organisation> enemy;
	auto enemySide = member(ground, "enemy");
	if (!readEnemy(*state, enemySide, enemy, error))
	{
		return;
	}
	std::list<StateRef<Agent>> agents;
	if (!addAgents(*state, member(ground, "player"), "player", state->getPlayer(), agents, error) ||
	    !addAgents(*state, enemySide, "enemy", enemy, agents, error))
	{
		return;
	}

	Battle::beginArenaBattle(*state, buildGroundMap(*state), enemy, agents);
	if (!state->current_battle)
	{
		error = "The arena battle could not be created (see the log)";
		return;
	}
	state->current_battle->setMode(readBool(ground, "turn_based", false) ? Battle::Mode::TurnBased
	                                                                     : Battle::Mode::RealTime);
	state->current_battle->aiControlsPlayer = readBool(ground, "ai_controls_player", true);
	Battle::enterBattle(*state);
	// The whole room is known from the start, its outer walls included, and in view
	auto &battle = *state->current_battle;
	battle.battleViewScreenCenter = {ROOM_SIZE / 2, ROOM_SIZE / 2 + 2, 0};
	battle.battleViewZLevel = ROOM_LEVELS + 1;
	for (int x = 0; x < battle.size.x; x++)
	{
		for (int y = 0; y < battle.size.y; y++)
		{
			for (int z = 0; z < battle.size.z; z++)
			{
				battle.setVisible(state->getPlayer(), x, y, z);
			}
		}
	}

	result.state = state;
	result.enemy = enemy;
	result.aiControlsPlayer = state->current_battle->aiControlsPlayer;
}

// ---------------------------------------------------------------------------------------------
// Vehicle arena

void addVehicleArenaCity(GameState &state)
{
	auto source = state.cities[VEHICLE_CITY_SOURCE];
	const Rect<int> window = {
	    VEHICLE_CITY_ORIGIN, VEHICLE_CITY_ORIGIN + Vec2<int>{VEHICLE_CITY_SIZE, VEHICLE_CITY_SIZE}};

	// Buildings to leave out: too tall, or not wholly inside the window
	std::vector<Rect<int>> excluded;
	for (auto &b : source->buildings)
	{
		if (!b->bounds.intersects(window))
		{
			continue;
		}
		bool keep = window.within(b->bounds);
		for (auto &t : source->initial_tiles)
		{
			if (!keep)
			{
				break;
			}
			if (t.first.z > VEHICLE_CITY_MAX_LEVEL &&
			    t.second->tile_type == SceneryTileType::TileType::General &&
			    b->bounds.within(Vec2<int>{t.first.x, t.first.y}))
			{
				keep = false;
			}
		}
		if (!keep)
		{
			excluded.push_back(b->bounds);
		}
	}

	auto city = mksp<City>();
	city->id = VEHICLE_CITY_ID;
	city->size = {VEHICLE_CITY_SIZE, VEHICLE_CITY_SIZE, source->size.z};
	city->civilianSalary = source->civilianSalary;
	for (auto &t : source->initial_tiles)
	{
		const Vec2<int> pos2d = {t.first.x, t.first.y};
		if (!window.within(pos2d))
		{
			continue;
		}
		// The ground stays; structures above it only where they are kept
		if (t.first.z > 1 && t.second->tile_type == SceneryTileType::TileType::General)
		{
			if (t.first.z > VEHICLE_CITY_MAX_LEVEL)
			{
				continue;
			}
			bool inExcluded = false;
			for (auto &r : excluded)
			{
				inExcluded = inExcluded || r.within(pos2d);
			}
			if (inExcluded)
			{
				continue;
			}
		}
		auto pos = t.first - Vec3<int>{VEHICLE_CITY_ORIGIN.x, VEHICLE_CITY_ORIGIN.y, 0};
		city->initial_tiles[pos] = t.second;
	}
	state.cities[VEHICLE_CITY_ID] = city;
}

// The road tile nearest to a spot, not yet taken
bool findRoad(City &city, Vec2<int> spot, std::set<Vec3<int>> &taken, Vec3<int> &road)
{
	bool found = false;
	int bestDistance = std::numeric_limits<int>::max();
	for (auto &s : city.scenery)
	{
		if (!s->isAlive() || s->type->tile_type != SceneryTileType::TileType::Road ||
		    taken.count(s->initialPosition))
		{
			continue;
		}
		auto d = s->initialPosition.x - spot.x;
		auto e = s->initialPosition.y - spot.y;
		if (d * d + e * e < bestDistance)
		{
			bestDistance = d * d + e * e;
			road = s->initialPosition;
			found = true;
		}
	}
	if (found)
	{
		taken.insert(road);
	}
	return found;
}

bool readAltitude(const JsonValue &vehicle, Vehicle::Altitude &altitude, UString &error)
{
	auto name = readString(&vehicle, "altitude", "standard");
	if (name == "low")
		altitude = Vehicle::Altitude::Low;
	else if (name == "standard")
		altitude = Vehicle::Altitude::Standard;
	else if (name == "high")
		altitude = Vehicle::Altitude::High;
	else if (name == "highest")
		altitude = Vehicle::Altitude::Highest;
	else
	{
		error = format("Unknown altitude \"{0}\" (low, standard, high or highest)", name);
		return false;
	}
	return true;
}

bool readAttackMode(const JsonValue &vehicle, Vehicle::AttackMode &mode, UString &error)
{
	auto name = readString(&vehicle, "attack_mode", "aggressive");
	if (name == "aggressive")
		mode = Vehicle::AttackMode::Aggressive;
	else if (name == "standard")
		mode = Vehicle::AttackMode::Standard;
	else if (name == "defensive")
		mode = Vehicle::AttackMode::Defensive;
	else if (name == "evasive")
		mode = Vehicle::AttackMode::Evasive;
	else
	{
		error = format("Unknown attack mode \"{0}\" (aggressive, standard, defensive or evasive)",
		               name);
		return false;
	}
	return true;
}

bool addVehicles(GameState &state, City &city, const JsonValue *side, const UString &sideName,
                 StateRef<Organisation> org, bool west, std::set<Vec3<int>> &takenRoads,
                 UString &error)
{
	auto vehicles = member(side, "vehicles");
	if (!vehicles || !vehicles->isArray() || vehicles->array.empty())
	{
		error = format("vehicle.{0}.vehicles must be a list of at least one vehicle", sideName);
		return false;
	}
	const int count = (int)vehicles->array.size();
	for (int i = 0; i < count; i++)
	{
		auto &entry = vehicles->array[i];
		auto typeId = readString(&entry, "type", "");
		if (state.vehicle_types.find(typeId) == state.vehicle_types.end())
		{
			error =
			    format("Unknown vehicle type \"{0}\" in vehicle.{1}.vehicles", typeId, sideName);
			return false;
		}
		StateRef<VehicleType> type = {&state, typeId};
		auto v = city.createVehicle(state, type, org);
		auto equipment = member(&entry, "equipment");
		if (!equipment)
		{
			v->equipDefaultEquipment(state);
		}
		else
		{
			if (!equipment->isArray())
			{
				error = format("\"equipment\" of {0} must be a list", typeId);
				return false;
			}
			for (auto &item : equipment->array)
			{
				if (!item.isString() ||
				    state.vehicle_equipment.find(item.string) == state.vehicle_equipment.end())
				{
					error = format("Unknown equipment \"{0}\" for {1}",
					               item.isString() ? item.string : "?", typeId);
					return false;
				}
				auto e = v->addEquipment(state, StateRef<VEquipmentType>{&state, item.string});
				if (!e)
				{
					error = format("No room for {0} on {1}", item.string, typeId);
					return false;
				}
				e->ammo = e->type->max_ammo;
			}
			v->shield = v->getMaxShield();
			v->health = v->getMaxHealth();
		}
		if (!v->hasEngine())
		{
			error = format("{0} has no engine, so it cannot move or be given orders", typeId);
			return false;
		}
		Vehicle::AttackMode mode;
		if (!readAltitude(entry, v->altitude, error) || !readAttackMode(entry, mode, error))
		{
			return false;
		}
		v->setAttackMode(state, mode);
		// Any of the original's behaviour profiles, in place of the attack mode
		auto profile = member(&entry, "ai_profile");
		if (profile)
		{
			const int count = static_cast<int>(state.vehicle_ai_profiles.size());
			if (!profile->isNumber() || profile->number < 0 || profile->number >= count)
			{
				error = format("\"ai_profile\" of {0} must be a number from 0 to {1}", typeId,
				               count - 1);
				return false;
			}
			v->setAIProfile(state, static_cast<int>(profile->number));
		}

		// Spread along the west or east edge
		const int spacing = VEHICLE_CITY_SIZE / (count + 1);
		const Vec2<int> spot = {west ? 3 : VEHICLE_CITY_SIZE - 4, spacing * (i + 1)};
		Vec3<float> position;
		if (type->isGround())
		{
			Vec3<int> road;
			if (!findRoad(city, spot, takenRoads, road))
			{
				error = format("No free road for {0}", typeId);
				return false;
			}
			position = city.map->getTile(road)->getRestingPosition();
		}
		else
		{
			int z = (int)v->altitude;
			while (z < city.size.z - 1 && city.map->getTile(spot.x, spot.y, z)->presentScenery)
			{
				z++;
			}
			position = {spot.x + 0.5f, spot.y + 0.5f, z + 0.5f};
		}
		v->leaveBuilding(state, position);
	}
	return true;
}

void buildVehicleArena(const JsonValue &config, ArenaResult &result)
{
	auto section = member(&config, "vehicle");
	if (!section || !section->isObject())
	{
		result.error = format("{0} has no \"vehicle\" section", CONFIG_PATH);
		return;
	}
	auto &error = result.error;
	auto state = newGameState(config, addVehicleArenaCity, error);
	if (!state)
	{
		return;
	}
	auto city = state->cities[VEHICLE_CITY_ID];

	// No dimension gates in the arena, and no invasion of the real city meanwhile
	for (auto &p : city->portals)
	{
		p->tileObject->removeFromMap();
		p->tileObject = nullptr;
	}
	city->portals.clear();
	state->nextInvasion = std::numeric_limits<uint64_t>::max();
	state->newGame = false;
	state->setCurrentCity({state.get(), VEHICLE_CITY_ID});
	city->cityViewScreenCenter = {VEHICLE_CITY_SIZE / 2, VEHICLE_CITY_SIZE / 2, 2};

	StateRef<Organisation> enemy;
	auto enemySide = member(section, "enemy");
	if (!readEnemy(*state, enemySide, enemy, error))
	{
		return;
	}
	std::set<Vec3<int>> takenRoads;
	if (!addVehicles(*state, *city, member(section, "player"), "player", state->getPlayer(), true,
	                 takenRoads, error) ||
	    !addVehicles(*state, *city, enemySide, "enemy", enemy, false, takenRoads, error))
	{
		return;
	}

	result.state = state;
	result.enemy = enemy;
	result.aiControlsPlayer = readBool(section, "ai_controls_player", true);
}

} // namespace

sp<Stage> createArena(ArenaType type)
{
	auto result = mksp<ArenaResult>();
	auto task = fw().threadPoolEnqueue(
	    [type, result]() -> void
	    {
		    JsonValue config;
		    if (!readConfig(config, result->error))
		    {
			    return;
		    }
		    if (type == ArenaType::Ground)
		    {
			    buildGroundArena(config, *result);
		    }
		    else
		    {
			    buildVehicleArena(config, *result);
		    }
	    });
	return mksp<LoadingScreen>(
	    nullptr, task,
	    [type, result]() -> sp<Stage>
	    {
		    if (!result->error.empty())
		    {
			    LogWarning("Arena: {0}", result->error);
			    return mksp<MessageBox>("Arena", result->error, MessageBox::ButtonOptions::Ok);
		    }
		    if (type == ArenaType::Ground)
		    {
			    return mksp<BattleView>(result->state);
		    }
		    return mksp<VehicleArenaView>(result->state, result->enemy, result->aiControlsPlayer);
	    });
}

} // namespace OpenApoc
