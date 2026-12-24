// A psionic panic link lowers morale and does no stun damage, as in the original
// (doc/morale-spec.md, "Psionic links")
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battleunit.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/aequipmenttype.h"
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

void checkPanicStep()
{
	auto state = startBattle();
	auto attacker = firstUnit(*state, state->getAliens());
	auto target = firstUnit(*state, state->getPlayer());
	target->stunDamage = 0;
	target->agent->modified_stats.morale = 50;
	// One step of a running panic link (not its first impact)
	target->applyPsiAttack(*state, *attacker, PsiStatus::Panic, nullptr, false);
	check(target->stunDamage == 0, format("a panic step deals no stun ({0})", target->stunDamage));
	check(target->agent->modified_stats.morale == 42,
	      format("a panic step costs 8 morale in real time (morale {0})",
	             target->agent->modified_stats.morale));
	// A stun step still stuns
	target->applyPsiAttack(*state, *attacker, PsiStatus::Stun, nullptr, false);
	check(target->stunDamage == 8, format("a stun step stuns by 8 ({0})", target->stunDamage));
	check(TICKS_PER_PSI_CHECK == 76, "a link acts every 19 original ticks");
}

void checkTurnBased()
{
	auto state = startBattle();
	state->current_battle->mode = Battle::Mode::TurnBased;
	auto attacker = firstUnit(*state, state->getAliens());
	auto target = firstUnit(*state, state->getPlayer());
	StateRef<AEquipmentType> bender;
	for (auto &e : state->agent_equipment)
	{
		if (e.second->type == AEquipmentType::Type::MindBender)
		{
			bender = {state.get(), e.first};
			break;
		}
	}
	check((bool)bender, "a mind bender");
	for (auto slot : {EquipmentSlotType::LeftHand, EquipmentSlotType::RightHand})
	{
		while (auto e = attacker->agent->getFirstItemInSlot(slot))
		{
			attacker->agent->removeEquipment(*state, e);
		}
	}
	attacker->agent->addEquipmentByType(*state, bender, EquipmentSlotType::RightHand, false);
	// A panic link that has taken hold
	attacker->psiTarget = {state.get(), target->id};
	attacker->psiStatus = PsiStatus::Panic;
	attacker->psiItem = bender;
	attacker->ticksAccumulatedToNextPsiCheck = 0;
	target->psiAttackers[attacker->id] = PsiStatus::Panic;
	attacker->agent->modified_stats.psi_energy = 100;
	target->agent->modified_stats.morale = 100;
	// Nothing happens during the turn
	attacker->updatePsi(*state, TICKS_PER_SECOND * 10);
	check(target->agent->modified_stats.morale == 100, "no link steps during a turn");
	// Between rounds a link steps 21 times (400 original ticks, a step every 19): a probe link
	// pays 3 a step
	attacker->psiStatus = PsiStatus::Probe;
	target->psiAttackers[attacker->id] = PsiStatus::Probe;
	attacker->updatePsi(*state, TICKS_SIMULATED_PER_TB_ROUND);
	check(attacker->agent->modified_stats.psi_energy == 100 - 21 * 3,
	      format("21 steps a round ({0} energy left)", attacker->agent->modified_stats.psi_energy));
	// The panic link acts at the start of the attacker's turn
	attacker->psiStatus = PsiStatus::Panic;
	target->psiAttackers[attacker->id] = PsiStatus::Panic;
	attacker->updateTB(*state);
	check(target->agent->modified_stats.morale < 100, "the link acts between rounds");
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

	checkPanicStep();
	checkTurnBased();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_psi_panic passed");
	return EXIT_SUCCESS;
}
