// The Airguard Anti-Air Cannon fires one projectile per shot, as every vehicle weapon in the
// original does (doc/extracted-data-spec.md section 2)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/vequipmenttype.h"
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
	const UString commonName = config().getString("common");
	const UString gamestateName = config().getString("gamestate");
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

	bool failed = false;
	for (auto &t : state->vehicle_equipment)
	{
		if (t.second->type == EquipmentSlotType::VehicleWeapon && t.second->burst != 1)
		{
			LogError("FAILED: {0} fires {1} projectiles per shot", t.first, t.second->burst);
			failed = true;
		}
	}

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_vehicle_weapon_burst passed");
	return EXIT_SUCCESS;
}
