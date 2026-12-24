// Each visit to the alien dimension meets its fleet at full strength in new places
// (doc/city-rules-spec.md 11)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/city/vehiclemission.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/vehicleaiprofile.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/shared/organisation.h"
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

void checkFleet()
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
	StateRef<City> human = {state.get(), "CITYMAP_HUMAN"};
	StateRef<City> alien = {state.get(), "CITYMAP_ALIEN"};
	state->current_city = human;

	sp<Vehicle> ufo;
	int fleet = 0;
	for (auto &v : state->vehicles)
	{
		if (v.second->owner == state->getAliens() && v.second->city == alien &&
		    v.second->tileObject)
		{
			fleet++;
			ufo = ufo ? ufo : v.second;
		}
	}
	check((bool)ufo, "the alien dimension has a fleet");
	if (!ufo)
	{
		return;
	}
	ufo->health = 1;
	ufo->shield = 0;
	ufo->setAIProfile(*state, VehicleAIProfile::AGGRESSIVE);
	ufo->addMission(*state, VehicleMission::gotoLocation(*state, *ufo, Vec3<int>{60, 60, 5}), true);
	const auto before = ufo->position;

	// Showing the human city changes nothing
	state->setCurrentCity(human);
	check(ufo->health == 1, "untouched while the human city is shown");

	state->setCurrentCity(alien);
	check(ufo->health == ufo->getMaxHealth(), "full health");
	check(ufo->shield == ufo->getMaxShield(), "full shield");
	check(ufo->missions.empty(), "no orders kept");
	check(ufo->aiProfile == VehicleAIProfile::ORGANISATION_FIGHTER, "the defenders' profile");
	check(ufo->position != before, "a new place");
	const Vec3<int> tile = ufo->position;
	check(tile.x >= 20 && tile.x <= 119 && tile.y >= 20 && tile.y <= 119 && tile.z >= 2 &&
	          tile.z <= 10,
	      "inside the original's range");
	check(!alien->map->getTile(tile)->presentScenery, "no scenery where it is placed");
	int after = 0;
	for (auto &v : state->vehicles)
	{
		if (v.second->owner == state->getAliens() && v.second->city == alien &&
		    v.second->tileObject)
		{
			after++;
		}
	}
	check(after == fleet, "as many craft as before");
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

	checkFleet();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_alien_fleet passed");
	return EXIT_SUCCESS;
}
