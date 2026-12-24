// Dimension gate rules of the original (doc/city-rules-spec.md 11)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/research.h"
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

// Arrives through a gate into the given city
void arrive(GameState &state, sp<Vehicle> v, StateRef<City> city)
{
	v->missions.clear();
	v->enterDimensionGate(state);
	v->city = city;
	v->addMission(state, VehicleMission::arriveFromDimensionGate(state, *v, 0));
}

bool goingTo(sp<Vehicle> v, StateRef<Building> b)
{
	for (auto &m : v->missions)
	{
		if (m.type == VehicleMission::MissionType::GotoBuilding && m.targetBuilding == b)
		{
			return true;
		}
	}
	return false;
}

// The player's craft goes home in the human city and to the building open to a raid in the
// alien dimension
void checkArrival()
{
	auto state = prepare();
	StateRef<City> human = {state.get(), "CITYMAP_HUMAN"};
	StateRef<City> alien = {state.get(), "CITYMAP_ALIEN"};
	auto base = state->player_bases.begin()->second;
	auto gate = human->portals.front()->position;
	auto hawk = human->placeVehicle(*state, {state.get(), "VEHICLETYPE_HAWK_AIR_WARRIOR"},
	                                state->getPlayer(), gate, 0.0f);
	hawk->homeBuilding = base->building;

	check(!VehicleMission::nextRaidableAlienBuilding(*alien), "nothing open at the start");
	arrive(*state, hawk, alien);
	bool shortMove = false;
	for (auto &m : hawk->missions)
	{
		shortMove = shortMove || (m.type == VehicleMission::MissionType::GotoLocation &&
		                          std::abs(m.targetLocation.x - (int)hawk->position.x) <= 5 &&
		                          std::abs(m.targetLocation.y - (int)hawk->position.y) <= 5);
	}
	check(shortMove, "nothing open: a move within 5 tiles");

	StateRef<ResearchTopic>{state.get(), "RESEARCH_ALIEN_BUILDING_0"}->forceComplete();
	arrive(*state, hawk, alien);
	check(goingTo(hawk, {state.get(), "BUILDING_SLEEPING_CHAMBER"}), "to the Sleeping Chamber");

	StateRef<ResearchTopic>{state.get(), "RESEARCH_UNLOCK_ALIEN_BUILDING_1"}->forceComplete();
	StateRef<ResearchTopic>{state.get(), "RESEARCH_ALIEN_BUILDING_1"}->forceComplete();
	check(VehicleMission::nextRaidableAlienBuilding(*alien).id == "BUILDING_FOOD_CHAMBER",
	      "the won Sleeping Chamber is skipped");

	arrive(*state, hawk, human);
	check(goingTo(hawk, base->building), "home in the human city");
}

// Gates are placed anywhere on the map and moved within a spread that grows by the week
void checkPlacement()
{
	auto state = prepare();
	auto &city = state->current_city;
	int lowZ = 0, westHalf = 0, eastHalf = 0;
	for (int run = 0; run < 60; run++)
	{
		for (auto &p : city->portals)
		{
			p->remove(*state);
		}
		city->portals.clear();
		city->generatePortals(*state);
		check(city->portals.size() == 3, "three gates");
		for (auto &p : city->portals)
		{
			const Vec3<int> pos = p->position;
			check(pos.x >= 20 && pos.x <= 117 && pos.y >= 20 && pos.y <= 117, "inside the map");
			check(pos.z >= 3 && pos.z <= 8, "levels 2 to 7 of the original");
			check(city->canPlacePortal(pos), "a free box");
			lowZ += pos.z == 3 ? 1 : 0;
			westHalf += pos.x < 45 ? 1 : 0;
			eastHalf += pos.x > 92 ? 1 : 0;
		}
	}
	check(lowZ > 0, "the lowest level is used");
	check(westHalf > 10 && eastHalf > 10, "spread evenly, not around the centre");

	// A move at week w stays within 2w + 15 tiles and no more than 10 tiles outside the map
	const int week = state->gameTime.getWeek();
	for (int run = 0; run < 60; run++)
	{
		std::vector<Vec3<int>> before;
		for (auto &p : city->portals)
		{
			before.push_back(p->position);
		}
		city->generatePortals(*state);
		check(city->portals.size() == 3, "still three gates");
		int i = 0;
		for (auto &p : city->portals)
		{
			const Vec3<int> pos = p->position;
			check(std::abs(pos.x - before[i].x) <= 2 * week + 15 &&
			          std::abs(pos.y - before[i].y) <= 2 * week + 15,
			      "within the week's spread");
			check(pos.x >= 10 && pos.x <= 130 && pos.y >= 10 && pos.y <= 130,
			      "at most 10 tiles outside the map");
			check(pos == before[i] || (pos.z >= 3 && pos.z <= 9), "levels 2 to 8 of the original");
			i++;
		}
	}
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
	checkArrival();
	checkPlacement();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_gate_rules passed");
	return EXIT_SUCCESS;
}
