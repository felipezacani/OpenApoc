// A facility is built only when its cost is less than the balance, as in the original
// (doc/bases-spec.md, "Facilities")
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/city/facility.h"
#include "game/state/gamestate.h"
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

	auto base = state->player_bases.begin()->second;
	StateRef<FacilityType> stores{state.get(), "FACILITYTYPE_STORES"};
	for (int x = 0; x < Base::SIZE; x++)
	{
		for (int y = 0; y < Base::SIZE; y++)
		{
			base->corridors[x][y] = true;
		}
	}
	Vec2<int> place{-1, -1};
	for (int x = 0; x < Base::SIZE && place.x < 0; x++)
	{
		for (int y = 0; y < Base::SIZE && place.x < 0; y++)
		{
			if (!base->getFacility({x, y}))
			{
				place = {x, y};
			}
		}
	}

	bool failed = false;
	state->getPlayer()->balance = stores->buildCost;
	if (base->canBuildFacility(stores, place) != Base::BuildError::NoMoney)
	{
		LogError("FAILED: a balance equal to the cost must not be enough");
		failed = true;
	}
	state->getPlayer()->balance = stores->buildCost + 1;
	if (base->canBuildFacility(stores, place) != Base::BuildError::NoError)
	{
		LogError("FAILED: a balance above the cost must be enough");
		failed = true;
	}

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_facility_funds passed");
	return EXIT_SUCCESS;
}
