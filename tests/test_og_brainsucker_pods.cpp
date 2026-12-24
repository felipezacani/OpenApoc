// A Brainsucker pod lying on the ground hatches by chance, about 51 in 1000 for each original
// tick, as in the original (doc/brainsucker-pod-spec.md)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battleitem.h"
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

sp<BattleItem> placePod(GameState &state, Vec3<float> position)
{
	auto pod = mksp<AEquipment>();
	pod->type = {&state, "AEQUIPMENTTYPE_BRAINSUCKER_POD"};
	pod->ammo = 1;
	auto item = state.current_battle->placeItem(state, pod, position);
	item->falling = false;
	return item;
}

bool onMap(GameState &state, const sp<BattleItem> &item)
{
	for (auto &i : state.current_battle->items)
	{
		if (i == item)
		{
			return true;
		}
	}
	return false;
}

int brainsuckers(GameState &state)
{
	int count = 0;
	for (auto &u : state.current_battle->units)
	{
		count += u.second->agent->type.id == "AGENTTYPE_BRAINSUCKER" && !u.second->isDead();
	}
	return count;
}

void checkHatching()
{
	auto state = startBattle();
	auto soldier = firstUnit(*state, state->getPlayer());
	const auto position = soldier->position;

	// No hatching while a conscious unit stands on the pod
	auto pod = placePod(*state, position);
	for (int i = 0; i < 2000; i++)
	{
		pod->updateHatching(*state, 4);
	}
	check(onMap(*state, pod), "a pod under a conscious unit waits");

	// Turn based: only in the aliens' turn
	soldier->stunDamage = 10000;
	check(!soldier->isConscious(), "the soldier is knocked out");
	state->current_battle->mode = Battle::Mode::TurnBased;
	state->current_battle->currentActiveOrganisation = state->getPlayer();
	for (int i = 0; i < 2000; i++)
	{
		pod->updateHatching(*state, 4);
	}
	check(onMap(*state, pod), "no hatching in the player's turn");
	state->current_battle->mode = Battle::Mode::RealTime;

	// About 51 in 1000 for each original tick (4 OpenApoc ticks)
	const int trials = 25;
	int ticks = 0;
	for (int t = 0; t < trials; t++)
	{
		const int before = brainsuckers(*state);
		if (t > 0)
		{
			pod = placePod(*state, position);
		}
		int n = 0;
		while (onMap(*state, pod) && n < 10000)
		{
			pod->updateHatching(*state, 4);
			n++;
		}
		ticks += n;
		check(!onMap(*state, pod), "the pod hatches");
		check(brainsuckers(*state) == before + 1, "a Brainsucker comes out");
		for (auto &u : state->current_battle->units)
		{
			if (u.second->agent->type.id == "AGENTTYPE_BRAINSUCKER")
			{
				u.second->retreated = true;
				u.second->agent->modified_stats.health = 0;
			}
		}
	}
	const float mean = (float)ticks / trials;
	check(mean > 8 && mean < 40, format("a pod hatches after about 20 original ticks ({0})", mean));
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

	checkHatching();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_brainsucker_pods passed");
	return EXIT_SUCCESS;
}
