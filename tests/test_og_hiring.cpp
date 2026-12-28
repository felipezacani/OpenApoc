// Hiring and people killed by destroyed city tiles, as in the original
// (doc/hiring-and-ufo-recovery-spec.md A1, B4, D10a):
// - a recruit is put in a taxi at once while Transtellar serves X-COM, and walks when it does not;
// - everyone inside a building dies when its road-terminal tile is destroyed (not people in a
//   craft there), and a building with no road terminal loses nobody;
// - a walker dies when the tile it is on or stepping into is destroyed, and never later for
//   standing where a tile is missing.
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/agentmission.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/scenery.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/gametime.h"
#include "game/state/rules/agenttype.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
#include "game/state/tilemap/tilemap.h"
#include "game/state/tilemap/tileobject_scenery.h"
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
	// A fixed seed: with one from the clock, a few new games have no applicants
	state->rng.seed(3005);
	state->startGame();
	state->initState();
	state->fillPlayerStartingProperty();
	state->fillOrgStartingProperty();
	return state;
}

void setTranstellar(GameState &state, float relation)
{
	StateRef<Organisation> transtellar = {&state, "ORG_TRANSTELLAR"};
	transtellar->current_relations[state.getPlayer()] = relation;
	state.getPlayer()->current_relations[transtellar] = relation;
}

// Applicants inside a building; scientists only unless told otherwise
std::vector<StateRef<Agent>> applicants(GameState &state, bool soldiers = false)
{
	std::vector<StateRef<Agent>> list;
	for (auto &[id, a] : state.agents)
	{
		if (a->owner != state.getPlayer() && !a->isDead() && a->currentBuilding &&
		    (soldiers || a->type->role != AgentType::Role::Soldier))
		{
			list.push_back({&state, id});
		}
	}
	return list;
}

sp<Scenery> sceneryAt(GameState &state, const Vec3<int> &tile)
{
	for (auto &s : state.current_city->scenery)
	{
		if (s->initialPosition == tile && s->tileObject)
		{
			return s;
		}
	}
	return nullptr;
}

void checkHiring()
{
	auto state = load();
	auto base = state->player_bases.begin()->second;
	auto list = applicants(*state);
	check(!list.empty(), "applicants at a new game");
	int inTaxi = 0;
	for (auto &a : list)
	{
		a->hire(*state, base->building);
		if (a->currentVehicle)
		{
			inTaxi++;
			check(a->currentVehicle->owner.id == "ORG_TRANSTELLAR", "the taxi is Transtellar's");
		}
	}
	check(inTaxi > 0,
	      format("recruits leave in a taxi at once ({0} of {1})", inTaxi, (int)list.size()));
	// They arrive, and the arrival is announced (the flag is cleared by the announcement)
	const uint64_t end = state->gameTime.getTicks() + 2 * TICKS_PER_HOUR;
	while (state->gameTime.getTicks() < end)
	{
		state->update(6);
	}
	for (auto &a : list)
	{
		check(a->currentBuilding == base->building,
		      format("{0} reached the base within two hours", a->name));
		check(!a->recentlyHired, format("{0}'s arrival was announced", a->name));
	}

	// With Transtellar hostile, the recruit walks
	auto state2 = load();
	auto base2 = state2->player_bases.begin()->second;
	setTranstellar(*state2, -100.0f);
	auto list2 = applicants(*state2);
	if (!list2.empty())
	{
		auto a = list2.front();
		a->hire(*state2, base2->building);
		check(!a->currentVehicle, "no taxi while Transtellar is hostile");
		check(!a->missions.empty() &&
		          a->missions.front().type == AgentMission::MissionType::GotoBuilding,
		      "the recruit walks instead");
	}
}

void checkBuildingDeaths()
{
	auto state = load();
	auto base = state->player_bases.begin()->second;
	auto building = base->building;
	check(building->carEntranceLocation.x >= 0, "the base has a road terminal");
	int inside = 0;
	for (auto &a : building->currentAgents)
	{
		inside += a->isDead() ? 0 : 1;
	}
	check(inside > 0, "people inside the base");
	// People aboard a craft parked there
	int aboard = 0;
	for (auto &[id, v] : state->vehicles)
	{
		if (v->currentBuilding == building)
		{
			aboard += (int)v->currentAgents.size();
		}
	}
	auto terminal = sceneryAt(*state, building->crewQuarters);
	check(!!terminal, "the base's road-terminal tile");
	// Another tile of the building first: nobody dies
	for (auto &s : state->current_city->scenery)
	{
		if (s->building == building && s->tileObject && s->initialPosition.z > 1 &&
		    s->initialPosition != building->crewQuarters)
		{
			s->die(*state);
			break;
		}
	}
	int survivors = 0;
	for (auto &a : building->currentAgents)
	{
		survivors += a->isDead() ? 0 : 1;
	}
	check(survivors == inside, "another tile of the building kills nobody");
	if (terminal)
	{
		terminal->die(*state);
	}
	int alive = 0;
	for (auto &[id, a] : state->agents)
	{
		if (!a->isDead() && a->currentBuilding == building)
		{
			alive++;
		}
	}
	check(alive == 0, format("{0} of {1} people inside survived the road terminal", alive, inside));
	int stillAboard = 0;
	for (auto &[id, v] : state->vehicles)
	{
		if (v->currentBuilding == building)
		{
			for (auto &a : v->currentAgents)
			{
				stillAboard += a->isDead() ? 0 : 1;
			}
		}
	}
	check(stillAboard == aboard, "people aboard a craft there survive");

	// A building with no road terminal keeps its people off the map (only the alien dimension's
	// buildings have none)
	bool tested = false;
	for (auto &[cityId, city] : state->cities)
	{
		for (auto &b : city->buildings)
		{
			auto list = applicants(*state);
			if (tested || b->carEntranceLocation.x >= 0 || list.empty())
			{
				continue;
			}
			auto a = list.front();
			a->city = {state.get(), cityId};
			a->enterBuilding(*state, b);
			city->killPeopleAt(*state, b->crewQuarters);
			check(!a->isDead(), "a building with no road terminal loses nobody");
			tested = true;
		}
	}
	check(tested, "a building with no road terminal");
}

void checkWalkers()
{
	auto state = load();
	auto base = state->player_bases.begin()->second;
	setTranstellar(*state, -100.0f);
	std::vector<StateRef<Agent>> walkers;
	for (auto &a : applicants(*state, true))
	{
		a->hire(*state, base->building);
		walkers.push_back(a);
	}
	// Into the tubes
	for (int i = 0; i < 60; i++)
	{
		state->update(6);
	}
	// Three walkers on distinct tiles: one to die where it stands, one where it steps, one that
	// is on neither tile
	auto at = [](const StateRef<Agent> &a) { return (Vec3<int>)a->position; };
	auto next = [](const StateRef<Agent> &a) { return (Vec3<int>)a->goalPosition; };
	std::vector<StateRef<Agent>> inTubes;
	for (auto &a : walkers)
	{
		if (!a->isDead() && !a->currentBuilding && !a->currentVehicle)
		{
			inTubes.push_back(a);
		}
	}
	StateRef<Agent> onTile, stepping, other;
	for (auto &s : inTubes)
	{
		if (next(s) == at(s))
		{
			continue;
		}
		for (auto &o : inTubes)
		{
			if (o == s || at(o) == at(s) || at(o) == next(s) || next(o) == at(s) ||
			    next(o) == next(s))
			{
				continue;
			}
			for (auto &x : inTubes)
			{
				if (x != s && x != o && at(x) != at(s) && at(x) != next(s) && at(x) != at(o) &&
				    next(x) != at(o) && next(x) != next(s))
				{
					stepping = s;
					onTile = o;
					other = x;
				}
			}
		}
	}
	check(onTile && stepping && other, "three walkers in the tubes");
	if (!onTile || !stepping || !other)
	{
		return;
	}
	auto under = sceneryAt(*state, (Vec3<int>)onTile->position);
	auto ahead = sceneryAt(*state, (Vec3<int>)stepping->goalPosition);
	check(under && ahead, "the walkers' tube tiles");
	if (!under || !ahead)
	{
		return;
	}
	under->die(*state);
	check(onTile->isDead(), "a walker dies when its tube tile is destroyed");
	ahead->die(*state);
	check(stepping->isDead(), "a walker dies when the tile it steps into is destroyed");
	check(other->isDead() == false, "a walker elsewhere is unharmed");

	// Never later: a walker standing where a tile is missing lives on
	auto tile = (Vec3<int>)other->position;
	auto sc = sceneryAt(*state, tile);
	if (sc)
	{
		// Removed without the destruction (as if it had gone long ago)
		sc->tileObject->removeFromMap();
		sc->tileObject.reset();
		state->update(6);
		check(!other->isDead(), "standing where a tile is missing does not kill");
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

	config().set("OpenApoc.NewFeature.SeedRng", false);
	checkHiring();
	checkBuildingDeaths();
	checkWalkers();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_hiring passed");
	return EXIT_SUCCESS;
}
