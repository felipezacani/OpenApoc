// Goods on their way to a base count against its stores, as in the original
// (doc/bases-spec.md, "Stores")
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/aequipmenttype.h"
#include "game/state/rules/city/vequipmenttype.h"
#include "game/state/shared/organisation.h"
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
	auto used = [&]() { return base->getCapacityUsed(*state, FacilityType::Capacity::Stores); };
	const int before = used();

	// Goods waiting at a supplier's building for this base
	StateRef<Building> supplier;
	for (auto &b : state->buildings)
	{
		if (b.second != base->building.getSp() && b.second->city == base->building->city)
		{
			supplier = {state.get(), b.first};
			break;
		}
	}
	StateRef<AEquipmentType> boomeroid{state.get(), "AEQUIPMENTTYPE_BOOMEROID"};
	supplier->cargo.emplace_back(*state, boomeroid, 3, 0, supplier->owner, base->building);
	check(used() == before + 3 * boomeroid->store_space, "goods waiting at the supplier count");

	// Goods on a vehicle
	auto vehicle = state->vehicles.begin()->second;
	StateRef<VEquipmentType> vequipment = {state.get(), state->vehicle_equipment.begin()->first};
	vehicle->cargo.emplace_back(*state, vequipment, 2, 0, supplier->owner, base->building);
	check(used() == before + 3 * boomeroid->store_space + 2 * vequipment->store_space,
	      "goods on a vehicle count");

	// Goods for another building, and specimens, do not
	supplier->cargo.emplace_back(*state, boomeroid, 5, 0, supplier->owner, supplier);
	StateRef<AEquipmentType> specimen{state.get(), "AEQUIPMENTTYPE_BRAINSUCKER_ALIVE"};
	vehicle->cargo.emplace_back(*state, specimen, 1, 0, supplier->owner, base->building);
	check(used() == before + 3 * boomeroid->store_space + 2 * vequipment->store_space,
	      "other goods do not count");

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_stores_in_transit passed");
	return EXIT_SUCCESS;
}
