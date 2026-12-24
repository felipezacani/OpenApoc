// The battle AI's item layer does not count a carried clip that adds nothing to the gun in hand
// (doc/battle-ai-spec.md section 8): the original moves it about for nothing and its other items
// are never used, which is not copied.
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/ai/battleaioriginal.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battleitem.h"
#include "game/state/battle/battleunit.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/rules/battle/damage.h"
#include "game/state/shared/aequipment.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
#include "library/strings_format.h"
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

// A new game with a real-time raid on the first building with a battle map
sp<GameState> startBattle()
{
	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		exit(EXIT_FAILURE);
	}
	state->startGame();
	state->initState();
	state->fillPlayerStartingProperty();
	state->fillOrgStartingProperty();
	StateRef<Building> building;
	for (auto &c : state->cities)
	{
		for (auto &b : c.second->buildings)
		{
			if (!b->base && b->battle_map && !building)
			{
				building = b;
			}
		}
	}
	std::list<StateRef<Agent>> agents;
	for (auto &a : state->agents)
	{
		if (a.second->type->role == AgentType::Role::Soldier &&
		    a.second->owner == state->getPlayer())
		{
			agents.emplace_back(state.get(), a.first);
		}
	}
	StateRef<Vehicle> craft;
	for (auto &v : state->vehicles)
	{
		if (v.second->owner == state->getPlayer() && !craft)
		{
			craft = {state.get(), v.first};
		}
	}
	if (!building || agents.empty() || !craft)
	{
		LogError("No building, agents or craft for the battle");
		exit(EXIT_FAILURE);
	}
	std::map<StateRef<AgentType>, int> aliens = {{{state.get(), "AGENTTYPE_ANTHROPOD"}, 1}};
	const int guards = 0, civilians = 0;
	Battle::beginBattle(*state, false, state->getAliens(), agents, &aliens, &guards, &civilians,
	                    craft, building);
	if (!state->current_battle)
	{
		LogError("Battle did not start");
		exit(EXIT_FAILURE);
	}
	Battle::enterBattle(*state);
	return state;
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

	auto state = startBattle();
	auto &battle = *state->current_battle;
	if (!battle.originalAI)
	{
		battle.originalAI = mksp<BattleAIOriginal>();
	}
	sp<BattleUnit> unit;
	sp<AEquipment> gun;
	for (auto &u : battle.units)
	{
		if (u.second->agent->type.id == "AGENTTYPE_ANTHROPOD")
		{
			for (auto &g : {u.second->agent->rightHandItem, u.second->agent->leftHandItem})
			{
				if (g && g->type->type == AEquipmentType::Type::Weapon && g->payloadType && !unit)
				{
					unit = u.second;
					gun = g;
				}
			}
		}
	}
	if (!unit)
	{
		LogError("FAILED: no Anthropod with a loaded gun in hand");
		return EXIT_FAILURE;
	}
	const int full = gun->payloadType->max_ammo;
	gun->ammo = full;
	auto clip =
	    unit->agent->addEquipmentByType(*state, gun->payloadType, EquipmentSlotType::General, true);
	if (!clip)
	{
		LogError("FAILED: no room for a spare clip");
		return EXIT_FAILURE;
	}
	clip->ammo = full;
	float value = 0;
	// A full clip for a full gun of the same ammo adds nothing: no option
	check(!battle.originalAI->valueCarriedItem(*state, *unit, clip, value),
	      format("a full spare clip for a full gun is an option (value {0})", value));
	// One that adds rounds is
	gun->ammo = full / 2;
	check(battle.originalAI->valueCarriedItem(*state, *unit, clip, value) && value > 0,
	      "a full spare clip for a half-empty gun is no option");

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_ai_spare_clip passed");
	return EXIT_SUCCESS;
}
