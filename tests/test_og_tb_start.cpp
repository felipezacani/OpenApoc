// Turn-based battle start and reactions to a shot (doc/battle-rules-spec.md 3.6,
// doc/battle-behaviour-spec.md 1)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battlehazard.h"
#include "game/state/battle/battleunit.h"
#include "game/state/battle/battleunitmission.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/shared/aequipment.h"
#include "game/state/shared/agent.h"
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

// A new game with a turn-based raid on the first building with a battle map
// The random numbers are seeded so that the map does not depend on the clock
// (OpenApoc.NewFeature.SeedRng)
sp<GameState> startBattle(uint64_t seed = 1)
{
	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		exit(EXIT_FAILURE);
	}
	config().set("OpenApoc.NewFeature.SeedRng", false);
	state->startGame();
	state->rng.seed(seed);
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
	state->current_battle->setMode(Battle::Mode::TurnBased);
	Battle::enterBattle(*state);
	return state;
}

void checkFirstTurn()
{
	auto state = startBattle();
	auto &battle = *state->current_battle;
	int active = 0, waiting = 0;
	for (auto &u : battle.units)
	{
		auto &unit = *u.second;
		if (unit.initialTU <= 0)
		{
			continue;
		}
		const int tu = unit.agent->modified_stats.time_units;
		if (unit.owner == battle.currentActiveOrganisation)
		{
			active++;
			check(tu == unit.initialTU, format("{0}: the side to move has its full TUs", u.first));
		}
		else
		{
			waiting++;
			check(tu == unit.initialTU / 4,
			      format("{0}: a side waiting for its turn has a quarter of its TUs", u.first));
		}
	}
	check(active > 0 && waiting > 0, "both sides have units");
}

void checkShotTarget()
{
	// The alien stands next to the soldier, facing it, but its side has not seen the soldier. The
	// first seeded map where the alien then has a clear line to the soldier
	sp<GameState> state;
	sp<BattleUnit> soldier, alien;
	for (uint64_t seed = 1; seed <= 10; seed++)
	{
		state = startBattle(seed);
		soldier.reset();
		alien.reset();
		for (auto &u : state->current_battle->units)
		{
			if (u.second->owner == state->getPlayer() && !soldier)
			{
				soldier = u.second;
			}
			if (u.second->owner == state->getAliens() && !alien)
			{
				alien = u.second;
			}
		}
		if (!soldier || !alien)
		{
			continue;
		}
		alien->setPosition(*state, soldier->position + Vec3<float>{1.0f, 0.0f, 0.0f});
		alien->setFacing(*state, {-1, 0});
		if (alien->hasLineToUnit(soldier))
		{
			break;
		}
	}
	check(soldier && alien && alien->hasLineToUnit(soldier),
	      "a soldier and an alien next to it with a clear line");
	if (!soldier || !alien)
	{
		return;
	}
	auto &battle = *state->current_battle;
	StateRef<BattleUnit> soldierRef = {state.get(), soldier->id};
	StateRef<BattleUnit> alienRef = {state.get(), alien->id};
	battle.visibleUnits[alien->owner].erase(soldierRef);
	battle.interruptQueue.clear();
	battle.giveInterruptChanceToUnits(*state, soldierRef, -1);
	check(battle.interruptQueue.find(alienRef) == battle.interruptQueue.end(),
	      "a unit whose side has not seen the actor gets no chance");
	alien->agent->modified_stats.time_units = alien->initialTU;
	alien->behavior_mode = BattleUnit::BehaviorMode::Normal;
	int chances = 0;
	for (int i = 0; i < 20 && chances == 0; i++)
	{
		battle.interruptQueue.clear();
		battle.giveInterruptChanceToUnits(*state, soldierRef, -1, alienRef);
		chances += battle.interruptQueue.find(alienRef) != battle.interruptQueue.end();
	}
	check(chances > 0, "the unit fired at may react to a shooter its side has not seen");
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
	checkFirstTurn();
	checkShotTarget();
	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_tb_start passed");
	return EXIT_SUCCESS;
}
