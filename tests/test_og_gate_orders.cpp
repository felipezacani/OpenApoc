// City vehicle orders that used to crash or stick (doc/end-to-end-gaps.md): orders given to a
// craft inside a dimension gate wait until it comes out (R2 and R3: they crashed, no tile object,
// or left the craft in the gate for ever); a road route from or to a tile off the road network
// finds no road (R4: it indexed the road segments with -1)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/city/vehiclemission.h"
#include "game/state/gamestate.h"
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
	state->current_city = {state.get(), "CITYMAP_ALIEN"};
	return state;
}

// A craft that has just gone through a gate into the alien dimension, as the gate mission leaves
// it, then given an order
void checkOrder(const UString &order)
{
	auto state = prepare();
	auto base = state->player_bases.begin()->second;
	auto human = state->cities["CITYMAP_HUMAN"];
	auto alien = state->cities["CITYMAP_ALIEN"];
	auto craft = human->placeVehicle(*state, {state.get(), "VEHICLETYPE_RETALIATOR"},
	                                 state->getPlayer(), base->building);
	craft->homeBuilding = base->building;
	craft->leaveBuilding(*state, craft->position);
	craft->enterDimensionGate(*state);
	craft->city = {state.get(), alien};
	craft->addMission(
	    *state, VehicleMission::arriveFromDimensionGate(*state, *craft, TICKS_PER_SECOND), true);
	check(craft->betweenDimensions && !craft->tileObject, order + ": the craft is in the gate");

	StateRef<Building> target;
	for (auto &b : alien->buildings)
	{
		target = b;
		break;
	}
	if (order == "building")
	{
		craft->setMission(*state, VehicleMission::gotoBuilding(*state, *craft, target));
	}
	else if (order == "home")
	{
		craft->setMission(*state, VehicleMission::gotoBuilding(*state, *craft));
	}
	else
	{
		craft->setMission(*state, VehicleMission::gotoLocation(*state, *craft, {50, 50, 5}));
	}
	check(craft->missions.size() == 2 &&
	          craft->missions.front().type == VehicleMission::MissionType::ArriveFromDimensionGate,
	      order + ": the order waits behind the arrival");

	for (int i = 0; i < 40 && craft->betweenDimensions; i++)
	{
		state->update(TICKS_PER_SECOND / 4);
	}
	check(!craft->betweenDimensions && craft->tileObject, order + ": the craft comes out");
	check(!craft->missions.empty() &&
	          craft->missions.front().type != VehicleMission::MissionType::ArriveFromDimensionGate,
	      order + ": the craft carries out the order");
}

void checkOffRoad()
{
	auto state = prepare();
	auto human = state->cities["CITYMAP_HUMAN"];
	auto &map = *human->map;
	Vec3<int> road = {-1, -1, -1}, offRoad = {-1, -1, -1};
	for (int i = 0; i < (int)human->tileToRoadSegmentMap.size(); i++)
	{
		const Vec3<int> p = {i % map.size.x, (i / map.size.x) % map.size.y,
		                     i / (map.size.x * map.size.y)};
		auto &target = human->tileToRoadSegmentMap[i] >= 0 ? road : offRoad;
		if (target.x < 0)
		{
			target = p;
		}
	}
	check(road.x >= 0 && offRoad.x >= 0, "the city has road and off-road tiles");
	GroundVehicleTileHelper helper(map, VehicleType::Type::Road);
	auto path = human->findShortestPath(offRoad, road, helper);
	check(path.size() == 1 && path.front() == offRoad, "no road from a tile off the road network");
	path = human->findShortestPath(road, offRoad, helper);
	check(path.size() == 1 && path.front() == road, "no road to a tile off the road network");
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
		std::cerr << "Must provide common and gamestate\n";
		return EXIT_FAILURE;
	}
	Framework fw("OpenApoc", false);
	for (auto order : {"building", "home", "location"})
	{
		checkOrder(order);
	}
	checkOffRoad();
	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_gate_orders passed");
	return EXIT_SUCCESS;
}
