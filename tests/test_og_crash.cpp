// Craft going down and wrecks as in the original (doc/city-rules-spec.md 9)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/city/vehicleai.h"
#include "game/state/city/vehiclemission.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/shared/organisation.h"
#include "library/strings_format.h"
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

bool hasMission(const Vehicle &v, VehicleMission::MissionType type)
{
	for (auto &m : v.missions)
	{
		if (m.type == type)
		{
			return true;
		}
	}
	return false;
}

void goDown(GameState &state, sp<Vehicle> v)
{
	const int crashHealth = v->type->crash_health;
	v->health = crashHealth + 5;
	v->applyDamage(state, 5, 0.0f);
	check(v->health == crashHealth, "health at the crash constitution");
	check(!v->crashed && !v->falling, "at the threshold it still flies");
	check(VehicleAI::canBeTargeted(*v), "and can still be targeted");
	v->givingUp = true;
	v->applyDamage(state, 1, 0.0f);
	check(v->crashed, "below it, it goes down");
	check(!v->givingUp, "going down ends giving up");
	check(!v->falling, "it glides down, it does not fall");
	check(hasMission(*v, VehicleMission::MissionType::Crash), "to a landing spot");
	check(hasMission(*v, VehicleMission::MissionType::SelfDestruct), "and becomes a wreck");
	check(!VehicleAI::canBeTargeted(*v), "nobody targets it");
	// It flies down at its own speed: lower after a few game seconds
	const float height = v->position.z;
	for (int i = 0; i < 5 * (int)TICKS_PER_SECOND; i++)
	{
		v->update(state, 1);
	}
	check(v->position.z < height - 1.0f,
	      format("{0} glides down ({1} to {2})", v->type.id, height, v->position.z));
}

void checkGoingDown()
{
	auto state = prepare();
	auto scout = state->current_city->placeVehicle(*state, {state.get(), "VEHICLETYPE_ALIEN_SCOUT"},
	                                               state->getAliens(),
	                                               Vec3<float>{60.5f, 60.5f, 9.5f}, 0.0f);
	check(scout->type->crash_health == 35, "the Scout's crash constitution");
	goDown(*state, scout);
	// No human craft has a crash constitution in the original's data; one that had would glide
	// down the same way
	auto police = state->current_city->placeVehicle(
	    *state, {state.get(), "VEHICLETYPE_POLICE_HOVERCAR"}, {state.get(), "ORG_MEGAPOL"},
	    Vec3<float>{70.5f, 60.5f, 9.5f}, 0.0f);
	police->type->crash_health = 10;
	goDown(*state, police);
}

void checkWreckTime()
{
	auto state = prepare();
	auto ufo = state->current_city->placeVehicle(
	    *state, {state.get(), "VEHICLETYPE_ALIEN_BATTLESHIP"}, state->getAliens(),
	    Vec3<float>{60.5f, 60.5f, 9.5f}, 0.0f);
	const unsigned step = 500 * TICKS_MULTIPLIER;
	unsigned lowest = UINT_MAX, highest = 0;
	for (int i = 0; i < 2000; i++)
	{
		auto m = VehicleMission::selfDestruct(*state, *ufo);
		lowest = std::min(lowest, m.timeToSnooze);
		highest = std::max(highest, m.timeToSnooze);
		check(m.timeToSnooze % step == 0, "whole steps of 500 original ticks");
	}
	check(lowest == 50 * step && highest == 125 * step, "50 to 125 steps, for every type");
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

	checkGoingDown();
	checkWreckTime();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_crash passed");
	return EXIT_SUCCESS;
}
