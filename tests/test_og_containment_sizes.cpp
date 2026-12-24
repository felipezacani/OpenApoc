// Alien containment space per specimen, as in the original (doc/bases-spec.md, "Alien
// containment")
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/gamestate.h"
#include "game/state/rules/aequipmenttype.h"
#include <iostream>

using namespace OpenApoc;

namespace
{

bool failed = false;

void checkSpace(GameState &state, const UString &id, int expected)
{
	auto it = state.agent_equipment.find(id);
	if (it == state.agent_equipment.end())
	{
		LogError("FAILED: no item {0}", id);
		failed = true;
		return;
	}
	if (it->second->store_space != expected)
	{
		LogError("FAILED: {0} takes {1}, expected {2}", id, it->second->store_space, expected);
		failed = true;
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

	// The two that OpenApoc had wrong
	checkSpace(*state, "AEQUIPMENTTYPE_PSIMORPH_ALIVE", 12);
	checkSpace(*state, "AEQUIPMENTTYPE_MULTIWORM_DEAD", 1);
	// And the rest of the original's table
	checkSpace(*state, "AEQUIPMENTTYPE_MULTIWORM_EGG_ALIVE", 2);
	checkSpace(*state, "AEQUIPMENTTYPE_MULTIWORM_EGG_DEAD", 2);
	checkSpace(*state, "AEQUIPMENTTYPE_BRAINSUCKER_ALIVE", 1);
	checkSpace(*state, "AEQUIPMENTTYPE_MULTIWORM_ALIVE", 5);
	checkSpace(*state, "AEQUIPMENTTYPE_HYPERWORM_ALIVE", 1);
	checkSpace(*state, "AEQUIPMENTTYPE_CHRYSALIS_ALIVE", 2);
	checkSpace(*state, "AEQUIPMENTTYPE_ANTHROPOD_ALIVE", 1);
	checkSpace(*state, "AEQUIPMENTTYPE_SKELETOID_ALIVE", 1);
	checkSpace(*state, "AEQUIPMENTTYPE_SPITTER_ALIVE", 1);
	checkSpace(*state, "AEQUIPMENTTYPE_POPPER_ALIVE", 1);
	checkSpace(*state, "AEQUIPMENTTYPE_MEGASPAWN_ALIVE", 12);
	checkSpace(*state, "AEQUIPMENTTYPE_PSIMORPH_DEAD", 12);
	checkSpace(*state, "AEQUIPMENTTYPE_QUEENSPAWN_ALIVE", 20);
	checkSpace(*state, "AEQUIPMENTTYPE_MICRONOID_AGGREGATE_ALIVE", 1);
	checkSpace(*state, "AEQUIPMENTTYPE_OVERSPAWN_ALIVE", 20);

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_containment_sizes passed");
	return EXIT_SUCCESS;
}
