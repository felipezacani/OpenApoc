// A building's maximum workforce is set at the new game and damage does not lower it
// (doc/city-rules-spec.md 14)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/scenery.h"
#include "game/state/gamestate.h"
#include "game/state/tilemap/tilemap.h"
#include <iostream>

using namespace OpenApoc;

namespace
{

UString commonName;
UString gamestateName;
bool failed = false;

void check(bool condition, const UString &what)
{
	if (!condition)
	{
		LogError("FAILED: {0}", what);
		failed = true;
	}
}

void checkWorkforce()
{
	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		exit(EXIT_FAILURE);
	}
	state->startGame();
	state->initState();
	state->fillPlayerStartingProperty();
	state->current_city = {state.get(), "CITYMAP_HUMAN"};
	auto &city = state->current_city;

	StateRef<Building> building;
	for (auto &b : city->buildings)
	{
		if (b->maximumWorkforce > 0 && !b->base)
		{
			building = b;
			break;
		}
	}
	check((bool)building, "a staffed building");
	if (!building)
	{
		return;
	}
	const int maximum = building->maximumWorkforce;
	const int current = building->currentWorkforce;
	// Destroy every tile of the building
	std::list<sp<Scenery>> parts;
	for (const auto &p : building->buildingParts)
	{
		auto tile = city->map->getTile(p);
		if (tile && tile->presentScenery)
		{
			parts.push_back(tile->presentScenery);
		}
	}
	check(parts.size() > 2, "the building has tiles");
	for (auto &s : parts)
	{
		if (s->tileObject && !s->falling)
		{
			s->die(*state, true);
		}
	}
	city->dailyLoop(*state);
	check(building->maximumWorkforce == maximum, "the maximum workforce is unchanged");
	check(building->currentWorkforce == current, "nobody is sacked");
}

} // namespace

int main(int argc, char **argv)
{
	config().addPositionalArgument("common", "Common gamestate to load");
	config().addPositionalArgument("gamestate", "Gamestate to load");
	if (config().parseOptions(argc, argv))
	{
		return EXIT_FAILURE;
	}
	commonName = config().getString("common");
	gamestateName = config().getString("gamestate");
	if (commonName.empty() || gamestateName.empty())
	{
		std::cerr << "Must provide common gamestate and gamestate\n";
		config().showHelp();
		return EXIT_FAILURE;
	}

	Framework fw("OpenApoc", false);

	checkWorkforce();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_building_workforce passed");
	return EXIT_SUCCESS;
}
