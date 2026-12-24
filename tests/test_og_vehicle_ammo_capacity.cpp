// The Ufopaedia shows a vehicle weapon's ammunition capacity as the original does: the maximum
// divided by the item record's divisor (doc/extracted-data-spec.md section 7)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/vammotype.h"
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
	// The two weapons with a divisor other than 1; every other weapon with ammunition shows its
	// maximum
	const std::map<UString, int> shown = {{"VEQUIPMENTTYPE_RENDOR_PLASMA_GUN", 70},
	                                      {"VEQUIPMENTTYPE_PLASMA_MULTI-SYSTEM", 30}};
	for (auto &t : state->vehicle_equipment)
	{
		if (t.second->type != EquipmentSlotType::VehicleWeapon || !t.second->ammo_type)
		{
			continue;
		}
		auto it = shown.find(t.first);
		const int expected = it != shown.end() ? it->second : t.second->max_ammo;
		if (t.second->getShownAmmoCapacity() != expected)
		{
			LogError("FAILED: {0} shows capacity {1}, expected {2}", t.first,
			         t.second->getShownAmmoCapacity(), expected);
			failed = true;
		}
	}

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_vehicle_ammo_capacity passed");
	return EXIT_SUCCESS;
}
