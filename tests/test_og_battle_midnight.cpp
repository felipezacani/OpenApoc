// A battle that ends after midnight still shows its result (doc/end-to-end-gaps.md, "Bugs found
// in the code"): the first city update after it winds the clock back to the battle's start and
// posts the result, and the city must not switch dimension in that update, or the screen that
// replaces the city drops the result.
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "framework/stage.h"
#include "game/state/city/city.h"
#include "game/state/gameevent.h"
#include "game/state/gamestate.h"
#include "game/state/gametime.h"
#include "game/ui/city/endgamescreen.h"
#include "game/ui/tileview/cityview.h"
#include <iostream>

using namespace OpenApoc;

namespace
{

bool failed = false;

void check(bool condition, const UString &what)
{
	if (!condition)
	{
		LogError("FAILED: {0}", what);
		failed = true;
	}
	else
	{
		LogInfo("ok: {0}", what);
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
	state->startGame();
	state->initState();
	state->fillPlayerStartingProperty();
	state->fillOrgStartingProperty();

	// In the alien dimension a new day switches the city back to the human one, so a day seen
	// to change in the update after the battle would replace every screen
	state->current_city = {state.get(), "CITYMAP_ALIEN"};
	auto view = mksp<CityView>(state);
	fw.stageQueueCommand({StageCmd::Command::REPLACEALL, view});
	fw.processStageCommands();

	// The battle began at 23:50 and ended half an hour after midnight, and the game was won
	const uint64_t dayStart = (state->gameTime.getTicks() / TICKS_PER_DAY + 1) * TICKS_PER_DAY;
	const uint64_t battleStart = dayStart + 23 * TICKS_PER_HOUR + 50 * TICKS_PER_MINUTE;
	state->gameTimeBeforeBattle = GameTime(battleStart);
	state->gameTime = GameTime(dayStart + TICKS_PER_DAY + 30 * TICKS_PER_MINUTE);
	state->eventFromBattle = GameEventType::GameWon;

	// The first city update after the battle, then what the game loop does next
	view->update();
	fw.processStageCommands();
	check(fw.stageGetCurrent() == view, "the city does not switch in the update after the battle");
	check(state->gameTime.getDay() == GameTime(battleStart).getDay(),
	      "the clock is back on the battle's first day");
	fw.processEvents();
	fw.processStageCommands();
	check(std::dynamic_pointer_cast<EndGameScreen>(fw.stageGetCurrent()) != nullptr,
	      "the battle's result is shown: the victory screen");

	// Leave nothing running before the framework goes
	fw.stageQueueCommand({StageCmd::Command::QUIT});
	fw.processStageCommands();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_battle_midnight passed");
	return EXIT_SUCCESS;
}
