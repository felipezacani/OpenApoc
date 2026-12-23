// Weekly funding tiers and bribes as in the original (doc/game-sequence-spec.md sections 5.1, 5.5)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/gamestate.h"
#include "game/state/shared/organisation.h"
#include <algorithm>
#include <cmath>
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

// Paying a bribe sets a negative relation to 0 and raises any other by 25, up to 100
void checkBribe()
{
	auto state = prepare();
	auto player = state->getPlayer();
	auto org = state->getOrganisation("ORG_MEGAPOL");
	const std::vector<std::pair<float, float>> expected = {
	    {-60.0f, 0.0f}, {-1.0f, 0.0f},  {0.0f, 25.0f},
	    {10.0f, 35.0f}, {24.0f, 49.0f}, {90.0f, 100.0f},
	};
	for (const auto &[before, after] : expected)
	{
		org->current_relations[player] = before;
		player->current_relations[org] = before;
		const int orgBalance = org->balance;
		const int playerBalance = player->balance;
		org->signTreatyWith(*state, player, 1000, false);
		check(std::fabs(org->getRelationTo(player) - after) < 0.01f,
		      format("bribe from relation {0}: {1}, expected {2}", before,
		             org->getRelationTo(player), after));
		check(org->balance == orgBalance + 1000 && player->balance == playerBalance - 1000,
		      "the bribe is paid to the organisation");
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
	checkBribe();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_funding passed");
	return EXIT_SUCCESS;
}
