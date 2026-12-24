// Real-time fire rate per fire mode, as in the original (doc/battle-rules-spec.md 2)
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
	return state;
}

void checkFireRate()
{
	auto state = prepare();
	StateRef<AEquipmentType> gun{state.get(), "AEQUIPMENTTYPE_MARSEC_M4000_MACHINE_GUN"};
	StateRef<AEquipmentType> clip{state.get(), "AEQUIPMENTTYPE_MARSEC_M4000_GUN_CLIP"};
	auto weapon = mksp<AEquipment>();
	weapon->type = gun;
	weapon->payloadType = clip;
	weapon->ammo = clip->max_ammo;

	// F, the payload's fire delay in the original's time units (36 a second)
	const int f = clip->fire_delay / TICKS_MULTIPLIER;
	check(f > 0, "the clip has a fire delay");
	const std::map<WeaponAimingMode, int> originalUnits = {{WeaponAimingMode::Snap, f},
	                                                       {WeaponAimingMode::Auto, f / 2},
	                                                       {WeaponAimingMode::Aimed, 2 * f}};
	for (auto &m : originalUnits)
	{
		weapon->startFiring(m.first, false);
		const unsigned int want = m.second * TICKS_MULTIPLIER;
		check(weapon->weapon_fire_ticks_remaining == want,
		      format("mode {0}: {1} ticks between shots, the original's {2}", (int)m.first,
		             weapon->weapon_fire_ticks_remaining, want));
		LogInfo("mode {0}: {1} shots a minute", (int)m.first,
		        60 * TICKS_PER_SECOND / weapon->weapon_fire_ticks_remaining);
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

	checkFireRate();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_fire_rate passed");
	return EXIT_SUCCESS;
}
