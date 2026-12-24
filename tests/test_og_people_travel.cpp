// People walk the tubes first and call a Transtellar taxi only when no tube leads there
// (doc/city-rules-spec.md 10)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/agentmission.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/agenttype.h"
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
	auto path =
	    map.findShortestPath(from->crewQuarters, to->crewQuarters, 2000, AgentTileHelper{map});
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

// A start building with a landing pad and a road, one building reached by tube and one by road only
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
			bool tube = tubePath(state, s, b);
			if (tube && !byTube)
			{
				byTube = b;
			}
			if (!tube && !byRoad && roadPath(s, b))
			{
				byRoad = b;
			}
			if (byTube && byRoad)
			{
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

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_people_travel passed");
	return EXIT_SUCCESS;
}
