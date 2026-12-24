// A base's alien containment is "not in use" when it holds no specimens, with or without a
// containment facility, as in the original (doc/bases-spec.md, "Alien containment")
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/city/facility.h"
#include "game/state/gamestate.h"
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
	// Remove the containment facility but keep a specimen
	for (auto it = base->facilities.begin(); it != base->facilities.end();)
	{
		if ((*it)->type->capacityType == FacilityType::Capacity::Aliens)
		{
			it = base->facilities.erase(it);
		}
		else
		{
			++it;
		}
	}
	bool failed = false;
	base->inventoryBioEquipment["AEQUIPMENTTYPE_BRAINSUCKER_ALIVE"] = 1;
	if (base->alienContainmentIsEmpty(*state))
	{
		LogError("FAILED: a base holding a specimen is in use, even with no facility");
		failed = true;
	}
	base->inventoryBioEquipment["AEQUIPMENTTYPE_BRAINSUCKER_ALIVE"] = 0;
	if (!base->alienContainmentIsEmpty(*state))
	{
		LogError("FAILED: a base holding no specimens is not in use");
		failed = true;
	}

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_containment_empty passed");
	return EXIT_SUCCESS;
}
