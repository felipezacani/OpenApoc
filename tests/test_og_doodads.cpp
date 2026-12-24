// Doodads take their frames from the original's tables and show a frame every 2 original ticks
// (doc/extracted-data-spec.md section 9)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/gamestate.h"
#include "game/state/rules/doodadtype.h"
#include <iostream>

using namespace OpenApoc;

int main(int argc, char **argv)
{
	config().addPositionalArgument("common", "Common gamestate to load");
	config().addPositionalArgument("gamestate", "Gamestate to load");
	if (config().parseOptions(argc, argv))
	{
		return EXIT_FAILURE;
	}
	const UString commonName = config().getString("common");
	const UString gamestateName = config().getString("gamestate");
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

	bool failed = false;
	// Frames and lifetime (in original ticks) by doodad
	const std::map<UString, std::pair<int, int>> expected = {
	    {"DOODAD_3_EXPLOSION", {20, 40}},
	    {"DOODAD_4_BLUEDOT", {5, 10}},
	    {"DOODAD_5_SMOKE_EXPLOSION", {20, 40}},
	    {"DOODAD_6_DIMENSION_GATE", {32, 64}},
	    {"DOODAD_11_SUBVERSION_BIG", {32, 64}},
	    {"DOODAD_13_SMOKE_FUME", {12, 24}},
	    {"DOODAD_14_INFILTRATION_BIG", {18, 36}},
	    {"DOODAD_15_INFILTRATION_SMALL", {16, 32}},
	    {"DOODAD_22_LASER", {11, 22}},
	    {"DOODAD_28_ENZYME", {7, 14}},
	    {"DOODAD_29_EXPLODING_TERRAIN", {18, 36}},
	    {"DOODAD_30_EXPLODING_PAYLOAD", {2, 4}},
	    {"DOODAD_BATTLE_EXPLOSION_11", {5, 10}}};
	for (auto &[id, e] : expected)
	{
		auto it = state->doodad_types.find(id);
		if (it == state->doodad_types.end())
		{
			LogError("FAILED: no doodad {0}", id);
			failed = true;
			continue;
		}
		auto &d = it->second;
		int frameTime = 0;
		for (auto &f : d->frames)
			frameTime += f.time;
		if ((int)d->frames.size() != e.first || d->lifetime != e.second || frameTime != e.second)
		{
			LogError(
			    "FAILED: {0} has {1} frames over {2} ticks (frames {3}), expected {4} over {5}", id,
			    d->frames.size(), d->lifetime, frameTime, e.first, e.second);
			failed = true;
		}
	}

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_doodads passed");
	return EXIT_SUCCESS;
}
