// The original's alien dimension maps: the alien buildings take a shared filler map's sectors and
// are built at 3x3 (doc/battle-maps-spec.md section 4), and a 2x2 room closes the map edges it
// touches (section 6)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/rules/battle/battlemapsector.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
#include <iostream>

using namespace OpenApoc;

namespace
{

bool failed = false;

void check(bool condition, const UString &what)
{
	if (!condition)
	{
		LogError("FAILED: {0}", what);
		failed = true;
	}
}

sp<GameState> loadState(const UString &commonName, const UString &gamestateName)
{
	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		exit(EXIT_FAILURE);
	}
	state->startGame();
	state->initState();
	state->fillPlayerStartingProperty();
	return state;
}

// The filler sectors a map holds, by the filler map's number
std::map<UString, int> fillerSectors(const BattleMap &map)
{
	std::map<UString, int> count;
	for (auto &s : map.sectors)
	{
		if (s.first.substr(0, 6) == "SEC59_" || s.first.substr(0, 6) == "SEC60_")
		{
			count[s.first.substr(3, 2)]++;
		}
	}
	return count;
}

void checkSectors(GameState &state)
{
	const std::map<UString, UString> fillers = {
	    {"BATTLEMAP_39incub", "60"},  {"BATTLEMAP_43sleep", "60"}, {"BATTLEMAP_44organ", "60"},
	    {"BATTLEMAP_47maint", "60"},  {"BATTLEMAP_40spawn", "59"}, {"BATTLEMAP_41food", "59"},
	    {"BATTLEMAP_42megapd", "59"}, {"BATTLEMAP_45farm", "59"},  {"BATTLEMAP_46contrl", "59"}};
	for (auto &[mapId, filler] : fillers)
	{
		auto map = state.battle_maps[mapId];
		auto count = fillerSectors(*map);
		const int expected = filler == "60" ? 15 : 16;
		check(count.size() == 1 && count[filler] == expected,
		      format("{0}: {1} sectors of {2}ALIEN, expected {3}", mapId, count[filler], filler,
		             expected));
	}
	check(fillerSectors(*state.battle_maps["BATTLEMAP_48gate"]).empty(),
	      "the Dimension Gate Generator has no filler sectors");
	auto tall = state.battle_maps["BATTLEMAP_39incub"]->sectors["SEC60_03"];
	check(tall && tall->size == Vec3<int>{1, 2, 1} && tall->occurrence_min == 0 &&
	          tall->occurrence_max == 1,
	      "60ALIEN2 sector 03 is 1x2, 0..1 copies");
}

// Starts a battle at the alien building with the given map
sp<GameState> startBattle(const UString &commonName, const UString &gamestateName,
                          const UString &mapId)
{
	auto state = loadState(commonName, gamestateName);
	StateRef<Building> building;
	for (auto &b : state->cities["CITYMAP_ALIEN"]->buildings)
	{
		if (b->battle_map.id == mapId)
		{
			building = b;
		}
	}
	std::list<StateRef<Agent>> agents;
	for (auto &a : state->agents)
	{
		if (a.second->owner == state->getPlayer() &&
		    a.second->type->role == AgentType::Role::Soldier)
		{
			agents.emplace_back(state.get(), a.first);
		}
	}
	StateRef<Vehicle> craft;
	for (auto &v : state->vehicles)
	{
		if (v.second->owner == state->getPlayer() && !craft)
		{
			craft = {state.get(), v.first};
		}
	}
	std::map<StateRef<AgentType>, int> aliens = {{{state.get(), "AGENTTYPE_ANTHROPOD"}, 4}};
	const int guards = 0, civilians = 0;
	Battle::beginBattle(*state, false, state->getAliens(), agents, &aliens, &guards, &civilians,
	                    craft, building);
	if (!state->current_battle)
	{
		check(false, format("the battle on {0} did not start", mapId));
		return nullptr;
	}
	return state;
}

void checkBattles(const UString &commonName, const UString &gamestateName)
{
	auto state = startBattle(commonName, gamestateName, "BATTLEMAP_40spawn");
	if (state)
	{
		auto &chunk = state->battle_maps["BATTLEMAP_40spawn"]->chunk_size;
		check(state->current_battle->size == Vec3<int>{3 * chunk.x, 3 * chunk.y, chunk.z},
		      format("Spawning Chamber map is {0}, expected 3x3 chunks of {1}",
		             state->current_battle->size, chunk));
		// The 2x2 room in a 3x3 map always touches one north or south edge and one east or west
		// edge, which are closed (doc/battle-maps-spec.md section 6)
		const int closed = state->current_battle->closedEntrances;
		check(((closed & 5) == 1 || (closed & 5) == 4) &&
		          ((closed & 10) == 2 || (closed & 10) == 8),
		      format("Spawning Chamber closes {0}, expected one edge on each axis", closed));
	}
	// The gate's single 2x2 sector would close every edge; the original leaves them open
	state = startBattle(commonName, gamestateName, "BATTLEMAP_48gate");
	if (state)
	{
		check(state->current_battle->closedEntrances == 0,
		      "the Dimension Gate Generator closes no edge");
	}
}

} // namespace

int main(int argc, char **argv)
{
	config().addPositionalArgument("common", "Common gamestate to load");
	config().addPositionalArgument("gamestate", "Gamestate to load");
	if (config().parseOptions(argc, argv))
	{
		return EXIT_FAILURE;
	}
	const UString commonName = config().getString("common");
	const UString gamestateName = config().getString("gamestate");
	if (commonName.empty() || gamestateName.empty())
	{
		std::cerr << "Must provide common gamestate and gamestate\n";
		config().showHelp();
		return EXIT_FAILURE;
	}

	Framework fw("OpenApoc", false);

	auto state = loadState(commonName, gamestateName);
	checkSectors(*state);
	checkBattles(commonName, gamestateName);

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_alien_maps passed");
	return EXIT_SUCCESS;
}
