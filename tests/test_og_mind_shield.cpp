// A Mind Shield held in either hand keeps psi defence at its base + 30, at most 200, without
// stacking or switching on; the bonus fades by 1 a second, as in the original
// (doc/morale-spec.md section 7)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battleunit.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/shared/aequipment.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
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
	std::map<StateRef<AgentType>, int> aliens = {{{state.get(), "AGENTTYPE_ANTHROPOD"}, 2}};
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

sp<BattleUnit> firstUnit(GameState &state, StateRef<Organisation> owner)
{
	for (auto &u : state.current_battle->units)
	{
		if (u.second->owner == owner && !u.second->isDead())
		{
			return u.second;
		}
	}
	LogError("No unit of {0}", owner.id);
	exit(EXIT_FAILURE);
}

void emptyHands(GameState &state, BattleUnit &unit)
{
	for (auto slot : {EquipmentSlotType::LeftHand, EquipmentSlotType::RightHand})
	{
		while (auto e = unit.agent->getFirstItemInSlot(slot))
		{
			unit.agent->removeEquipment(state, e);
		}
	}
}

void checkMindShield()
{
	auto state = startBattle();
	auto unit = firstUnit(*state, state->getPlayer());
	auto &psiDefence = unit->agent->modified_stats.psi_defence;
	const StateRef<AEquipmentType> shieldType = {state.get(), "AEQUIPMENTTYPE_MIND_SHIELD"};
	auto second = [&]() { unit->updateRegen(*state, TICKS_PER_SECOND); };

	emptyHands(*state, *unit);
	unit->agent->current_stats.psi_defence = 40;
	psiDefence = 40;
	auto right = unit->agent->addEquipmentByType(*state, shieldType, EquipmentSlotType::RightHand,
	                                             false);
	check(psiDefence == 40, "the shield acts at the next second");
	second();
	check(psiDefence == 70, format("a shield in hand gives +30 ({0})", psiDefence));
	unit->agent->addEquipmentByType(*state, shieldType, EquipmentSlotType::LeftHand, false);
	second();
	check(psiDefence == 70, format("two shields give +30 too ({0})", psiDefence));
	emptyHands(*state, *unit);
	second();
	check(psiDefence == 69, format("the bonus falls by 1 a second ({0})", psiDefence));
	for (int i = 0; i < 40; i++)
	{
		second();
	}
	check(psiDefence == 40, format("down to the base value ({0})", psiDefence));
	// The use button does nothing and a shield outside the hands gives nothing
	unit->agent->addEquipmentByType(*state, shieldType, EquipmentSlotType::RightHand, false);
	unit->useItem(*state, unit->agent->getFirstItemInSlot(EquipmentSlotType::RightHand));
	emptyHands(*state, *unit);
	check(unit->agent->addEquipmentByType(*state, shieldType, EquipmentSlotType::General, false) !=
	          nullptr,
	      "a shield in the backpack");
	second();
	check(psiDefence == 40, format("a shield in the backpack gives nothing ({0})", psiDefence));
	// At most 200
	emptyHands(*state, *unit);
	unit->agent->current_stats.psi_defence = 180;
	unit->agent->addEquipmentByType(*state, shieldType, EquipmentSlotType::LeftHand, false);
	second();
	check(psiDefence == 200, format("psi defence is at most 200 ({0})", psiDefence));
	(void)right;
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

	checkMindShield();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_mind_shield passed");
	return EXIT_SUCCESS;
}
