// Changing sides (mind control taking hold or ending) resets low morale, keeps morale at 40 or
// more and halves the time units, as in the original (doc/morale-spec.md section 6)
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

void checkControl()
{
	auto state = startBattle();
	auto attacker = firstUnit(*state, state->getAliens());
	auto target = firstUnit(*state, state->getPlayer());
	target->moraleState = MoraleState::Berserk;
	target->agent->modified_stats.morale = 10;
	target->agent->modified_stats.time_units = 60;
	target->applyPsiAttack(*state, *attacker, PsiStatus::Control, nullptr, true);
	check(target->owner == state->getAliens(), "control changes the side");
	check(target->moraleState == MoraleState::Normal, "control ends a low morale state");
	// 10 + 20 for leaving the state, then raised to 40
	check(target->agent->modified_stats.morale == 40,
	      format("control keeps morale at 40 or more ({0})", target->agent->modified_stats.morale));
	check(target->agent->modified_stats.time_units == 30,
	      format("control halves the time units ({0})", target->agent->modified_stats.time_units));
	// Control ending is a side change too
	target->agent->modified_stats.morale = 70;
	target->changeOwner(*state, target->agent->owner);
	check(target->owner == state->getPlayer(), "the unit is back on its side");
	check(target->agent->modified_stats.morale == 70, "morale above 40 is kept");
	check(target->agent->modified_stats.time_units == 15, "the time units are halved again");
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

	checkControl();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_mind_control passed");
	return EXIT_SUCCESS;
}
