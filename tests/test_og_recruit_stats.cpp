// X-COM recruits' stamina and strength follow the original's agent type table
// (doc/extracted-data-spec.md section 1)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/gamestate.h"
#include "game/state/rules/agenttype.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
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
}

// Stored stamina is the original's value x 10; the screens show stamina / 20, half the original's
// stored value, as the original does
void checkType(GameState &state, const UString &typeId, int staminaMin, int staminaMax,
               int strengthMin, int strengthMax)
{
	StateRef<AgentType> type{&state, typeId};
	int lowStamina = 1000000, highStamina = 0, lowStrength = 1000000, highStrength = 0;
	for (int i = 0; i < 2000; i++)
	{
		auto agent = state.agent_generator.createAgent(state, state.getPlayer(), type);
		const auto &s = agent->initial_stats;
		lowStamina = std::min(lowStamina, s.stamina);
		highStamina = std::max(highStamina, s.stamina);
		lowStrength = std::min(lowStrength, s.strength);
		highStrength = std::max(highStrength, s.strength);
	}
	check(lowStamina == staminaMin * 10,
	      format("{0}: lowest stamina {1}, expected {2}", typeId, lowStamina / 10, staminaMin));
	check(highStamina == staminaMax * 10,
	      format("{0}: highest stamina {1}, expected {2}", typeId, highStamina / 10, staminaMax));
	AgentStats shown;
	shown.stamina = highStamina;
	check(shown.getDisplayStaminaValue() == staminaMax / 2,
	      format("{0}: highest stamina shown as {1}, expected {2}", typeId,
	             shown.getDisplayStaminaValue(), staminaMax / 2));
	check(lowStrength == strengthMin,
	      format("{0}: lowest strength {1}, expected {2}", typeId, lowStrength, strengthMin));
	check(highStrength == strengthMax,
	      format("{0}: highest strength {1}, expected {2}", typeId, highStrength, strengthMax));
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
	state->initState();

	// The original's table: stamina base + 0..inc, strength base + 0..inc
	checkType(*state, "AGENTTYPE_X-COM_AGENT_HUMAN", 80, 120, 40, 55);
	checkType(*state, "AGENTTYPE_X-COM_AGENT_HYBRID", 100, 140, 30, 40);
	checkType(*state, "AGENTTYPE_X-COM_AGENT_ANDROID", 120, 170, 55, 85);

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_recruit_stats passed");
	return EXIT_SUCCESS;
}
