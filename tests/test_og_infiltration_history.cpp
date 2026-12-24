// Organisations keep 55 past days of infiltration for the graph (doc/city-rules-spec.md 6)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/gamestate.h"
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

void checkHistory()
{
	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		exit(EXIT_FAILURE);
	}
	auto org = state->organisations["ORG_MEGAPOL"];
	for (int day = 1; day <= 100; day++)
	{
		org->infiltrationValue = day;
		org->updateDailyInfiltrationHistory();
	}
	check(org->infiltrationHistory.size() == 55, "55 days are kept");
	check(org->infiltrationHistory.front() == 100, "newest first");
	check(org->infiltrationHistory.back() == 46, "the oldest kept is 55 days back");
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

	checkHistory();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_infiltration_history passed");
	return EXIT_SUCCESS;
}
