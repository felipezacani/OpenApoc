// An overloaded agent can still move, only slowly, as in the original
// (doc/agent-screens-spec.md, section 2)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battleunit.h"
#include "game/state/gamestate.h"
#include "game/state/rules/aequipmenttype.h"
#include "game/state/shared/aequipment.h"
#include "game/state/shared/agent.h"
#include <iostream>

using namespace OpenApoc;

int main(int argc, char **argv)
{
	config().addPositionalArgument("common", "Common gamestate to load");
	config().addPositionalArgument("gamestate", "Gamestate to load");
	if (config().parseOptions(argc, argv))
	{
		return EXIT_FAILURE;
	}
	auto commonName = config().getString("common");
	auto gamestateName = config().getString("gamestate");
	if (commonName.empty() || gamestateName.empty())
	{
		std::cerr << "Must provide common gamestate and gamestate\n";
		config().showHelp();
		return EXIT_FAILURE;
	}

	Framework fw("OpenApoc", false);

	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		return EXIT_FAILURE;
	}
	state->startGame();
	state->initState();

	auto agent =
	    state->agent_generator.createAgent(*state, state->getPlayer(), AgentType::Role::Soldier);
	agent->current_stats.strength = 5;
	StateRef<AEquipmentType> launcher = {state.get(), "AEQUIPMENTTYPE_MARSEC_HEAVY_LAUNCHER"};
	while (agent->addEquipmentByType(*state, launcher, true))
	{
	}
	int weight = 0;
	for (const auto &item : agent->equipment)
	{
		weight += item->getWeight();
	}
	if (weight <= 4 * agent->current_stats.strength)
	{
		LogError("FAILED: the agent should carry more than 4 x strength (carries {0})", weight);
		return EXIT_FAILURE;
	}

	auto unit = mksp<BattleUnit>();
	unit->agent = {state.get(), agent};
	if (!unit->canMove())
	{
		LogError("FAILED: an agent carrying {0} with strength {1} cannot move", weight,
		         agent->current_stats.strength);
		return EXIT_FAILURE;
	}
	if (agent->modified_stats.speed >= agent->current_stats.speed)
	{
		LogError("FAILED: the load does not slow the agent down");
		return EXIT_FAILURE;
	}
	LogInfo("test_og_encumbrance passed");
	return EXIT_SUCCESS;
}
