// Checks OpenApoc's alien life cycle against doc/first-infestation-spec.md (behaviour of the
// original game, CD v1.0).

#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/gamestate.h"
#include <iostream>

using namespace OpenApoc;

// Spec section 1: a new game starts with no aliens in any city building.
static bool test_no_aliens_at_game_start(sp<GameState> state)
{
	StateRef<City> city{state.get(), UString("CITYMAP_HUMAN")};
	for (auto &b : city->buildings)
	{
		if (b->hasAliens())
		{
			LogError("Building {0} has aliens at game start", b.id);
			return false;
		}
	}
	return true;
}

int main(int argc, char **argv)
{
	config().addPositionalArgument("common", "Common gamestate to load");
	config().addPositionalArgument("gamestate", "Gamestate to load");
	if (config().parseOptions(argc, argv))
	{
		return EXIT_FAILURE;
	}
	auto gamestate_name = config().getString("gamestate");
	auto common_name = config().getString("common");
	if (common_name.empty() || gamestate_name.empty())
	{
		std::cerr << "Must provide common and gamestate\n";
		config().showHelp();
		return EXIT_FAILURE;
	}

	Framework fw("OpenApoc", false);

	auto state = mksp<GameState>();
	if (!state->loadGame(common_name) || !state->loadGame(gamestate_name))
	{
		LogError("Failed to load gamestate");
		return EXIT_FAILURE;
	}
	state->startGame();
	state->initState();

	struct NamedTest
	{
		const char *name;
		bool (*fn)(sp<GameState>);
	};
	const NamedTest tests[] = {
	    {"no aliens at game start", test_no_aliens_at_game_start},
	};
	bool ok = true;
	for (auto &t : tests)
	{
		LogInfo("Testing {0}...", t.name);
		if (!t.fn(state))
		{
			LogError("FAILED: {0}", t.name);
			ok = false;
		}
	}
	if (!ok)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_alien_lifecycle success - all tests passed");
	return EXIT_SUCCESS;
}
