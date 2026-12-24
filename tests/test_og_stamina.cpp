// Stamina, as in the original (doc/battle-rules-spec.md 6)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battledoor.h"
#include "game/state/battle/battlescanner.h"
#include "game/state/battle/battleunit.h"
#include "game/state/battle/battleunitmission.h"
#include "game/state/gamestate.h"
#include "game/state/rules/aequipmenttype.h"
#include "game/state/shared/aequipment.h"
#include "game/state/shared/agent.h"
#include <cmath>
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

sp<GameState> prepare()
{
	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		exit(EXIT_FAILURE);
	}
	state->startGame();
	state->initState();
	state->current_battle = mksp<Battle>();
	state->current_battle->mode = Battle::Mode::TurnBased;
	state->current_battle->currentActiveOrganisation = state->getPlayer();
	state->current_battle->currentPlayer = state->getPlayer();
	return state;
}

// A soldier with fixed stats in a battle of its own, holding the given weapon in the right hand
struct Soldier
{
	sp<BattleUnit> unit;
	sp<Agent> agent;
	sp<AEquipment> weapon;
};

Soldier makeSoldier(GameState &state, const UString &weaponId, const UString &ammoId)
{
	Soldier s;
	auto agentRef =
	    state.agent_generator.createAgent(state, state.getPlayer(), AgentType::Role::Soldier);
	s.agent = agentRef;
	while (!s.agent->equipment.empty())
	{
		s.agent->removeEquipment(state, s.agent->equipment.front());
	}
	s.agent->current_stats.accuracy = 60;
	s.agent->current_stats.health = 40;
	s.agent->modified_stats = s.agent->current_stats;

	s.unit = mksp<BattleUnit>();
	s.unit->id = BattleUnit::generateObjectID(state);
	state.current_battle->units[s.unit->id] = s.unit;
	s.unit->agent = agentRef;
	s.unit->init(state);
	for (auto part :
	     {BodyPart::Body, BodyPart::Legs, BodyPart::Helmet, BodyPart::LeftArm, BodyPart::RightArm})
	{
		s.unit->fatalWounds[part] = 0;
	}

	s.weapon =
	    s.agent->addEquipmentByType(state, {&state, weaponId}, EquipmentSlotType::RightHand, false);
	auto clip = mksp<AEquipment>();
	clip->type = {&state, ammoId};
	clip->ammo = clip->type->max_ammo;
	s.weapon->loadAmmo(state, clip);
	return s;
}

// A soldier with the given TUs for the turn
Soldier withTU(GameState &state, int tu)
{
	auto s = makeSoldier(state, "AEQUIPMENTTYPE_MARSEC_M4000_MACHINE_GUN",
	                     "AEQUIPMENTTYPE_MARSEC_M4000_GUN_CLIP");
	s.agent->modified_stats.time_units = tu;
	s.unit->initialTU = tu;
	return s;
}

// Turn start: max(1, max / 64) per 9% of the TUs left (spec 6.1)
void checkRecovery()
{
	auto state = prepare();
	auto s = withTU(*state, 60);
	s.agent->current_stats.time_units = 60;
	s.agent->current_stats.stamina = 1000;
	check(s.unit->getTurnStaminaRecovery() == 110, "a rested unit recovers 11 x max / 64");
	s.agent->modified_stats.time_units = 6;
	check(s.unit->getTurnStaminaRecovery() == 10, "10% of the TUs left recovers max / 64");
	s.agent->modified_stats.time_units = 5;
	check(s.unit->getTurnStaminaRecovery() == 0, "below 9% nothing is recovered");
	s.agent->modified_stats.time_units = 60;
	s.agent->current_stats.stamina = 1920;
	check(s.unit->getTurnStaminaRecovery() == 330, "max / 64 on the original's scale");
	state->current_battle = nullptr;
}

// Drain by time in both modes, rest in real time only (spec 6.2)
void checkDrain()
{
	auto state = prepare();
	auto s = withTU(*state, 60);
	s.agent->current_stats.stamina = 1000;
	s.agent->modified_stats.stamina = 500;
	s.unit->current_movement_state = MovementState::Running;
	s.unit->current_body_state = BodyState::Standing;
	s.unit->updateStamina(*state, TICKS_PER_SECOND * 2);
	check(s.agent->modified_stats.stamina == 440, "running costs 3 a second in turn-based play");
	s.unit->exertion = true;
	s.unit->current_movement_state = MovementState::Normal;
	s.unit->current_body_state = BodyState::Prone;
	s.unit->updateStamina(*state, TICKS_PER_SECOND);
	check(s.agent->modified_stats.stamina == 420, "crawling and firing on the move cost 1 each");
	s.unit->current_movement_state = MovementState::None;
	s.unit->updateStamina(*state, TICKS_PER_SECOND);
	check(s.agent->modified_stats.stamina == 420, "no rest in turn-based play");
	state->current_battle->mode = Battle::Mode::RealTime;
	s.unit->updateStamina(*state, TICKS_PER_SECOND);
	check(s.agent->modified_stats.stamina == 430, "rest recovers max / 64 a second in real time");
	state->current_battle = nullptr;
}

// Movement speed for an exhausted crawl (spec 6.3)
void checkSpeed()
{
	auto state = prepare();
	auto s = withTU(*state, 60);
	while (!s.agent->equipment.empty())
	{
		s.agent->removeEquipment(*state, s.agent->equipment.front());
	}
	s.agent->current_stats.strength = 50;
	s.agent->current_stats.speed = 60;
	check(s.unit->getMovementSpeed() == 7, "speed is TU / 8, rounded up only above a half");
	s.agent->current_stats.speed = 61;
	check(s.unit->getMovementSpeed() == 8, "speed rounds up above a half");
	s.unit->fatalWounds[BodyPart::Legs] = 1;
	check(s.unit->getMovementSpeed() == 7, "a leg wound slows by 1");
	state->current_battle = nullptr;
}
// Step costs by mode and stamina, lifts and jumps (spec 6.3, 10)
void checkSteps()
{
	auto state = prepare();
	auto s = withTU(*state, 60);
	s.agent->current_stats.speed = 60;
	s.agent->modified_stats.stamina = 500;
	s.unit->current_body_state = BodyState::Standing;
	s.unit->movement_mode = MovementMode::Running;
	check(BattleUnitMission::getStepCost(*s.unit, 4.0f, false, true) == 2, "running pays half");
	s.agent->modified_stats.stamina = 199;
	check(BattleUnitMission::getStepCost(*s.unit, 4.0f, false, true) == 4,
	      "below stamina 20 running pays the walking cost");
	s.unit->current_body_state = BodyState::Prone;
	s.unit->movement_mode = MovementMode::Prone;
	check(BattleUnitMission::getStepCost(*s.unit, 4.0f, false, true) == 6, "crawling pays 1.5x");
	s.agent->modified_stats.stamina = 40;
	check(BattleUnitMission::getStepCost(*s.unit, 4.0f, false, true) == 14,
	      "an exhausted crawl pays speed / 2 times");
	check(BattleUnitMission::getStepCost(*s.unit, 4.0f, true, true) == 2,
	      "a gravity lift level costs 2 in every mode");
	s.unit->current_body_state = BodyState::Standing;
	s.unit->movement_mode = MovementMode::Walking;
	check(BattleUnitMission::getStepCost(*s.unit, 4.0f, true, true) == 2,
	      "a gravity lift level costs 2 walking too");
	check(BattleUnitMission::getJumpCost(false) == 8.0f, "a jump costs 8 walking");
	check(BattleUnitMission::getJumpCost(true) == 12.0f, "a diagonal jump costs 12 walking");
	state->current_battle = nullptr;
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

	checkRecovery();
	checkDrain();
	checkSpeed();
	checkSteps();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_stamina passed");
	return EXIT_SUCCESS;
}
