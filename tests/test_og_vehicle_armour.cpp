// Vehicle armour by side: the original's record holds front, rear, right, left, top and bottom
// (doc/extracted-data-spec.md section 8)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/vehicletype.h"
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
	using D = VehicleType::ArmourDirection;
	const std::map<UString, std::map<D, int>> expected = {
	    {"VEHICLETYPE_HAWK_AIR_WARRIOR",
	     {{D::Front, 15}, {D::Rear, 5}, {D::Right, 7}, {D::Left, 7}, {D::Top, 7}, {D::Bottom, 5}}},
	    {"VEHICLETYPE_ALIEN_ASSAULT_SHIP",
	     {{D::Front, 8}, {D::Rear, 8}, {D::Right, 8}, {D::Left, 8}, {D::Top, 4}, {D::Bottom, 12}}},
	    {"VEHICLETYPE_STORMDOG",
	     {{D::Front, 5}, {D::Rear, 2}, {D::Right, 2}, {D::Left, 2}, {D::Top, 5}, {D::Bottom, 2}}}};
	for (auto &[id, sides] : expected)
	{
		auto type = state->vehicle_types[id];
		for (auto &[side, value] : sides)
		{
			if (type->armour[side] != value)
			{
				LogError("FAILED: {0} armour on side {1} is {2}, expected {3}", id, (int)side,
				         type->armour[side], value);
				failed = true;
			}
		}
	}

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_vehicle_armour passed");
	return EXIT_SUCCESS;
}
