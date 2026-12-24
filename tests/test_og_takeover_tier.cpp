// Organisations taken over by the aliens arm their people three equipment tiers higher
// (doc/extracted-data-spec.md section 6)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/gamestate.h"
#include "game/state/rules/aequipmenttype.h"
#include "game/state/rules/agenttype.h"
#include "game/state/shared/aequipment.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
#include <iostream>
#include <set>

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

std::set<UString> weaponsOf(GameState &state, const UString &setId)
{
	std::set<UString> weapons;
	for (auto &w : state.equipment_sets[setId]->weapons)
	{
		if (w.weapon)
		{
			weapons.insert(w.weapon.id);
		}
	}
	return weapons;
}

// The weapons the organisation's new people carry
std::set<UString> weaponsCarried(GameState &state, StateRef<Organisation> org,
                                 StateRef<AgentType> type)
{
	std::set<UString> weapons;
	for (int i = 0; i < 300; i++)
	{
		auto agent = state.agent_generator.createAgent(state, org, type);
		for (auto &e : agent->equipment)
		{
			if (e->type->type == AEquipmentType::Type::Weapon)
			{
				weapons.insert(e->type.id);
			}
		}
	}
	return weapons;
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

	StateRef<Organisation> org{state.get(), "ORG_MEGAPOL"};
	StateRef<AgentType> type{state.get(), "AGENTTYPE_POLICE"};
	check(type->inventory, "the police officer has an inventory");
	org->tech_level = 1;

	// Tech level 1 is the original's tier 0 (set 1); taken over, tier 3 (set 4)
	const auto tier0 = weaponsOf(*state, "EQUIPMENTSET_HUMAN_1");
	const auto tier3 = weaponsOf(*state, "EQUIPMENTSET_HUMAN_4");

	org->takenOver = false;
	for (auto &w : weaponsCarried(*state, org, type))
	{
		check(tier0.count(w) == 1, format("{0} is not in tier 0", w));
	}
	org->takenOver = true;
	bool aboveTier0 = false;
	for (auto &w : weaponsCarried(*state, org, type))
	{
		check(tier3.count(w) == 1, format("{0} is not in tier 3", w));
		aboveTier0 = aboveTier0 || tier0.count(w) == 0;
	}
	check(aboveTier0, "a taken-over organisation carries weapons of tier 3");

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_takeover_tier passed");
	return EXIT_SUCCESS;
}
