// Vehicle weapons with no ammunition item never run dry (doc/city-rules-spec.md 2)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/vequipmenttype.h"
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

void checkBeams()
{
	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		exit(EXIT_FAILURE);
	}
	for (const auto *id :
	     {"VEQUIPMENTTYPE_LIGHT_DISRUPTOR_BEAM", "VEQUIPMENTTYPE_MEDIUM_DISRUPTOR_BEAM",
	      "VEQUIPMENTTYPE_HEAVY_DISRUPTOR_BEAM", "VEQUIPMENTTYPE_PLASMA_DEFENSE_ARRAY"})
	{
		StateRef<VEquipmentType> type{state.get(), id};
		check(type->max_ammo == 0, format("{0} has no rounds to run out of", id));
	}
	// Weapons with an ammunition item keep their capacity
	StateRef<VEquipmentType> missiles{state.get(), "VEQUIPMENTTYPE_JANITOR_MISSILE_ARRAY"};
	check(missiles->max_ammo > 0, "the Janitor Missile Array keeps its rounds");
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

	checkBeams();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_beam_weapons passed");
	return EXIT_SUCCESS;
}
