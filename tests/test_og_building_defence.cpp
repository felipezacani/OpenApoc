// A building's owner launches defenders only together with the "Building under attack" report,
// at most once every 30 seconds, in the human city (doc/vehicle-ai-spec.md section 10)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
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

int outside(GameState &state, StateRef<Organisation> org)
{
	int n = 0;
	for (auto &v : state.vehicles)
	{
		if (v.second->owner == org && !v.second->currentBuilding && !v.second->isDead())
		{
			n++;
		}
	}
	return n;
}

// Removes the organisation's vehicles that are out, so that its launch limit does not interfere
void clearOutside(GameState &state, StateRef<Organisation> org)
{
	for (auto &v : state.vehicles)
	{
		if (v.second->owner == org && !v.second->currentBuilding && !v.second->isDead())
		{
			v.second->die(state, true);
		}
	}
	state.cleanUpDeathNote();
}

void checkDefence()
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
	state->gameTime.addTicks(TICKS_PER_HOUR);

	StateRef<Organisation> megapol = {state.get(), "ORG_MEGAPOL"};
	auto aliens = state->getAliens();
	megapol->current_relations[aliens] = -100.0f;
	check(megapol->isRelatedTo(aliens) == Organisation::Relation::Hostile,
	      "Megapol is hostile to the aliens");
	StateRef<Building> building;
	for (auto &b : state->current_city->buildings)
	{
		if (b->owner == megapol)
		{
			building = b;
			break;
		}
	}
	check((bool)building, "a Megapol building");
	if (!building)
	{
		return;
	}
	// Plenty of parked police craft
	for (int i = 0; i < 20; i++)
	{
		state->current_city->placeVehicle(*state, {state.get(), "VEHICLETYPE_POLICE_HOVERCAR"},
		                                  megapol, building);
	}
	clearOutside(*state, megapol);
	building->underAttack(*state, aliens);
	check(outside(*state, megapol) > 0, "the first attack launches defenders");
	clearOutside(*state, megapol);
	building->underAttack(*state, aliens);
	check(outside(*state, megapol) == 0, "no more within the 30 seconds");
	state->gameTime.addTicks(30 * TICKS_PER_SECOND);
	building->underAttack(*state, aliens);
	check(outside(*state, megapol) > 0, "launched again after 30 seconds");

	// Not in the alien dimension
	clearOutside(*state, megapol);
	state->gameTime.addTicks(30 * TICKS_PER_SECOND);
	state->current_city = {state.get(), "CITYMAP_ALIEN"};
	building->underAttack(*state, aliens);
	check(outside(*state, megapol) == 0, "nothing while the alien dimension is shown");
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

	checkDefence();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_building_defence passed");
	return EXIT_SUCCESS;
}
