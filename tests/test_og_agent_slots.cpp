// The agent equipment screen's slots are the original's (doc/agent-screens-spec.md, section 6)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/gamestate.h"
#include "game/state/rules/agenttype.h"
#include "game/state/shared/equipment.h"
#include <iostream>
#include <tuple>
#include <vector>

using namespace OpenApoc;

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

	using Slot = std::tuple<int, int, int, int, EquipmentSlotType>;
	const auto G = EquipmentSlotType::General;
	// The original's 39 slots: x, y, width, height and what the slot takes
	std::vector<Slot> expected = {
	    {1, 6, 3, 5, EquipmentSlotType::RightHand},
	    {12, 6, 3, 5, EquipmentSlotType::LeftHand},
	    {3, 14, 2, 2, G},
	    {11, 14, 2, 2, G},
	    {1, 12, 1, 1, G},
	    {2, 12, 1, 1, G},
	    {3, 12, 1, 1, G},
	    {1, 13, 1, 1, G},
	    {12, 12, 1, 1, G},
	    {13, 12, 1, 1, G},
	    {14, 12, 1, 1, G},
	    {14, 13, 1, 1, G},
	    {5, 2, 1, 1, G},
	    {10, 2, 1, 1, G},
	    {9, 5, 2, 5, EquipmentSlotType::ArmorLeftHand},
	    {5, 5, 2, 5, EquipmentSlotType::ArmorRightHand},
	    {7, 5, 2, 5, EquipmentSlotType::ArmorBody},
	    {5, 10, 6, 6, EquipmentSlotType::ArmorLegs},
	    {7, 3, 2, 2, EquipmentSlotType::ArmorHelmet},
	};
	for (int y = 0; y < 5; y++)
	{
		for (int x = 12; x < 16; x++)
		{
			expected.emplace_back(x, y, 1, 1, G);
		}
	}

	auto layout = state->agent_equipment_layouts["AGENTEQUIPMENTLAYOUT_FULL"];
	std::vector<Slot> actual;
	for (const auto &slot : layout->slots)
	{
		actual.emplace_back(slot.bounds.p0.x, slot.bounds.p0.y, slot.bounds.size().x,
		                    slot.bounds.size().y, slot.type);
	}

	bool failed = actual.size() != expected.size();
	if (failed)
	{
		LogError("FAILED: {0} slots, the original has {1}", actual.size(), expected.size());
	}
	for (const auto &e : expected)
	{
		if (std::find(actual.begin(), actual.end(), e) == actual.end())
		{
			LogError("FAILED: no slot at {0},{1} of {2}x{3}", std::get<0>(e), std::get<1>(e),
			         std::get<2>(e), std::get<3>(e));
			failed = true;
		}
	}
	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_agent_slots passed");
	return EXIT_SUCCESS;
}
