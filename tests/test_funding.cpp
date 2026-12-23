// Weekly funding tiers as in the original (doc/game-sequence-spec.md section 5.1)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/gamestate.h"
#include <algorithm>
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

sp<GameState> prepare()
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
	return state;
}

// The tier is that of the furthest threshold the week's score passes, in either direction
void checkFundingTiers()
{
	auto state = prepare();
	const std::vector<std::pair<int, int>> expected = {
	    {-2000, -4}, {-1601, -4}, {-1600, -5}, {-1000, -5}, {-801, -5}, {-800, -10},
	    {-500, -10}, {-401, -10}, {-400, -15}, {-1, -15},   {0, 0},     {400, 0},
	    {401, 20},   {900, 16},   {2000, 12},  {4000, 8},   {7000, 5},  {13000, 4},
	};
	for (const auto &[score, modifier] : expected)
	{
		state->weekScore.reset();
		state->weekScore.tacticalMissions = score;
		check(state->calculateFundingModifier() == modifier,
		      format("week score {0}: modifier {1}, expected {2}", score,
		             state->calculateFundingModifier(), modifier));
	}

	// The same tiers whatever the order of the rules
	std::reverse(state->weekly_rating_rules.begin(), state->weekly_rating_rules.end());
	for (const auto &[score, modifier] : expected)
	{
		state->weekScore.reset();
		state->weekScore.tacticalMissions = score;
		check(state->calculateFundingModifier() == modifier,
		      format("reversed rules, week score {0}: modifier {1}, expected {2}", score,
		             state->calculateFundingModifier(), modifier));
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

	checkFundingTiers();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_funding passed");
	return EXIT_SUCCESS;
}
