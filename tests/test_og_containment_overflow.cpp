// Specimens that overfill a base's alien containment on arrival make the player choose, as in
// the original (doc/bases-spec.md, "Alien containment")
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/vehicle.h"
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

	bool failed = false;
	auto check = [&failed](bool condition, const char *what)
	{
		if (!condition)
		{
			LogError("FAILED: {0}", what);
			failed = true;
		}
	};

	auto base = state->player_bases.begin()->second;
	check(base->alienContainmentExists(), "the starting base has alien containment");
	const int capacity = base->getCapacityTotal(FacilityType::Capacity::Aliens);
	StateRef<AEquipmentType> brainsucker{state.get(), "AEQUIPMENTTYPE_BRAINSUCKER_ALIVE"};
	const UString id = brainsucker.id;
	const unsigned fits = capacity / brainsucker->store_space;

	// Filling the containment exactly asks nothing
	base->inventoryBioEquipment[id] = fits;
	check(!base->checkAlienArrival(*state, {{id, fits}}), "specimens that fit are stored");
	// One more asks the player
	base->inventoryBioEquipment[id] = fits + 1;
	check(base->checkAlienArrival(*state, {{id, 1}}), "specimens that do not fit ask the player");

	// A base defence's specimens arrive through the base building's cargo
	base->inventoryBioEquipment[id] = 0;
	base->building->cargo.emplace_back(*state, brainsucker, 2, 0, nullptr, base->building);
	base->building->updateCargo(*state);
	check(base->inventoryBioEquipment[id] == 2, "specimens left at the base arrive");

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_containment_overflow passed");
	return EXIT_SUCCESS;
}
