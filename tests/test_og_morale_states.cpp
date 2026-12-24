// What units do in the low morale states, as in the original (doc/morale-spec.md section 4)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battleunit.h"
#include "game/state/battle/battleunitmission.h"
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

sp<BattleUnit> firstAlien(GameState &state)
{
	for (auto &u : state.current_battle->units)
	{
		if (u.second->owner == state.getAliens() && !u.second->isDead())
		{
			return u.second;
		}
	}
	LogError("No alien");
	exit(EXIT_FAILURE);
}

void setUp(BattleUnit &u)
{
	u.moraleState = MoraleState::Normal;
	u.behavior_mode = BattleUnit::BehaviorMode::Normal;
	u.fire_permission_mode = BattleUnit::FirePermissionMode::AtWill;
	u.fire_aiming_mode = WeaponAimingMode::Snap;
	u.movement_mode = MovementMode::Walking;
}

bool hasWeapon(GameState &state, BattleUnit &u)
{
	auto e1 = u.agent->getFirstItemInSlot(EquipmentSlotType::LeftHand);
	auto e2 = u.agent->getFirstItemInSlot(EquipmentSlotType::RightHand);
	return (e1 && e1->canFire(state)) || (e2 && e2->canFire(state));
}

void checkPanic()
{
	auto state = startBattle();
	auto unit = firstUnit(*state, state->getPlayer());
	setUp(*unit);
	unit->setMoraleState(*state, MoraleState::Panic);
	check(unit->moraleState == MoraleState::Panic, "panicked");
	check(unit->movement_mode == MovementMode::Running, "a panicked unit runs");
	check(unit->behavior_mode == BattleUnit::BehaviorMode::Evasive, "behaviour safe");
	check(unit->fire_permission_mode == BattleUnit::FirePermissionMode::AtWill &&
	          unit->fire_aiming_mode == WeaponAimingMode::Snap,
	      "the fire mode is kept");
	unit->endLowMorale(*state);
	check(unit->movement_mode == MovementMode::Walking &&
	          unit->behavior_mode == BattleUnit::BehaviorMode::Normal,
	      "the settings come back");
	// Back to normal adds 20 with no cap at 100
	unit->setMoraleState(*state, MoraleState::Panic);
	unit->agent->modified_stats.morale = 95;
	unit->checkMorale(*state, false);
	check(
	    unit->moraleState == MoraleState::Normal && unit->agent->modified_stats.morale == 115,
	    format("back to normal at 95 morale gives 115 ({0})", unit->agent->modified_stats.morale));
}

void checkPanicRun()
{
	auto state = startBattle();
	auto &battle = *state->current_battle;
	auto unit = firstUnit(*state, state->getPlayer());
	auto alien = firstAlien(*state);
	battle.visibleUnits[unit->owner].insert({state.get(), alien->id});
	setUp(*unit);
	auto destination = unit->getPanicRunDestination(*state);
	unit->setMoraleState(*state, MoraleState::PanicRun);
	check(unit->fire_permission_mode == BattleUnit::FirePermissionMode::CeaseFire,
	      "a unit running away does not fire");
	check(unit->movement_mode == MovementMode::Running, "it runs");
	// An isolated block leaves nowhere to run to
	if (destination)
	{
		const int start =
		    battle.getLosBlockID(unit->position.x, unit->position.y, unit->position.z);
		check(battle.getLosBlockID(destination->x, destination->y, destination->z) != start,
		      "another block");
		bool going = false;
		for (auto &m : unit->missions)
		{
			going = going || m->type == BattleUnitMission::Type::GotoLocation;
		}
		check(going, "it runs there");
	}
}

void checkBerserk()
{
	auto state = startBattle();
	auto &battle = *state->current_battle;
	auto unit = firstUnit(*state, state->getPlayer());
	check(hasWeapon(*state, *unit), "the soldier has a weapon");
	battle.visibleEnemies[unit->owner].clear();
	setUp(*unit);
	unit->setMoraleState(*state, MoraleState::Berserk);
	check(unit->moraleState == MoraleState::Berserk, "berserk");
	check(unit->behavior_mode == BattleUnit::BehaviorMode::Aggressive &&
	          unit->fire_aiming_mode == WeaponAimingMode::Auto,
	      "aggressive, automatic fire");
	const Vec3<int> pos = unit->position;
	const auto d = unit->targetTile - pos;
	check(unit->isAttacking() && unit->targetingMode != BattleUnit::TargetingMode::Unit,
	      "with no target it fires at a spot");
	check(std::abs(d.x) <= 10 && std::abs(d.y) <= 10 && std::abs(d.z) <= 1,
	      format("up to 10 tiles away and a level up or down ({0} {1} {2})", d.x, d.y, d.z));
	// The state runs again at each check: without a weapon it turns into frozen
	for (auto slot : {EquipmentSlotType::LeftHand, EquipmentSlotType::RightHand})
	{
		while (auto e = unit->agent->getFirstItemInSlot(slot))
		{
			unit->agent->removeEquipment(*state, e);
		}
	}
	unit->agent->modified_stats.morale = 0;
	unit->checkMorale(*state, false);
	check(unit->moraleState == MoraleState::PanicFreeze, "a berserk unit without a weapon freezes");
	unit->agent->modified_stats.morale = 31;
	unit->checkMorale(*state, false);
	check(unit->behavior_mode == BattleUnit::BehaviorMode::Normal &&
	          unit->fire_aiming_mode == WeaponAimingMode::Snap,
	      "the settings from before the first state come back");
}

void checkFrozen()
{
	auto state = startBattle();
	auto unit = firstUnit(*state, state->getPlayer());
	setUp(*unit);
	const Vec3<int> pos = unit->position;
	const int step = pos.x < state->current_battle->size.x / 2 ? 5 : -5;
	Vec3<int> goal = pos + Vec3<int>{step, 0, 0};
	unit->setMission(*state, BattleUnitMission::gotoLocation(*unit, goal));
	check(!unit->missions.empty(), "the soldier is on its way");
	goal = unit->missions.front()->targetLocation;
	unit->setMoraleState(*state, MoraleState::PanicFreeze);
	check(unit->fire_permission_mode == BattleUnit::FirePermissionMode::CeaseFire &&
	          unit->behavior_mode == BattleUnit::BehaviorMode::Evasive,
	      "a frozen unit does not fire");
	check(unit->moraleHasGoal && unit->moraleGoal == goal, "it keeps where it was going");
	for (auto &m : unit->missions)
	{
		if (m->type == BattleUnitMission::Type::GotoLocation)
		{
			check(m->targetLocation != goal, "and stops");
		}
	}
	unit->endLowMorale(*state);
	bool going = false;
	for (auto &m : unit->missions)
	{
		going = going ||
		        (m->type == BattleUnitMission::Type::GotoLocation && m->targetLocation == goal);
	}
	check(going, "when it recovers it goes on there");
}

void checkTurnBased()
{
	auto state = startBattle();
	auto &battle = *state->current_battle;
	battle.mode = Battle::Mode::TurnBased;
	auto unit = firstUnit(*state, state->getPlayer());
	battle.currentActiveOrganisation = unit->owner;
	setUp(*unit);
	unit->agent->modified_stats.time_units = 40;
	unit->setMoraleState(*state, MoraleState::PanicFreeze);
	check(unit->moraleActionPending, "the state acts in the unit's turn");
	unit->actLowMoraleTurnBased(*state);
	check(unit->agent->modified_stats.time_units == 0, "a frozen unit's turn is over");

	auto other = firstUnit(*state, state->getPlayer());
	for (auto &u : battle.units)
	{
		if (u.second->owner == unit->owner && u.second != unit && !u.second->isDead() &&
		    hasWeapon(*state, *u.second))
		{
			other = u.second;
			break;
		}
	}
	check(other != unit, "a second soldier with a weapon");
	setUp(*other);
	other->agent->modified_stats.time_units = other->agent->current_stats.time_units;
	battle.visibleEnemies[other->owner].clear();
	other->setMoraleState(*state, MoraleState::Berserk);
	check(!other->isAttacking(), "in turn-based play the berserk unit waits for its turn");
	other->actLowMoraleTurnBased(*state);
	check(other->isAttacking() && (int)other->targetTile.z == (int)other->position.z,
	      "then it fires at a spot on its level");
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

	checkPanic();
	checkPanicRun();
	checkBerserk();
	checkFrozen();
	checkTurnBased();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_morale_states passed");
	return EXIT_SUCCESS;
}
