// Dimension gate rules of the original (doc/city-rules-spec.md 11)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/city/vehiclemission.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/shared/doodad.h"
#include "game/state/shared/organisation.h"
#include "game/state/tilemap/tileobject_vehicle.h"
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

// A craft that cannot pass a gate stays on it: no crash, no move
void checkWaitOnGate()
{
	auto state = prepare();
	config().set("OpenApoc.NewFeature.CrashingDimensionGate", false);
	auto &city = state->current_city;
	check(!city->portals.empty(), "the city has gates");
	if (city->portals.empty())
	{
		return;
	}
	auto gate = city->portals.front()->position;
	auto hawk = city->placeVehicle(*state, {state.get(), "VEHICLETYPE_HAWK_AIR_WARRIOR"},
	                               state->getPlayer(), gate, 0.0f);
	check(!hawk->hasDimensionShifter(), "a Hawk cannot pass");
	hawk->missions.clear();
	auto mission = VehicleMission::gotoPortal(*state, *hawk, gate);
	mission.update(*state, *hawk, 0, true);
	check(!hawk->crashed, "no crash");
	check(hawk->missions.empty(), "no new order: the craft waits on the gate");
	check(hawk->position == gate, "still on the gate");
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

	checkWaitOnGate();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_gate_rules passed");
	return EXIT_SUCCESS;
}
