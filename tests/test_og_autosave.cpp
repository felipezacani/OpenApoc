// OpenApoc's autosave (doc/openapoc-extras.md): off by default it writes nothing; on, it writes
// the Autosave slot, which the load list shows and which loads back, in the city and at the start
// of a battle. Uses a temporary save directory only.
#include "framework/configfile.h"
#include "framework/filesystem.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "framework/options.h"
#include "game/state/battle/battle.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/savemanager.h"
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
	state->fillOrgStartingProperty();
	return state;
}

// The Autosave slot as the load list shows it
std::optional<SaveMetadata> listedAutosave()
{
	for (auto &save : SaveManager().getSaveList())
	{
		if (save.getType() == SaveType::Auto)
		{
			return save;
		}
	}
	return {};
}

sp<GameState> loadAutosave(const SaveMetadata &save)
{
	auto loaded = mksp<GameState>();
	SaveManager().loadGame(save, loaded).wait();
	return loaded;
}

// A turn-based raid on the first building with a battle map, entered as the pre-start screen
// enters it
void startBattle(GameState &state)
{
	StateRef<Building> building;
	for (auto &c : state.cities)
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
	for (auto &a : state.agents)
	{
		if (a.second->type->role == AgentType::Role::Soldier &&
		    a.second->owner == state.getPlayer())
		{
			agents.emplace_back(&state, a.first);
		}
	}
	StateRef<Vehicle> craft;
	for (auto &v : state.vehicles)
	{
		if (v.second->owner == state.getPlayer() && !craft)
		{
			craft = {&state, v.first};
		}
	}
	std::map<StateRef<AgentType>, int> aliens = {{{&state, "AGENTTYPE_ANTHROPOD"}, 2}};
	const int guards = 0, civilians = 0;
	Battle::beginBattle(state, false, state.getAliens(), agents, &aliens, &guards, &civilians,
	                    craft, building);
	if (state.current_battle)
	{
		state.current_battle->setMode(Battle::Mode::TurnBased);
		Battle::enterBattle(state);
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

	const auto dir = fs::temp_directory_path() / "openapoc_test_og_autosave";
	fs::remove_all(dir);
	fs::create_directories(dir);
	const UString oldDir = Options::saveDirOption.get();
	config().set(Options::saveDirOption.getKey(), dir.string());

	auto state = newGame();
	check(!Options::optionAutosave.get(), "the autosave is off by default");
	check(!SaveManager().autosave(state), "off, the autosave does not save");
	check(!listedAutosave(), "off, there is no autosave to load");

	config().set(Options::optionAutosave.getKey(), true);
	// In the city
	state->gameTime.addTicks(TICKS_PER_HOUR);
	const auto cityTicks = state->gameTime.getTicks();
	check(SaveManager().autosave(state), "on, the autosave saves");
	auto save = listedAutosave();
	check(save && save->getName() == "Autosave", "the load list shows the Autosave slot");
	if (save)
	{
		auto loaded = loadAutosave(*save);
		check(loaded->gameTime.getTicks() == cityTicks && !loaded->current_battle,
		      "the autosave loads the city at the time it was made");
	}

	// At the start of a battle: the slot is replaced, and loads into the battle
	startBattle(*state);
	check((bool)state->current_battle, "the battle starts");
	if (state->current_battle)
	{
		check(SaveManager().autosave(state), "the autosave saves at the start of the battle");
		save = listedAutosave();
		int listed = 0;
		for (auto &s : SaveManager().getSaveList())
		{
			listed += s.getType() == SaveType::Auto;
		}
		check(listed == 1, "one Autosave slot");
		if (save)
		{
			auto loaded = loadAutosave(*save);
			check(loaded->current_battle &&
			          loaded->current_battle->units.size() == state->current_battle->units.size(),
			      "the battle autosave loads into the battle with its units");
		}
	}

	config().set(Options::optionAutosave.getKey(), false);
	config().set(Options::saveDirOption.getKey(), oldDir);
	fs::remove_all(dir);
	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_autosave passed");
	return EXIT_SUCCESS;
}
