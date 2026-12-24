// A human-city building below 10% intact counts as destroyed: investigate and raid are refused
// (doc/city-rules-spec.md 4)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/scenery.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/scenerytiletype.h"
#include "game/state/shared/organisation.h"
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

sp<GameState> prepare()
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
	return state;
}

// Destroys the building's general tiles one by one until it is below 10% intact; returns
// whether isDestroyed() turned true exactly then
bool wreck(GameState &state, const UString &cityId, bool expectDestroyed)
{
	StateRef<City> city{&state, cityId};
	StateRef<Building> building;
	for (auto &b : city->buildings)
	{
		if (!b->base && b->originalStructure > 0)
		{
			building = b;
			break;
		}
	}
	if (!building)
	{
		LogError("No building in {0}", cityId);
		return false;
	}
	bool ok = !building->isDestroyed();
	for (auto &s : city->scenery)
	{
		if (!building->isAtLeastTenPercentIntact())
		{
			break;
		}
		if (s->building == building && s->tileObject &&
		    s->type->tile_type == SceneryTileType::TileType::General && s->initialPosition.z > 1)
		{
			s->die(state, true);
			// Still intact enough: not destroyed
			ok = ok && (building->isAtLeastTenPercentIntact() ? !building->isDestroyed() : true);
		}
	}
	if (building->isAtLeastTenPercentIntact())
	{
		// Ground tiles are never removed; nothing more to check for a low building
		LogWarning("{0} stays at least 10% intact", building->name);
		return ok;
	}
	return ok && building->isDestroyed() == expectDestroyed;
}

void checkDestroyed()
{
	auto state = prepare();
	check(wreck(*state, "CITYMAP_HUMAN", true), "a human building below 10% is destroyed");
	check(wreck(*state, "CITYMAP_ALIEN", false), "the alien dimension has no such rule");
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

	checkDestroyed();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_building_destroyed passed");
	return EXIT_SUCCESS;
}
