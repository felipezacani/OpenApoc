// At the top speed vehicles on their way to a building in the human city arrive at once: road
// vehicles always, flyers when the building has a standing pad (doc/city-rules-spec.md 10)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/city/vehiclemission.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/shared/organisation.h"
#include "game/state/tilemap/tile.h"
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

void checkArrival()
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

	// Buildings: two with a road entrance, two with pads
	StateRef<Building> roadFrom, roadTo, padded, noPad;
	for (auto &b : city->buildings)
	{
		if (b->carEntranceLocation.x >= 0 && !roadFrom)
		{
			roadFrom = b;
		}
		else if (b->carEntranceLocation.x >= 0 && !roadTo)
		{
			roadTo = b;
		}
		if (b->hasIntactLandingPad() && !padded)
		{
			padded = b;
		}
		else if (b->hasIntactLandingPad() && !noPad)
		{
			noPad = b;
		}
	}
	check(roadFrom && roadTo && padded && noPad, "buildings for the test");
	if (!roadFrom || !roadTo || !padded || !noPad)
	{
		return;
	}

	// Take the second building's pads away (people and craft need standing pad scenery)
	for (auto &p : noPad->landingPadLocations)
	{
		city->map->getTile(p)->presentScenery = nullptr;
	}
	check(!noPad->hasIntactLandingPad(), "a building with no standing pad");

	// A Megapol car out on the road, on its way
	StateRef<Organisation> megapol = {state.get(), "ORG_MEGAPOL"};
	auto car = city->placeVehicle(*state, {state.get(), "VEHICLETYPE_POLICE_CAR"}, megapol);
	car->leaveBuilding(*state,
	                   Vec3<float>{roadFrom->carEntranceLocation} + Vec3<float>{0.5f, 0.5f, 0.5f});
	car->setMission(*state, VehicleMission::gotoBuilding(*state, *car, roadTo));

	// An X-COM Hawk out, on its way to a building with pads
	auto hawk = city->placeVehicle(*state, {state.get(), "VEHICLETYPE_HAWK_AIR_WARRIOR"},
	                               state->getPlayer(), Vec3<float>{60.5f, 60.5f, 11.5f});
	hawk->setMission(*state, VehicleMission::gotoBuilding(*state, *hawk, padded));

	// A Hawk on its way to a building with no pad
	auto stranded = city->placeVehicle(*state, {state.get(), "VEHICLETYPE_HAWK_AIR_WARRIOR"},
	                                   state->getPlayer(), Vec3<float>{70.5f, 60.5f, 11.5f});
	stranded->setMission(*state, VehicleMission::gotoBuilding(*state, *stranded, noPad));

	check(!car->currentBuilding && !hawk->currentBuilding && !stranded->currentBuilding,
	      "all three are out");
	state->updateTurbo();
	check(car->currentBuilding == roadTo, "the road vehicle arrives at once");
	check(hawk->currentBuilding == padded, "the flyer arrives at once at a building with a pad");
	check(!stranded->currentBuilding, "the flyer stays out when the building has no pad");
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

	checkArrival();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_turbo_vehicles passed");
	return EXIT_SUCCESS;
}
