// Organisations' idle rescue craft: still sent to their own crashed vehicles (with the
// RescueWreckTowing option), and checking for them costs little when nothing has crashed
// (Organisation::updateMissions used to test every vehicle for every idle rescue craft, on every
// update, which took most of the city's update time)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "framework/options.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/city/vehiclemission.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/shared/organisation.h"
#include "library/strings_format.h"
#include <chrono>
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
	state->fillOrgStartingProperty();
	state->current_city = {state.get(), "CITYMAP_HUMAN"};
	return state;
}

const UString RESCUE_TYPE = "VEHICLETYPE_RESCUE_TRANSPORT";
const UString OWNER = "ORG_GENERAL_METRO";

StateRef<Building> buildingOf(GameState &state, const UString &org)
{
	for (auto &b : state.current_city->buildings)
	{
		if (b->owner.id == org)
		{
			return b;
		}
	}
	return {};
}

bool recovering(const Vehicle &rescuer, const sp<Vehicle> &target)
{
	for (auto &m : rescuer.missions)
	{
		if (m.type == VehicleMission::MissionType::RecoverVehicle && m.targetVehicle == target)
		{
			return true;
		}
	}
	return false;
}

// With towing on, one idle rescue craft goes to the organisation's own crashed vehicle, and a
// second one does not chase the same wreck
void checkDispatch()
{
	auto state = prepare();
	config().set(Options::optionRescueWreckTowing.getKey(), true);
	StateRef<Organisation> org = {state.get(), OWNER};
	auto home = buildingOf(*state, OWNER);
	check((bool)home, "a building of the organisation");
	// Every other rescue craft busy
	for (auto &v : state->vehicles)
	{
		if (v.second->type->canRescueCrashed && v.second->missions.empty())
		{
			v.second->addMission(*state, VehicleMission::snooze(*state, *v.second, 1000000));
		}
	}
	auto first = state->current_city->placeVehicle(*state, {state.get(), RESCUE_TYPE}, org, home);
	auto second = state->current_city->placeVehicle(*state, {state.get(), RESCUE_TYPE}, org, home);
	first->homeBuilding = home;
	second->homeBuilding = home;
	first->clearMissions(*state, true);
	second->clearMissions(*state, true);
	auto wreck =
	    state->current_city->placeVehicle(*state, {state.get(), "VEHICLETYPE_POLICE_HOVERCAR"}, org,
	                                      Vec3<float>{60.5f, 60.5f, 2.5f}, 0.0f);
	wreck->homeBuilding = home;
	wreck->crashed = true;
	org->updateMissions(*state);
	check(recovering(*first, wreck) != recovering(*second, wreck),
	      "one rescue craft, and only one, goes to the wreck");
	config().set(Options::optionRescueWreckTowing.getKey(), false);
}

double secondsPerRound(GameState &state, int rounds)
{
	const auto start = std::chrono::steady_clock::now();
	for (int i = 0; i < rounds; i++)
	{
		for (auto &o : state.organisations)
		{
			o.second->updateMissions(state);
		}
	}
	return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() / rounds;
}

// With many idle rescue craft parked and nothing crashed, a round over the organisations costs
// about as much as with none
void checkCost()
{
	auto state = prepare();
	StateRef<Organisation> org = {state.get(), OWNER};
	auto home = buildingOf(*state, OWNER);
	std::vector<sp<Vehicle>> parked;
	for (int i = 0; i < 150; i++)
	{
		auto v = state->current_city->placeVehicle(*state, {state.get(), RESCUE_TYPE}, org, home);
		v->homeBuilding = home;
		v->clearMissions(*state, true);
		parked.push_back(v);
	}
	for (auto &v : state->vehicles)
	{
		if (v.second->crashed || v.second->sliding || v.second->falling)
		{
			v.second->crashed = v.second->sliding = v.second->falling = false;
		}
	}
	const int rounds = 300;
	// Every rescue craft busy, then the 150 parked ones idle
	for (auto &v : state->vehicles)
	{
		if (v.second->type->canRescueCrashed)
		{
			v.second->addMission(*state, VehicleMission::snooze(*state, *v.second, 1000000));
		}
	}
	const double busy = secondsPerRound(*state, rounds);
	for (auto &v : parked)
	{
		v->clearMissions(*state, true);
	}
	const double idle = secondsPerRound(*state, rounds);
	LogWarning("{0} vehicles: {1} ms a round with 150 idle rescue craft, {2} ms with none",
	           state->vehicles.size(), idle * 1000, busy * 1000);
	check(idle < busy * 5 + 0.00002,
	      format("idle rescue craft cost little with nothing crashed ({0} ms against {1} ms)",
	             idle * 1000, busy * 1000));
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

	checkDispatch();
	checkCost();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_rescue_dispatch passed");
	return EXIT_SUCCESS;
}
