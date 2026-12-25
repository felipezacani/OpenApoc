// Civilians in a building battle are of the building's class, as in the original
// (doc/battle-maps-spec.md section 11)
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

// The class prefix the original picks for an investment value
UString classOf(int investment)
{
	return investment >= 8 ? "AGENTTYPE_UPPER_CLASS_"
	                       : (investment >= 4 ? "AGENTTYPE_CIVILIAN_" : "AGENTTYPE_LOWER_CLASS_");
}

// Twenty civilians in an alien extermination at a building with this investment value
void checkClass(int investment)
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
	state->fillOrgStartingProperty();
	StateRef<Building> building;
	for (auto &b : state->cities["CITYMAP_HUMAN"]->buildings)
	{
		if (!b->base && b->battle_map && !building && b->owner != state->getPlayer())
		{
			building = b;
		}
	}
	if (!building)
	{
		LogError("No building with a battle map");
		exit(EXIT_FAILURE);
	}
	building->investment = investment;
	std::list<StateRef<Agent>> agents;
	for (auto &a : state->agents)
	{
		if (a.second->type->role == AgentType::Role::Soldier &&
		    a.second->owner == state->getPlayer())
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
	std::map<StateRef<AgentType>, int> aliens = {{{state.get(), "AGENTTYPE_ANTHROPOD"}, 2}};
	const int guards = 0, civilians = 20;
	Battle::beginBattle(*state, false, state->getAliens(), agents, &aliens, &guards, &civilians,
	                    craft, building);
	if (!state->current_battle)
	{
		LogError("Battle did not start");
		exit(EXIT_FAILURE);
	}
	const auto prefix = classOf(investment);
	int count = 0;
	for (auto &u : state->current_battle->units)
	{
		if (u.second->owner != state->getCivilian())
		{
			continue;
		}
		count++;
		check(u.second->agent->type.id.substr(0, prefix.length()) == prefix,
		      format("a civilian at investment {0} is {1}, expected {2}*", investment,
		             u.second->agent->type.id, prefix));
	}
	check(count > 0, format("civilians at {0}", building.id));
	state->current_battle.reset();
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

	checkClass(8);
	checkClass(7);
	checkClass(4);
	checkClass(3);
	checkClass(0);

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_civilian_types passed");
	return EXIT_SUCCESS;
}
