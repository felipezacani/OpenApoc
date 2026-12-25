// The original battle AI's per-battle state (enemy memory, orders, experience slots, groups,
// danger, visits, the turn's finished squads) is saved with a battle and comes back when the battle
// is loaded, as the original's tactical save keeps it
#include "framework/configfile.h"
#include "framework/filesystem.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/ai/battleaioriginal.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battleunit.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
#include <iostream>
#include <sstream>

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
	state->current_battle->setMode(Battle::Mode::RealTime);
	Battle::enterBattle(*state);
	return state;
}

// The second line of the AI's text: learned, ticks, its own clock, ...
long long aiClock(const UString &text)
{
	std::istringstream in(text);
	std::string header;
	long long learned = 0, ticks = 0, now = 0;
	in >> header >> learned >> ticks >> now;
	return now;
}

void checkBattleAISave()
{
	auto state = startBattle();
	// Twenty seconds of the battle, for the AI to see, decide and remember
	for (int i = 0; i < 80; i++)
	{
		state->update(TICKS_PER_SECOND / 4);
	}
	auto &battle = *state->current_battle;
	check((bool)battle.originalAI, "the original battle AI runs");
	if (!battle.originalAI)
	{
		return;
	}
	const UString before = battle.originalAI->saveState();
	check(aiClock(before) > 0, "the AI's clock has run");

	const auto path = (fs::temp_directory_path() / "openapoc_test_og_battle_ai_save.save").string();
	check(state->saveGame(path, true, false), "the game saves");
	auto loaded = mksp<GameState>();
	check(loaded->loadGame(path), "and loads");
	loaded->initState();
	fs::remove(path);
	check(loaded->current_battle && !loaded->current_battle->originalAI,
	      "the loaded battle makes its AI again");
	if (!loaded->current_battle)
	{
		return;
	}
	// The battle's first step makes the AI, which takes back the saved state
	loaded->current_battle->update(*loaded, 0);
	check((bool)loaded->current_battle->originalAI, "the loaded battle has its AI");
	if (loaded->current_battle->originalAI)
	{
		const UString after = loaded->current_battle->originalAI->saveState();
		check(after == before, "the AI's state after loading is the saved one");
	}

	// Text that is not the AI's is refused, and the battle's AI then starts afresh
	BattleAIOriginal fresh;
	check(!fresh.restoreState(*loaded, "not the AI's state"), "unknown text is refused");
	check(aiClock(fresh.saveState()) == 0, "an AI that starts afresh has its clock at 0");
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
	checkBattleAISave();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_battle_ai_save passed");
	return EXIT_SUCCESS;
}
