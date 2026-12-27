// A new game at each of the five difficulties starts as in the original and plays: funds and
// grant (140,000 - 10,000 x d and 92,000 - 3,000 x d), the start date, the first base, a day of
// city time with no errors logged, and a save that loads back (doc/game-sequence-spec.md, 3).
// The other tests run at difficulty 0 only.
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/gamestate.h"
#include "game/state/gametime.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
#include <filesystem>
#include <iostream>

using namespace OpenApoc;

namespace
{

bool failed = false;
int errorsLogged = 0;

void check(bool condition, const UString &what)
{
	if (!condition)
	{
		LogError("FAILED: {0}", what);
		failed = true;
	}
}

int playerAgents(GameState &state)
{
	int count = 0;
	for (auto &a : state.agents)
	{
		count += a.second->owner == state.getPlayer() ? 1 : 0;
	}
	return count;
}

void checkDifficulty(int d, const UString &difficultyPath, const UString &gamestateName)
{
	// As the game loads a new game: the base game state, then the difficulty's
	auto state = mksp<GameState>();
	if (!state->loadGame(gamestateName) || !state->loadGame(difficultyPath))
	{
		check(false, format("difficulty {0}: the game state loads", d));
		return;
	}
	check(state->difficulty == d, format("difficulty {0}: read as {1}", d, state->difficulty));
	state->startGame();
	state->initState();
	state->fillPlayerStartingProperty();

	auto player = state->getPlayer();
	check(player->balance == 140000 - 10000 * d, format("difficulty {0}: balance {1}, expected {2}",
	                                                    d, player->balance, 140000 - 10000 * d));
	check(player->income == 92000 - 3000 * d,
	      format("difficulty {0}: grant {1}, expected {2}", d, player->income, 92000 - 3000 * d));
	const auto &now = state->gameTime;
	// getMonth counts from the game's first month (March 2084)
	check(now.getMonth() == 0 && now.getMonthDay() == 7 && now.getHours() == 12 &&
	          now.getWeek() == 1,
	      format("difficulty {0}: starts in month {1}, day {2}, {3}:00, week {4}; expected the "
	             "first month, the 7th, 12:00, week 1",
	             d, now.getMonth(), now.getMonthDay(), now.getHours(), now.getWeek()));
	check(state->player_bases.size() == 1, format("difficulty {0}: one base", d));
	check(!state->player_bases.empty() && !state->player_bases.begin()->second->facilities.empty(),
	      format("difficulty {0}: the base has its facilities", d));
	const int agents = playerAgents(*state);
	check(agents > 0, format("difficulty {0}: X-COM has agents", d));

	// A day of city time
	const int errorsBefore = errorsLogged;
	const uint64_t start = state->gameTime.getTicks();
	while (state->gameTime.getTicks() < start + TICKS_PER_DAY)
	{
		if (state->canTurbo())
		{
			state->updateTurbo();
		}
		else
		{
			state->update(TICKS_PER_SECOND);
		}
	}
	check(errorsLogged == errorsBefore,
	      format("difficulty {0}: {1} errors logged in a day", d, errorsLogged - errorsBefore));
	check(state->player_bases.size() == 1, format("difficulty {0}: the base is still there", d));

	// A save loads back
	const auto path = std::filesystem::temp_directory_path() /
	                  std::string(format("openapoc_test_og_difficulty_{0}", d));
	const UString pathString = path.string();
	check(state->saveGame(pathString), format("difficulty {0}: the game saves", d));
	auto loaded = mksp<GameState>();
	if (!loaded->loadGame(pathString))
	{
		check(false, format("difficulty {0}: the save loads", d));
	}
	else
	{
		check(loaded->difficulty == d, format("difficulty {0}: the save keeps the difficulty", d));
		check(loaded->gameTime.getTicks() == state->gameTime.getTicks() &&
		          loaded->getPlayer()->balance == state->getPlayer()->balance &&
		          loaded->player_bases.size() == state->player_bases.size() &&
		          playerAgents(*loaded) == playerAgents(*state),
		      format("difficulty {0}: the save keeps time, funds, bases and agents", d));
	}
	std::filesystem::remove(path);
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
	auto commonName = config().getString("common");
	auto gamestateName = config().getString("gamestate");
	if (commonName.empty() || gamestateName.empty())
	{
		std::cerr << "Must provide common gamestate and gamestate\n";
		config().showHelp();
		return EXIT_FAILURE;
	}
	// The difficulty 0 submod is given; the others sit next to it
	const auto marker = commonName.rfind("difficulty0");
	if (marker == UString::npos)
	{
		std::cerr << "The common gamestate must be the difficulty0 submod\n";
		return EXIT_FAILURE;
	}

	Framework fw("OpenApoc", false);

	auto forward = getLogCallback();
	setLogCallback(
	    [forward](LogLevel level, UString prefix, const UString &text)
	    {
		    if (level == LogLevel::Error && text.find("FAILED:") != 0)
		    {
			    errorsLogged++;
		    }
		    forward(level, prefix, text);
	    });

	for (int d = 0; d <= 4; d++)
	{
		UString path = commonName;
		path.replace(marker, 11, format("difficulty{0}", d));
		checkDifficulty(d, path, gamestateName);
	}

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_difficulty passed");
	return EXIT_SUCCESS;
}
