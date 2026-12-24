// Weekly UFO production stops for good once the Control Chamber is won
// (doc/first-infestation-spec.md 2)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/research.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/vehicletype.h"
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
	state->current_city = {state.get(), "CITYMAP_HUMAN"};
	return state;
}

int alienUfos(GameState &state)
{
	int count = 0;
	for (auto &v : state.vehicles)
	{
		count += v.second->owner == state.getAliens() && v.second->city.id == "CITYMAP_ALIEN";
	}
	return count;
}

void toWeek(GameState &state, unsigned week)
{
	while (state.gameTime.getWeek() < week)
	{
		state.gameTime = GameTime(state.gameTime.getTicks() + TICKS_PER_DAY);
	}
}

void winBuilding(GameState &state, const UString &function)
{
	StateRef<City> alienCity{&state, "CITYMAP_ALIEN"};
	for (auto &b : alienCity->buildings)
	{
		if (b->function.id == function)
		{
			for (auto &u : b->researchUnlock)
			{
				u->forceComplete();
			}
		}
	}
}

void checkProduction()
{
	auto state = prepare();
	const int start = alienUfos(*state);
	check(start == 18, format("the first week makes 9 Probes and 9 Scouts ({0})", start));

	toWeek(*state, 2);
	state->updateUfoGrowth();
	const int week2 = alienUfos(*state);
	check(week2 > start, "week 2 makes more UFOs");

	// Winning the Organic Factory changes nothing
	winBuilding(*state, "BUILDINGFUNCTION_ORGANIC_FACTORY");
	toWeek(*state, 3);
	state->updateUfoGrowth();
	const int week3 = alienUfos(*state);
	check(week3 > week2, "production goes on after the Organic Factory");

	// Winning the Control Chamber stops it
	winBuilding(*state, "BUILDINGFUNCTION_CONTROL_CHAMBER");
	for (unsigned week = 4; week <= 6; week++)
	{
		toWeek(*state, week);
		state->updateUfoGrowth();
	}
	check(alienUfos(*state) == week3, "no UFO is made after the Control Chamber is won");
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

	checkProduction();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_ufo_production passed");
	return EXIT_SUCCESS;
}
