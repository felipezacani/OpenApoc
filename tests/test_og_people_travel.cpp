// People walk the tubes first and call a Transtellar taxi only when no tube leads there
// (doc/city-rules-spec.md 10)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/agentmission.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/scenery.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/city/scenerytiletype.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
#include "game/state/tilemap/tilemap.h"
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

sp<GameState> load()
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

bool tubePath(GameState &state, StateRef<Building> from, StateRef<Building> to)
{
	auto &map = *from->city->map;
	auto path = map.findShortestPath(from->crewQuarters, to->crewQuarters,
	                                 map.size.x * map.size.y * map.size.z, AgentTileHelper{map});
	return !path.empty() && path.back() == to->crewQuarters;
}

bool roadPath(StateRef<Building> from, StateRef<Building> to)
{
	if (from->carEntranceLocation.x < 0 || to->carEntranceLocation.x < 0)
	{
		return false;
	}
	auto &city = from->city;
	auto path =
	    city->findShortestPath(from->carEntranceLocation, to->carEntranceLocation,
	                           GroundVehicleTileHelper{*city->map, VehicleType::Type::Road});
	return !path.empty() && path.back() == to->carEntranceLocation;
}

// A start building with a landing pad and a road, one building reached by tube and one reached
// by road whose tube route is taken away (the human city's tubes join every building), by
// recording "no route" in the route cache
bool pickBuildings(GameState &state, StateRef<Building> &start, StateRef<Building> &byTube,
                   StateRef<Building> &byRoad)
{
	for (auto &s : state.current_city->buildings)
	{
		if (s->landingPadLocations.empty() || s->carEntranceLocation.x < 0)
		{
			continue;
		}
		byTube.clear();
		byRoad.clear();
		for (auto &b : state.current_city->buildings)
		{
			if (b == s)
			{
				continue;
			}
			if (!byTube && tubePath(state, s, b))
			{
				byTube = b;
			}
			else if (!byRoad && roadPath(s, b))
			{
				byRoad = b;
			}
			if (byTube && byRoad)
			{
				auto &map = *state.current_city->map;
				map.agentPathCache[s->crewQuarters * map.size + byRoad->crewQuarters] = {};
				start = s;
				return true;
			}
		}
	}
	return false;
}

std::vector<sp<Agent>> staff(GameState &state, bool soldiers)
{
	std::vector<sp<Agent>> list;
	for (auto &a : state.agents)
	{
		if (a.second->owner == state.getPlayer() &&
		    (a.second->type->role == AgentType::Role::Soldier) == soldiers)
		{
			list.push_back(a.second);
		}
	}
	return list;
}

void placeIn(GameState &state, sp<Agent> a, StateRef<Building> b)
{
	a->missions.clear();
	a->homeBuilding = b;
	if (a->currentBuilding)
	{
		a->currentBuilding->currentAgents.erase({&state, a});
		a->currentBuilding.clear();
	}
	a->enterBuilding(state, b);
}

void setRelations(GameState &state, float transtellarToPlayer, float playerToTranstellar)
{
	StateRef<Organisation> transtellar = {&state, "ORG_TRANSTELLAR"};
	transtellar->current_relations[state.getPlayer()] = transtellarToPlayer;
	state.getPlayer()->current_relations[transtellar] = playerToTranstellar;
}

bool waitsForTaxi(const sp<Agent> &a)
{
	return !a->missions.empty() &&
	       a->missions.front().type == AgentMission::MissionType::AwaitPickup;
}

void checkTravel()
{
	auto state = load();
	StateRef<Building> start, byTube, byRoad;
	if (!pickBuildings(*state, start, byTube, byRoad))
	{
		check(false, "found buildings for the test");
		return;
	}
	auto scientists = staff(*state, false);
	auto soldiers = staff(*state, true);
	check(scientists.size() >= 3 && !soldiers.empty(), "enough staff");
	if (scientists.size() < 3 || soldiers.empty())
	{
		return;
	}
	setRelations(*state, 0.0f, 0.0f);

	// A tube leads there: everyone walks
	auto walker = scientists[0];
	placeIn(*state, walker, start);
	walker->setMission(*state, AgentMission::gotoBuilding(*state, *walker, byTube));
	check(!walker->currentBuilding && !waitsForTaxi(walker) && !walker->currentVehicle,
	      "a scientist walks when a tube leads there");

	// No tube: a taxi, one Autotaxi for each agent
	auto rider = scientists[1];
	auto second = scientists[2];
	placeIn(*state, rider, start);
	placeIn(*state, second, start);
	rider->setMission(*state, AgentMission::gotoBuilding(*state, *rider, byRoad));
	second->setMission(*state, AgentMission::gotoBuilding(*state, *second, byRoad));
	check(waitsForTaxi(rider) && rider->currentBuilding == start,
	      "with no tube the agent waits for a taxi in the building");
	rider->updateEachSecond(*state);
	second->updateEachSecond(*state);
	check(rider->currentVehicle && rider->currentVehicle->type.id == "VEHICLETYPE_AUTOTAXI" &&
	          rider->currentVehicle->owner.id == "ORG_TRANSTELLAR",
	      "a Transtellar Autotaxi comes");
	check(second->currentVehicle && second->currentVehicle != rider->currentVehicle,
	      "each agent gets its own taxi");

	// Rank 6: an Airtaxi
	auto commander = soldiers[0];
	placeIn(*state, commander, start);
	commander->rank = Rank::Commander;
	commander->setMission(*state, AgentMission::gotoBuilding(*state, *commander, byRoad));
	commander->updateEachSecond(*state);
	check(commander->currentVehicle && commander->currentVehicle->type.id == "VEHICLETYPE_AIRTAXI",
	      "a Commander gets an Airtaxi");

	// A taxi destroyed with an agent aboard kills the agent
	if (commander->currentVehicle)
	{
		commander->currentVehicle->die(*state, true);
		check(commander->isDead(), "an agent aboard a destroyed taxi dies");
	}

	// The taxi takes the agent there (home there, so that it stays)
	rider->homeBuilding = byRoad;
	for (int i = 0; i < 4 * 3600 && rider->currentBuilding != byRoad; i++)
	{
		state->update(TICKS_PER_SECOND);
	}
	check(rider->currentBuilding == byRoad && !rider->currentVehicle,
	      "the taxi brings the agent there");
}

// Transtellar refuses when hostile either way (relation -50 or less)
void checkRefusal()
{
	struct Case
	{
		float transtellarToPlayer;
		float playerToTranstellar;
		bool taxi;
	};
	const Case cases[] = {{-50.0f, 0.0f, false}, {0.0f, -50.0f, false}, {-49.0f, -49.0f, true}};
	for (auto &c : cases)
	{
		auto state = load();
		StateRef<Building> start, byTube, byRoad;
		if (!pickBuildings(*state, start, byTube, byRoad))
		{
			check(false, "found buildings for the test");
			return;
		}
		auto a = staff(*state, false).front();
		placeIn(*state, a, start);
		// Home where no tube leads, so the automatic return is tested too
		a->homeBuilding = byRoad;
		setRelations(*state, c.transtellarToPlayer, c.playerToTranstellar);
		a->setMission(*state, AgentMission::gotoBuilding(*state, *a, byRoad));
		a->updateEachSecond(*state);
		check(
		    (bool)a->currentVehicle == c.taxi,
		    format("taxi with relations {0} / {1}", c.transtellarToPlayer, c.playerToTranstellar));
		if (!c.taxi)
		{
			a->popFinishedMissions(*state);
			check(a->missions.empty() && a->currentBuilding == start,
			      "refused, the agent stays where it is");
			a->updateEachSecond(*state);
			check(a->missions.empty(), "and does not try again");
		}
	}
}

// Leaves no route from where the agent stands to the target
void noRoute(GameState &state, const sp<Agent> &a, StateRef<Building> target)
{
	auto &map = *state.current_city->map;
	map.agentPathCache[(Vec3<int>)a->position * map.size + target->crewQuarters] = {};
}

// A tube tile in the field, inside some building's footprint or outside every one
bool tubeTile(GameState &state, bool inFootprint, Vec3<int> &tile, StateRef<Building> &holder)
{
	for (auto &sc : state.current_city->scenery)
	{
		if (!sc->tileObject || sc->type->tile_type != SceneryTileType::TileType::PeopleTube)
		{
			continue;
		}
		const Vec3<int> pos = sc->currentPosition;
		holder.clear();
		for (auto &b : state.current_city->buildings)
		{
			if (b->bounds.within(Vec2<int>{pos.x, pos.y}))
			{
				holder = b;
				break;
			}
		}
		if ((bool)holder == inFootprint)
		{
			tile = pos;
			return true;
		}
	}
	return false;
}

// Stopped in the tubes with no way on: into the building whose footprint holds the agent and a
// taxi from there, or, outside every footprint, it stays; the top speed brings everyone there
void checkLeftovers()
{
	auto state = load();
	StateRef<Building> start, byTube, byRoad;
	if (!pickBuildings(*state, start, byTube, byRoad))
	{
		check(false, "found buildings for the test");
		return;
	}
	setRelations(*state, 0.0f, 0.0f);
	auto scientists = staff(*state, false);

	// Inside a footprint: enters that building and waits for a taxi
	Vec3<int> tile;
	StateRef<Building> holder;
	check(tubeTile(*state, true, tile, holder), "a tube tile under a building");
	auto a = scientists[0];
	placeIn(*state, a, start);
	a->homeBuilding = byRoad;
	a->leaveBuilding(*state, Vec3<float>{tile} + Vec3<float>{0.5f, 0.5f, 0.5f});
	StateRef<Building> target = holder == byRoad ? byTube : byRoad;
	noRoute(*state, a, target);
	a->setMission(*state, AgentMission::gotoBuilding(*state, *a, target));
	check(a->currentBuilding == holder && waitsForTaxi(a),
	      "stopped under a building: in that building, waiting for a taxi");

	// Outside every footprint: stays where it is, still on its way
	StateRef<Building> none;
	check(tubeTile(*state, false, tile, none), "a tube tile under no building");
	auto b = scientists[1];
	placeIn(*state, b, start);
	b->homeBuilding = byRoad;
	b->leaveBuilding(*state, Vec3<float>{tile} + Vec3<float>{0.5f, 0.5f, 0.5f});
	noRoute(*state, b, byRoad);
	b->setMission(*state, AgentMission::gotoBuilding(*state, *b, byRoad));
	const auto stuckAt = b->position;
	for (int i = 0; i < 10; i++)
	{
		b->update(*state, TICKS_PER_SECOND);
	}
	check(!b->currentBuilding && b->position == stuckAt && !b->missions.empty() &&
	          b->missions.front().stuck,
	      "stopped under no building: stays there");

	// A walker on its way
	auto c = scientists[2];
	placeIn(*state, c, start);
	c->homeBuilding = byTube;
	c->setMission(*state, AgentMission::gotoBuilding(*state, *c, byTube));
	check(!c->currentBuilding, "the walker is on its way");

	// The top speed brings the walker and the stuck agent in at once
	check(state->canTurbo(), "the top speed is available");
	state->updateTurbo();
	check(b->currentBuilding == byRoad, "the top speed brings the stuck agent there");
	check(c->currentBuilding == byTube, "the top speed brings the walker there");
}

// No step limit on the tube route: a long route the old 2000-step search missed is walked
void checkLongRoute()
{
	auto state = load();
	auto &map = *state->current_city->map;
	StateRef<Building> from, to;
	for (auto &s : state->current_city->buildings)
	{
		for (auto &b : state->current_city->buildings)
		{
			if (b == s)
			{
				continue;
			}
			auto shortSearch =
			    map.findShortestPath(s->crewQuarters, b->crewQuarters, 2000, AgentTileHelper{map});
			if ((shortSearch.empty() || shortSearch.back() != b->crewQuarters) &&
			    tubePath(*state, s, b))
			{
				from = s;
				to = b;
				break;
			}
		}
		if (from)
		{
			break;
		}
	}
	check((bool)from, "a pair of buildings beyond 2000 search steps");
	if (!from)
	{
		return;
	}
	auto a = staff(*state, false).front();
	placeIn(*state, a, from);
	a->setMission(*state, AgentMission::gotoBuilding(*state, *a, to));
	check(!a->currentBuilding && !waitsForTaxi(a), "the long route is walked");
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

	checkTravel();
	checkRefusal();
	checkLeftovers();
	checkLongRoute();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_people_travel passed");
	return EXIT_SUCCESS;
}
