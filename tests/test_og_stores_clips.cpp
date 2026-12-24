// Clips held as rounds take space only for each full clip, as in the original
// (doc/bases-spec.md, "Stores")
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/gamestate.h"
#include "game/state/rules/aequipmenttype.h"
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
	state->fillPlayerStartingProperty();

	auto base = state->player_bases.begin()->second;
	StateRef<AEquipmentType> clip;
	for (auto &e : state->agent_equipment)
	{
		if (e.second->type == AEquipmentType::Type::Ammo && e.second->max_ammo > 1 &&
		    e.second->store_space > 0)
		{
			clip = {state.get(), e.first};
			break;
		}
	}
	base->inventoryAgentEquipment[clip.id] = 0;
	const int before = base->getCapacityUsed(*state, FacilityType::Capacity::Stores);

	bool failed = false;
	// Two full clips and part of a third take the space of two
	base->inventoryAgentEquipment[clip.id] = 2 * clip->max_ammo + 1;
	if (base->getCapacityUsed(*state, FacilityType::Capacity::Stores) !=
	    before + 2 * clip->store_space)
	{
		LogError("FAILED: a part clip must take no space");
		failed = true;
	}

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_stores_clips passed");
	return EXIT_SUCCESS;
}
