// Power Station buildings use the Power Station battle map, as in the original
// (doc/battle-maps-spec.md section 1)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/building.h"
#include "game/state/gamestate.h"
#include "game/state/rules/battle/battlemap.h"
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

	int powerStations = 0;
	bool failed = false;
	for (auto &b : state->buildings)
	{
		if (b.second->function.id != "BUILDINGFUNCTION_POWER_STATION")
		{
			continue;
		}
		powerStations++;
		if (b.second->battle_map.id != "BATTLEMAP_32power")
		{
			LogError("FAILED: {0} uses {1}, not BATTLEMAP_32power", b.first,
			         b.second->battle_map.id);
			failed = true;
		}
	}
	if (powerStations == 0)
	{
		LogError("FAILED: no Power Station in the city");
		failed = true;
	}

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_power_station_map passed");
	return EXIT_SUCCESS;
}
