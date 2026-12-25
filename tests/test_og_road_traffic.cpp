// Road traffic (doc/city-rules-spec.md 15): a road vehicle does not drive through the one ahead
// of it going the same way. It goes no faster than a vehicle in the next tile, creeps up behind
// a stopped one and waits at the edge of its tile; vehicles going the other way do not stop it.
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/city.h"
#include "game/state/city/scenery.h"
#include "game/state/city/vehicle.h"
#include "game/state/city/vehiclemission.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/scenerytiletype.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/shared/organisation.h"
#include "game/state/tilemap/tile.h"
#include "game/state/tilemap/tilemap.h"
#include "game/state/tilemap/tileobject.h"
#include "library/strings_format.h"
#include <cmath>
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

constexpr int STRETCH = 12;
const float FACING_EAST = (float)M_PI / 2.0f;
const float FACING_WEST = 3.0f * (float)M_PI / 2.0f;

sp<GameState> newGame()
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

// A straight road running east, STRETCH tiles long, with no junction and nothing on it
bool findStretch(GameState &state, Vec3<int> &start)
{
	auto &map = *state.current_city->map;
	GroundVehicleTileHelper helper{map, VehicleType::Type::Road};
	for (int z = 0; z < map.size.z; z++)
	{
		for (int y = 1; y < map.size.y - 1; y++)
		{
			for (int x = 1; x + STRETCH < map.size.x - 1; x++)
			{
				bool good = true;
				for (int i = 0; i < STRETCH && good; i++)
				{
					auto tile = map.getTile(x + i, y, z);
					auto scenery = tile->presentScenery;
					good = scenery && scenery->type->tile_type == SceneryTileType::TileType::Road &&
					       scenery->type->road_type == SceneryTileType::RoadType::StraightBend &&
					       !scenery->type->isHill;
					for (auto &object : tile->ownedObjects)
					{
						good = good && object->getType() != TileObject::Type::Vehicle;
					}
					if (good && i + 1 < STRETCH)
					{
						good = helper.canEnterTile(tile, map.getTile(x + i + 1, y, z)) &&
						       helper.canEnterTile(map.getTile(x + i + 1, y, z), tile);
					}
				}
				if (good)
				{
					start = {x, y, z};
					return true;
				}
			}
		}
	}
	return false;
}

sp<Vehicle> placeCar(GameState &state, Vec3<int> tile, float facing)
{
	auto &map = *state.current_city->map;
	StateRef<Organisation> megapol = {&state, "ORG_MEGAPOL"};
	return state.current_city->placeVehicle(state, {&state, "VEHICLETYPE_POLICE_CAR"}, megapol,
	                                        map.getTile(tile)->getRestingPosition(), facing);
}

void drive(GameState &state, Vehicle &v, Vec3<int> to)
{
	v.setMission(state, VehicleMission::gotoLocation(state, v, to));
}

void checkFollowing()
{
	auto state = newGame();
	Vec3<int> s;
	const bool found = findStretch(*state, s);
	check(found, "a straight stretch of road");
	if (!found)
	{
		return;
	}
	LogInfo("Stretch from {0}", s);
	const Vec3<int> east = {1, 0, 0};

	// A slow car ahead and a faster one behind, both going east
	auto leader = placeCar(*state, s + east * 3, FACING_EAST);
	auto follower = placeCar(*state, s, FACING_EAST);
	drive(*state, *leader, s + east * (STRETCH - 1));
	drive(*state, *follower, s + east * (STRETCH - 2));
	check(follower->getSpeed() > 3, "the follower is faster than the leader");

	float closest = 100.0f;
	bool passed = false;
	bool slowed = false;
	for (int tick = 0; tick < 60 * TICKS_PER_SECOND; tick += 4)
	{
		leader->wantedSpeed = 2;
		leader->update(*state, 4);
		follower->update(*state, 4);
		const float gap = leader->position.x - follower->position.x;
		const bool leaderGoing = leader->position != leader->goalPosition;
		if (leaderGoing)
		{
			closest = std::min(closest, gap);
			passed = passed || gap < 0.0f;
			slowed = slowed || follower->trafficSpeedCap >= 0;
		}
	}
	LogInfo("Closest gap {0}; leader at {1}, follower at {2}", closest, leader->position,
	        follower->position);
	check(slowed, "the follower is held back by the leader");
	check(!passed, "the follower never passes the leader");
	check(closest >= 0.45f, "the follower keeps out of the leader's way");
	check(std::floor(leader->position.x) == s.x + STRETCH - 1, "the leader arrives");
	check(std::floor(follower->position.x) == s.x + STRETCH - 2, "the follower arrives");
}

// A car stopped on its way east, `through` of the way into its tile, and one coming up behind
// it: beyond 18/32 of a tile ahead the follower creeps into the car's tile and stops behind it,
// nearer it waits in the tile before
void checkWaiting(float through, bool sameTile)
{
	auto state = newGame();
	Vec3<int> s;
	const bool found = findStretch(*state, s);
	check(found, "a straight stretch of road");
	if (!found)
	{
		return;
	}
	const Vec3<int> east = {1, 0, 0};

	auto stopped = placeCar(*state, s + east * 4, FACING_EAST);
	drive(*state, *stopped, s + east * (STRETCH - 1));
	const float stopAt = s.x + 5 + through;
	for (int tick = 0; tick < 60 * TICKS_PER_SECOND && stopped->position.x < stopAt; tick++)
	{
		stopped->update(*state, 1);
	}
	stopped->currentSpeed = 0;
	const int stoppedTile = (int)std::floor(stopped->position.x);
	check(stoppedTile == s.x + 5 && stopped->position.x - stoppedTile < through + 0.1f,
	      format("the car stops {0} into its tile", through));
	auto follower = placeCar(*state, s, FACING_EAST);
	drive(*state, *follower, s + east * (STRETCH - 1));
	for (int tick = 0; tick < 60 * TICKS_PER_SECOND; tick += 4)
	{
		follower->update(*state, 4);
	}
	LogInfo("Stopped car at {0}, follower at {1}", stopped->position, follower->position);
	check(follower->currentSpeed == 0, "the follower stops");
	check(stopped->position.x - follower->position.x >= 0.45f,
	      "the follower stops short of the stopped car");
	if (sameTile)
	{
		check((int)std::floor(follower->position.x) == stoppedTile,
		      "the follower creeps into the stopped car's tile");
	}
	else
	{
		check((int)std::floor(follower->position.x) == stoppedTile - 1 &&
		          follower->trafficStopAtEdge,
		      "the follower waits in the tile before");
		check(follower->position.x >= stoppedTile - 0.5f, "the follower comes up to the edge");
	}

	// Once the car ahead moves on, the follower goes again
	for (int tick = 0; tick < 60 * TICKS_PER_SECOND; tick += 4)
	{
		stopped->update(*state, 4);
		follower->update(*state, 4);
	}
	check(std::floor(follower->position.x) >= stoppedTile + 2, "the follower moves on");
}

void checkOncoming()
{
	auto state = newGame();
	Vec3<int> s;
	const bool found = findStretch(*state, s);
	check(found, "a straight stretch of road");
	if (!found)
	{
		return;
	}
	const Vec3<int> east = {1, 0, 0};

	// Two cars meeting head on: the other way is the other side of the road
	auto eastbound = placeCar(*state, s, FACING_EAST);
	auto westbound = placeCar(*state, s + east * (STRETCH - 1), FACING_WEST);
	drive(*state, *eastbound, s + east * (STRETCH - 1));
	drive(*state, *westbound, s);
	bool held = false;
	for (int tick = 0; tick < 60 * TICKS_PER_SECOND; tick += 4)
	{
		eastbound->update(*state, 4);
		westbound->update(*state, 4);
		held = held || eastbound->trafficSpeedCap >= 0 || westbound->trafficSpeedCap >= 0;
	}
	check(!held, "vehicles going the other way do not hold each other back");
	check(std::floor(eastbound->position.x) == s.x + STRETCH - 1, "the eastbound car arrives");
	check(std::floor(westbound->position.x) == s.x, "the westbound car arrives");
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
	config().set("OpenApoc.NewFeature.SeedRng", false);

	checkFollowing();
	checkWaiting(0.75f, true);
	checkWaiting(0.2f, false);
	checkOncoming();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_road_traffic passed");
	return EXIT_SUCCESS;
}
