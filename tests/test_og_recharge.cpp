// Recharging items in turn-based play, as in the original (doc/battle-rules-spec.md 9)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battledoor.h"
#include "game/state/battle/battlescanner.h"
#include "game/state/battle/battleunit.h"
#include "game/state/gamestate.h"
#include "game/state/rules/aequipmenttype.h"
#include "game/state/shared/aequipment.h"
#include "game/state/shared/agent.h"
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
	state->current_battle = mksp<Battle>();
	state->current_battle->mode = Battle::Mode::TurnBased;
	state->current_battle->currentActiveOrganisation = state->getPlayer();
	state->current_battle->currentPlayer = state->getPlayer();
	return state;
}

sp<AEquipment> makeItem(GameState &state, const UString &id)
{
	auto e = mksp<AEquipment>();
	e->type = {&state, id};
	e->ammo = 0;
	return e;
}

void checkRecharge()
{
	auto state = prepare();
	auto gun = makeItem(*state, "AEQUIPMENTTYPE_DISRUPTOR_GUN");
	const int rate = gun->getPayloadType()->recharge;
	check(rate > 0 && gun->getPayloadType()->max_ammo > 22 * rate, "the Disruptor Gun recharges");
	gun->updateTB(*state);
	check(gun->ammo == 11 * rate, "a round recharges 11 times, not to full");
	gun->updateTB(*state);
	check(gun->ammo == 22 * rate, "and again the next round");
	for (int i = 0; i < 7; i++)
	{
		gun->ammo = 0;
		gun->updateTB(*state);
	}
	check(gun->ammo == 12 * rate, "the clock's remainder adds a 12th now and then");
	auto teleporter = makeItem(*state, "AEQUIPMENTTYPE_PERSONAL_TELEPORTER");
	teleporter->updateTB(*state);
	check(teleporter->ammo == teleporter->type->max_ammo, "a teleporter is full after a round");
	state->current_battle = nullptr;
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

	checkRecharge();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_recharge passed");
	return EXIT_SUCCESS;
}
