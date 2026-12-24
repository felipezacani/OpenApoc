// Vehicle acceleration and top speed as in the original (doc/city-rules-spec.md 8)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/city/vequipment.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/rules/city/vequipmenttype.h"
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

void checkAcceleration()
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

	// A human type: the first engine's power / weight, 1 to 10; its top speed, + 4 when light
	auto hawk = city->placeVehicle(*state, {state.get(), "VEHICLETYPE_HAWK_AIR_WARRIOR"},
	                               state->getPlayer(), Vec3<float>{60.5f, 60.5f, 9.5f}, 0.0f);
	auto engine = hawk->getEngine();
	check((bool)engine, "the Hawk has an engine");
	if (!engine)
	{
		return;
	}
	const int weight = hawk->getWeight();
	check(hawk->getAcceleration() == std::clamp(engine->type->power / weight, 1, 10),
	      "Hawk acceleration");
	check(hawk->getSpeed() == engine->type->top_speed + (weight < 350 ? 4 : 0), "Hawk top speed");
	// A second engine changes nothing
	auto second = mksp<VEquipment>();
	second->type = engine->type;
	hawk->equipment.push_back(second);
	check(hawk->getSpeed() == engine->type->top_speed + (hawk->getWeight() < 350 ? 4 : 0),
	      "only the first engine counts");
	hawk->equipment.remove(second);

	// A type with a speed of its own keeps its values
	auto probe = city->placeVehicle(*state, {state.get(), "VEHICLETYPE_ALIEN_PROBE"},
	                                state->getAliens(), Vec3<float>{70.5f, 60.5f, 9.5f}, 0.0f);
	check(probe->getAcceleration() == probe->type->acceleration, "Probe acceleration");
	check(probe->getSpeed() == probe->type->top_speed, "Probe top speed");

	// The ramp: by the acceleration every 8 ticks (2 original ticks), both ways, no overshoot
	const int a = hawk->getAcceleration();
	const int top = (int)hawk->getSpeed();
	hawk->currentSpeed = 4;
	hawk->speedTicks = 0;
	hawk->wantedSpeed = 0;
	hawk->updateSpeed(7);
	check(hawk->currentSpeed == 4, "no step before 8 ticks");
	hawk->updateSpeed(1);
	check(hawk->currentSpeed == std::min(top, 4 + a), "one step after 8 ticks");
	for (int i = 0; i < 40; i++)
	{
		hawk->updateSpeed(8);
	}
	check(hawk->currentSpeed == top, "up to the top speed, not past it");
	hawk->wantedSpeed = top - a - 1;
	hawk->updateSpeed(8);
	check(hawk->currentSpeed == top - a, "slows by the acceleration");
	hawk->updateSpeed(8);
	check(hawk->currentSpeed == top - a - 1, "not below the wanted speed");
	check(hawk->getMoveSpeed() == (float)hawk->currentSpeed, "it moves at the current speed");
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

	checkAcceleration();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_vehicle_acceleration passed");
	return EXIT_SUCCESS;
}
