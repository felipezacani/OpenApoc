// Who takes part in an alien dimension battle, as in the original: the building's aliens taken in
// reverse species order, the Spawning Chamber's eggs and Queenspawn in its civilian blocks of
// priority 1 and 4, and Greys only in the Food Chamber (doc/battle-maps-spec.md section 12)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battleunit.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/rules/battle/battlemapsector.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
#include <iostream>

using namespace OpenApoc;

namespace
{

UString commonName;
UString gamestateName;
bool failed = false;

void check(bool condition, const UString &what)
{
	if (!condition)
	{
		LogError("FAILED: {0}", what);
		failed = true;
	}
}

// A battle at the alien building of the given function; the building's own aliens unless some
// are given
sp<GameState> startBattle(const UString &function, const std::map<UString, int> &givenAliens = {})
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
	StateRef<Building> building;
	for (auto &b : state->cities["CITYMAP_ALIEN"]->buildings)
	{
		if (b->function.id == function && !building)
		{
			building = b;
		}
	}
	if (!building)
	{
		LogError("No {0}", function);
		exit(EXIT_FAILURE);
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
	std::map<StateRef<AgentType>, int> aliens;
	for (auto &[id, n] : givenAliens)
	{
		aliens[{state.get(), id}] = n;
	}
	Battle::beginBattle(*state, false, state->getAliens(), agents,
	                    givenAliens.empty() ? nullptr : &aliens, nullptr, nullptr, craft, building);
	if (!state->current_battle)
	{
		LogError("The battle at {0} did not start", function);
		exit(EXIT_FAILURE);
	}
	return state;
}

std::map<UString, int> countTypes(GameState &state, StateRef<Organisation> owner)
{
	std::map<UString, int> count;
	for (auto &u : state.current_battle->units)
	{
		if (u.second->owner == owner)
		{
			count[u.second->agent->type.id]++;
		}
	}
	return count;
}

int total(const std::map<UString, int> &count)
{
	int n = 0;
	for (auto &c : count)
	{
		n += c.second;
	}
	return n;
}

// The spawn type and priority of the block with a spawn priority holding the unit (a large unit's
// position is the corner its four tiles share), if any
bool blockOf(Battle &battle, BattleUnit &u, SpawnType &type, int &priority)
{
	const Vec3<float> tile = u.isLarge() ? u.position - Vec3<float>{0.5f, 0.5f, 0.0f} : u.position;
	for (auto &b : battle.losBlocks)
	{
		if (b->spawn_priority > 0 && b->contains(tile))
		{
			type = b->spawn_type;
			priority = b->spawn_priority;
			return true;
		}
	}
	return false;
}

// Greys only in the Food Chamber: units / 4 + random(units / 2) of them, the civilians' own
void checkGreys()
{
	for (int run = 0; run < 4; run++)
	{
		auto state = startBattle("BUILDINGFUNCTION_FOOD_CHAMBER");
		auto civilians = countTypes(*state, state->getCivilian());
		const int units = total(countTypes(*state, state->getPlayer())) +
		                  total(countTypes(*state, state->getAliens()));
		const int greys = civilians["AGENTTYPE_ALIEN_GREY"];
		check(greys == total(civilians), "the Food Chamber's civilians are all Greys");
		check(greys >= units / 4 && greys <= units / 4 + units / 2,
		      format("{0} Greys with {1} other units, expected {2}..{3}", greys, units, units / 4,
		             units / 4 + units / 2));
	}
	for (auto function : {"BUILDINGFUNCTION_SPAWNING_CHAMBER", "BUILDINGFUNCTION_ALIEN_FARM",
	                      "BUILDINGFUNCTION_INCUBATOR_CHAMBER"})
	{
		auto state = startBattle(function);
		check(total(countTypes(*state, state->getCivilian())) == 0,
		      format("no civilians in the {0}", function));
	}
}

// Species from the last to the first while there is room for aliens
void checkOrder()
{
	auto state = startBattle("BUILDINGFUNCTION_ALIEN_FARM",
	                         {{"AGENTTYPE_ANTHROPOD", 30}, {"AGENTTYPE_PSIMORPH", 30}});
	auto aliens = countTypes(*state, state->getAliens());
	check(aliens["AGENTTYPE_PSIMORPH"] == 30 && aliens["AGENTTYPE_ANTHROPOD"] == 6,
	      format("{0} Psimorphs and {1} Anthropods, expected 30 and 6",
	             aliens["AGENTTYPE_PSIMORPH"], aliens["AGENTTYPE_ANTHROPOD"]));
}

// The Spawning Chamber's eggs take the civilian blocks of priority 1 and its Queenspawn the one of
// priority 4
void checkSpawningChamber()
{
	auto state = startBattle("BUILDINGFUNCTION_SPAWNING_CHAMBER");
	Battle::enterBattle(*state);
	auto &battle = *state->current_battle;
	int eggs = 0, queens = 0;
	for (auto &e : battle.units)
	{
		auto &u = *e.second;
		if (u.owner != state->getAliens())
		{
			continue;
		}
		SpawnType type = SpawnType::Player;
		int priority = 0;
		const bool inBlock = blockOf(battle, u, type, priority);
		if (u.agent->type.id == "AGENTTYPE_MULTIWORM_EGG")
		{
			eggs++;
			check(inBlock && type == SpawnType::Civilian && priority == 1,
			      format("egg at {0} is in a civilian block of priority 1", u.position));
		}
		else if (u.agent->type.id == "AGENTTYPE_QUEENSPAWN")
		{
			queens++;
			check(inBlock && type == SpawnType::Civilian && priority == 4,
			      format("Queenspawn at {0} is in a civilian block of priority 4", u.position));
		}
	}
	check(eggs == 6 && queens == 1,
	      format("{0} eggs and {1} Queenspawn, expected 6 and 1", eggs, queens));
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
	commonName = config().getString("common");
	gamestateName = config().getString("gamestate");
	if (commonName.empty() || gamestateName.empty())
	{
		std::cerr << "Must provide common gamestate and gamestate\n";
		config().showHelp();
		return EXIT_FAILURE;
	}

	Framework fw("OpenApoc", false);

	checkGreys();
	checkOrder();
	for (int run = 0; run < 5; run++)
	{
		checkSpawningChamber();
	}

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_alien_dimension_units passed");
	return EXIT_SUCCESS;
}
