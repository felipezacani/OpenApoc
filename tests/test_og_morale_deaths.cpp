// A death costs the dead unit's side morale by rank share and squad leadership, and every
// hostile unit gains, as in the original (doc/morale-spec.md section 2.2)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battleunit.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/shared/aequipment.h"
#include "game/state/shared/agent.h"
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

// A new game with a real-time raid on the first building with a battle map
sp<GameState> startBattle()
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
	StateRef<Building> building;
	for (auto &c : state->cities)
	{
		for (auto &b : c.second->buildings)
		{
			if (!b->base && b->battle_map && !building)
			{
				building = b;
			}
		}
	}
	std::list<StateRef<Agent>> agents;
	for (auto &a : state->agents)
	{
		if (a.second->type->role == AgentType::Role::Soldier &&
		    a.second->owner == state->getPlayer())
		{
			agents.emplace_back(state.get(), a.first);
		}
	}
	StateRef<Vehicle> craft;
	for (auto &v : state->vehicles)
	{
		if (v.second->owner == state->getPlayer() && !craft)
		{
			craft = {state.get(), v.first};
		}
	}
	if (!building || agents.empty() || !craft)
	{
		LogError("No building, agents or craft for the battle");
		exit(EXIT_FAILURE);
	}
	std::map<StateRef<AgentType>, int> aliens = {{{state.get(), "AGENTTYPE_ANTHROPOD"}, 2}};
	const int guards = 0, civilians = 0;
	Battle::beginBattle(*state, false, state->getAliens(), agents, &aliens, &guards, &civilians,
	                    craft, building);
	if (!state->current_battle)
	{
		LogError("Battle did not start");
		exit(EXIT_FAILURE);
	}
	Battle::enterBattle(*state);
	return state;
}

sp<BattleUnit> firstUnit(GameState &state, StateRef<Organisation> owner)
{
	for (auto &u : state.current_battle->units)
	{
		if (u.second->owner == owner && !u.second->isDead())
		{
			return u.second;
		}
	}
	LogError("No unit of {0}", owner.id);
	exit(EXIT_FAILURE);
}

void checkDeathMorale()
{
	auto state = startBattle();
	std::list<sp<BattleUnit>> squad, enemies;
	for (auto &u : state->current_battle->units)
	{
		auto &unit = u.second;
		unit->agent->rank = Rank::Rookie;
		unit->agent->modified_stats.bravery = 50;
		unit->agent->modified_stats.morale = 60;
		(unit->owner == state->getPlayer() ? squad : enemies).push_back(unit);
	}
	check(squad.size() >= 2 && !enemies.empty(), "a squad and enemies");
	auto dead = squad.front();
	squad.pop_front();
	// S counts every living squad member and the dead one: 4 points a rookie
	const int sum = 4 * ((int)squad.size() + 1);
	const int loss = 12 * (10 * (400 / sum) / 10) / 10;
	const int gain = std::min(4, 60 / sum);
	dead->die(*state, {state.get(), enemies.front()->id});
	for (auto &u : squad)
	{
		check(u->agent->modified_stats.morale == 60 - loss,
		      format("a squad member loses {0} morale (has {1})", loss,
		             u->agent->modified_stats.morale));
	}
	for (auto &u : enemies)
	{
		check(u->agent->modified_stats.morale == 60 + gain,
		      format("an enemy gains {0} morale (has {1})", gain, u->agent->modified_stats.morale));
	}
	// A friendly kill costs the killer nothing extra
	auto killer = squad.front();
	auto victim = squad.back();
	const int before = killer->agent->modified_stats.morale;
	victim->die(*state, {state.get(), killer->id});
	check(killer->agent->modified_stats.morale < before &&
	          before - killer->agent->modified_stats.morale < 20,
	      "a teamkill costs the killer only the squad's loss");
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

	checkDeathMorale();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_morale_deaths passed");
	return EXIT_SUCCESS;
}
