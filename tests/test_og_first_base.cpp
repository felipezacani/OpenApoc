// The first base goes in a site at least 4 tiles wide each way whose layout has at least 20
// cells, as in the original (doc/bases-spec.md, "The first base")
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/baselayout.h"
#include <iostream>
#include <set>

using namespace OpenApoc;

int main(int argc, char **argv)
{
	config().addPositionalArgument("common", "Common gamestate to load");
	config().addPositionalArgument("gamestate", "Gamestate to load");
	if (config().parseOptions(argc, argv))
	{
		return EXIT_FAILURE;
	}
	auto commonName = config().getString("common");
	auto gamestateName = config().getString("gamestate");
	if (commonName.empty() || gamestateName.empty())
	{
		std::cerr << "Must provide common gamestate and gamestate\n";
		config().showHelp();
		return EXIT_FAILURE;
	}

	Framework fw("OpenApoc", false);

	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		return EXIT_FAILURE;
	}
	state->startGame();
	state->initState();

	bool failed = false;
	// Map 1: Warehouse Three is a site the original never starts in
	std::set<UString> excluded;
	int sites = 0;
	for (auto &b : state->cities["CITYMAP_HUMAN"]->buildings)
	{
		if (!b->base_layout)
		{
			continue;
		}
		sites++;
		if (!Base::canBeFirstBase(*b))
		{
			excluded.insert(b->name);
		}
	}
	for (auto &name : excluded)
	{
		LogInfo("Not a first base: {0}", name);
	}
	if (excluded != std::set<UString>{"Warehouse Three"})
	{
		LogError("FAILED: {0} of {1} sites excluded, expected Warehouse Three only",
		         excluded.size(), sites);
		failed = true;
	}

	state->fillPlayerStartingProperty();
	auto base = state->player_bases.begin()->second;
	if (!Base::canBeFirstBase(*base->building))
	{
		LogError("FAILED: the first base is in {0}", base->building->name);
		failed = true;
	}

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_first_base passed");
	return EXIT_SUCCESS;
}
