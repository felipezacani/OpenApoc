// X-COM androids take damage by the human row of the damage modifier table, as the original's
// agent type table gives them (doc/extracted-data-spec.md section 5)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/gamestate.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/damage.h"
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
	for (auto &id : {"AGENTTYPE_X-COM_AGENT_ANDROID", "AGENTTYPE_X-COM_AGENT_HUMAN"})
	{
		auto &type = state->agent_types[id];
		if (type->damage_modifier.id != "DAMAGEMODIFIER_HUMAN")
		{
			LogError("FAILED: {0} takes damage by {1}", id, type->damage_modifier.id);
			failed = true;
		}
	}

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_android_damage passed");
	return EXIT_SUCCESS;
}
