// Fields a save made in battle used to lose: the city message log kept aside during the battle,
// whether low-morale units were already handled this turn, and where a pending AI attack on a
// location aims
#include "framework/configfile.h"
#include "framework/filesystem.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/ai/aidecision.h"
#include "game/state/battle/ai/unitaivanilla.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battleunit.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/message.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemap.h"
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

// A new game with a turn-based raid on the first building with a battle map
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
	// The city's message log, which the battle keeps aside (Battle::saveMessages)
	state->messages.emplace_back(state->gameTime, "A city message from before the battle");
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

sp<UnitAIVanilla> vanillaAI(BattleUnit &u)
{
	for (auto &ai : u.aiList.aiList)
	{
		if (auto v = std::dynamic_pointer_cast<UnitAIVanilla>(ai))
		{
			return v;
		}
	}
	return nullptr;
}

sp<GameState> saveAndLoad(sp<GameState> state)
{
	const auto path = (fs::temp_directory_path() / "openapoc_test_og_save_fields.save").string();
	check(state->saveGame(path, true, false), "the game saves");
	auto loaded = mksp<GameState>();
	check(loaded->loadGame(path), "and loads");
	loaded->initState();
	fs::remove(path);
	return loaded;
}

void checkBattleSave()
{
	auto state = startBattle();
	auto &battle = *state->current_battle;
	check(state->messages.empty() && state->cityMessages.size() == 1,
	      "the city's log is kept aside during the battle");

	// Low-morale units already had their turn-start interrupts this turn
	battle.lowMoraleProcessed = true;

	// A pending AI attack on a tile
	UString unitId;
	for (auto &u : battle.units)
	{
		if (vanillaAI(*u.second))
		{
			unitId = u.first;
			break;
		}
	}
	check(!unitId.empty(), "a unit with the vanilla unit AI");
	if (!unitId.empty())
	{
		auto action = mksp<AIAction>();
		action->type = AIAction::Type::AttackWeaponTile;
		action->targetLocation = {5, 6, 1};
		vanillaAI(*battle.units[unitId])->lastDecision.action = action;
	}

	auto loaded = saveAndLoad(state);
	check((bool)loaded->current_battle, "the loaded game is in the battle");
	if (!loaded->current_battle)
	{
		return;
	}
	auto &loadedBattle = *loaded->current_battle;
	check(loaded->cityMessages.size() == 1 &&
	          loaded->cityMessages.front().text == "A city message from before the battle",
	      "the city's log kept aside comes back with the save");
	check(loadedBattle.lowMoraleProcessed,
	      "low-morale units are not handled a second time in the same turn");
	if (!unitId.empty())
	{
		auto ai = vanillaAI(*loadedBattle.units[unitId]);
		check(ai && ai->lastDecision.action &&
		          ai->lastDecision.action->targetLocation == Vec3<int>{5, 6, 1},
		      "a pending attack on a tile keeps its target");
	}

	// After the battle the city's log is back
	loadedBattle.loadMessages(*loaded);
	check(loaded->messages.size() == 1 &&
	          loaded->messages.front().text == "A city message from before the battle",
	      "the city's log is back after the battle");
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

	checkBattleSave();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_save_fields passed");
	return EXIT_SUCCESS;
}
