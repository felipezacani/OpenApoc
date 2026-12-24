// Base defence turrets: the original's plasma turret holds a Megapol Plasma Gun and two Plasma
// Pods, its disruptor turret a Disruptor Gun (doc/battle-maps-spec.md section 3)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battleunit.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/facility.h"
#include "game/state/gamestate.h"
#include "game/state/rules/aequipmenttype.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/city/facilitytype.h"
#include "game/state/shared/aequipment.h"
#include "game/state/shared/agent.h"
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

void build(GameState &state, StateRef<Base> base, const UString &typeId)
{
	StateRef<FacilityType> type{&state, typeId};
	for (int x = 0; x < Base::SIZE; x++)
	{
		for (int y = 0; y < Base::SIZE; y++)
		{
			if (base->canBuildFacility(type, {x, y}, true) == Base::BuildError::NoError)
			{
				base->buildFacility(state, type, {x, y}, true);
				base->getFacility({x, y})->buildTime = 0;
				return;
			}
		}
	}
	LogError("No room for {0}", typeId);
	exit(EXIT_FAILURE);
}

UString itemId(sp<AEquipment> item) { return item ? item->type.id : UString("nothing"); }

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

	StateRef<Base> base = {state.get(), state->player_bases.begin()->first};
	build(*state, base, "FACILITYTYPE_SECURITY_STATION");
	build(*state, base, "FACILITYTYPE_ADVANCED_SECURITY_STATION");

	std::list<StateRef<Agent>> agents;
	std::map<StateRef<AgentType>, int> aliens = {{{state.get(), "AGENTTYPE_ANTHROPOD"}, 4}};
	const int guards = 0, civilians = 0;
	Battle::beginBattle(*state, false, state->getAliens(), agents, &aliens, &guards, &civilians, {},
	                    base->building);
	if (!state->current_battle)
	{
		LogError("FAILED: the base defence did not start");
		return EXIT_FAILURE;
	}

	int plasma = 0, disruptor = 0;
	for (auto &u : state->current_battle->units)
	{
		auto &a = u.second->agent;
		if (a->type.id == "AGENTTYPE_X-COM_BASE_TURRET_PLASMA")
		{
			plasma++;
			check(itemId(a->rightHandItem) == "AEQUIPMENTTYPE_MEGAPOL_PLASMA_GUN",
			      format("plasma turret holds {0}", itemId(a->rightHandItem)));
			check(a->rightHandItem && a->rightHandItem->payloadType &&
			          a->rightHandItem->payloadType.id == "AEQUIPMENTTYPE_MEGAPOL_PLASMA_POD",
			      "plasma turret's gun is loaded with a Plasma Pod");
			check(itemId(a->leftHandItem) == "AEQUIPMENTTYPE_MEGAPOL_PLASMA_POD",
			      format("plasma turret's spare is {0}", itemId(a->leftHandItem)));
			check(a->type->armor[BodyPart::Body] == 35, "turret armour 35");
		}
		else if (a->type.id == "AGENTTYPE_X-COM_BASE_TURRET_DISRUPTOR")
		{
			disruptor++;
			check(itemId(a->rightHandItem) == "AEQUIPMENTTYPE_DISRUPTOR_GUN",
			      format("disruptor turret holds {0}", itemId(a->rightHandItem)));
		}
	}
	check(plasma == 4, format("{0} plasma turrets, expected 4", plasma));
	check(disruptor == 4, format("{0} disruptor turrets, expected 4", disruptor));

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_base_turrets passed");
	return EXIT_SUCCESS;
}
