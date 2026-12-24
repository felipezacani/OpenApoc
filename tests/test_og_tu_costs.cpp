// Time unit costs, as in the original (doc/battle-rules-spec.md 3)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battledoor.h"
#include "game/state/battle/battlescanner.h"
#include "game/state/battle/battleunit.h"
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

// Percentage costs are in quarter percent and at least 1 (spec 3.1, 3.2)
void checkPercentages()
{
	auto state = prepare();
	auto s = withTU(*state, 60);
	check(s.unit->getPickupCost() == 6, "pick-up is 10%");
	check(s.unit->getMedikitCost() == 22, "medikit is 37.5%");
	check(s.unit->getTeleporterCost() == 33, "teleporter is 55%");
	const int f = s.weapon->getPayloadType()->fire_delay / TICKS_MULTIPLIER;
	check(s.weapon->getFireCost(WeaponAimingMode::Aimed, 60) == std::max(1, 60 * 4 * f / 400),
	      "aimed shot is F%");
	check(s.weapon->getFireCost(WeaponAimingMode::Auto, 60) == std::max(1, 60 * f / 400),
	      "auto shot is F/4 %, in quarter percent");
	auto low = withTU(*state, 5);
	check(low.unit->getPickupCost() == 1, "a percentage cost is at least 1 TU");
	check(low.weapon->getFireCost(WeaponAimingMode::Auto, 5) >= 1, "a shot costs at least 1 TU");
	state->current_battle = nullptr;
}

// A throw costs 20% (spec 3.2)
void checkThrow()
{
	auto state = prepare();
	auto s = withTU(*state, 60);
	check(s.unit->getThrowCost() == 12, "a throw costs 20% of the turn's TUs");
	state->current_battle = nullptr;
}

// Each stance step costs 10% (spec 3.3)
void checkStance()
{
	auto state = prepare();
	auto s = withTU(*state, 60);
	check(s.unit->getBodyStateChangeCost(BodyState::Standing, BodyState::Kneeling) == 6,
	      "kneeling costs 10%");
	check(s.unit->getBodyStateChangeCost(BodyState::Kneeling, BodyState::Prone) == 6,
	      "kneeling to prone costs 10%");
	check(s.unit->getBodyStateChangeCost(BodyState::Prone, BodyState::Standing) == 12,
	      "prone to standing is two steps");
	check(s.unit->getBodyStateChangeCost(BodyState::Standing, BodyState::Flying) == 0,
	      "taking off is no stance change");
	auto strong = withTU(*state, 120);
	check(strong.unit->getBodyStateChangeCost(BodyState::Standing, BodyState::Kneeling) == 12,
	      "the stance cost grows with the turn's TUs");
	state->current_battle = nullptr;
}

// Reserves: three auto shots, a snap or an aimed shot plus 4 TU, kneeling 10% (spec 3.4), and
// the message that switches the fire mode (spec 3.5)
void checkReserve()
{
	auto state = prepare();
	auto s = withTU(*state, 60);
	const int f = s.weapon->getPayloadType()->fire_delay / TICKS_MULTIPLIER;
	auto &u = *s.unit;
	u.reserve_shot_mode = ReserveShotMode::Auto;
	check(u.getReserveCost(*state, false, false) == 60 * 3 * f / 400 + 4,
	      "auto reserve holds three auto shots and 4 TU");
	u.reserve_shot_mode = ReserveShotMode::Snap;
	check(u.getReserveCost(*state, false, false) == 60 * 2 * f / 400 + 4,
	      "snap reserve holds a snap shot and 4 TU");
	u.reserve_shot_mode = ReserveShotMode::Aimed;
	check(u.getReserveCost(*state, false, false) == 60 * 4 * f / 400 + 4,
	      "aimed reserve holds an aimed shot and 4 TU");
	u.reserve_kneel_mode = KneelingMode::Kneeling;
	check(u.getReserveCost(*state, false, false) == 60 * (4 * f + 40) / 400 + 4,
	      "the kneel reserve adds 10%, in the same quarter-percent sum");
	u.reserve_shot_mode = ReserveShotMode::None;
	check(u.getReserveCost(*state, false, false) == 6, "the kneel reserve alone is 10%");

	// An action that only the reserve blocks fails, shows the message once and switches the fire
	// mode to the reserved one
	u.reserve_kneel_mode = KneelingMode::None;
	u.reserve_shot_mode = ReserveShotMode::Aimed;
	u.fire_aiming_mode = WeaponAimingMode::Auto;
	const int reserve = u.getReserveCost(*state, false, false);
	u.agent->modified_stats.time_units = reserve + 2;
	check(!u.spendTU(*state, 3), "the reserve blocks a 3 TU action");
	check(u.agent->modified_stats.time_units == reserve + 2, "nothing is spent");
	check(u.reserveMessageShown, "the reserve message is shown");
	check(u.fire_aiming_mode == WeaponAimingMode::Aimed,
	      "the fire mode is set to the reserved one");
	check(u.spendTU(*state, 2), "an action that leaves the reserve goes ahead");
	state->current_battle = nullptr;
}

// A leg wound costs a humanoid 10 TU a turn; at least 10 (spec 3.6)
void checkLegWound()
{
	auto state = prepare();
	auto s = withTU(*state, 60);
	auto &u = *s.unit;
	u.agent->updateModifiedStats();
	const int full = u.agent->modified_stats.speed;
	u.beginTurn(*state);
	check(u.initialTU == full, "an unwounded soldier gets its full TUs");
	u.fatalWounds[BodyPart::Legs] = 1;
	u.beginTurn(*state);
	check(u.initialTU == std::max(10, full - 10), "a leg wound costs 10 TU");
	u.agent->current_stats.speed = 5;
	u.agent->updateModifiedStats();
	u.beginTurn(*state);
	check(u.initialTU == 10, "a unit never has fewer than 10 TU");
	check(StateRef<AgentType>(state.get(), "AGENTTYPE_MULTIWORM")->bodyKind == 2,
	      "a Multiworm is not humanoid");
	check(StateRef<AgentType>(state.get(), "AGENTTYPE_ANTHROPOD")->bodyKind == 1,
	      "an Anthropod is humanoid");
	state->current_battle = nullptr;
}

// Actions refused for lack of TUs, and the psi attempt's cost (spec 3.7)
void checkActions()
{
	auto state = prepare();
	auto s = withTU(*state, 60);
	check(s.unit->getPsiAttemptCost() == 6, "a psi attempt is 10%");
	check(s.unit->checkActionTU(*state, s.unit->getThrowCost(), "throw: "),
	      "a unit with the TUs may act");
	s.agent->modified_stats.time_units = 5;
	check(!s.unit->checkActionTU(*state, s.unit->getThrowCost(), "throw: "),
	      "a unit without the TUs is refused");
	s.agent->modified_stats.psi_energy = 100;
	check(!s.unit->orderPsiAttack(*state, {}, PsiStatus::Panic, {}),
	      "no psi attempt without its TUs");
	check(s.agent->modified_stats.time_units == 5 && s.agent->modified_stats.psi_energy == 100,
	      "a refused attempt costs nothing");
	state->current_battle->mode = Battle::Mode::RealTime;
	check(s.unit->checkActionTU(*state, s.unit->getThrowCost(), "throw: "),
	      "real time has no TU check");
	state->current_battle = nullptr;
}

// What a reaction needs (behaviour spec 1)
void checkReactionCost()
{
	auto state = prepare();
	auto s = withTU(*state, 60);
	s.agent->current_stats.time_units = 60;
	s.unit->behavior_mode = BattleUnit::BehaviorMode::Evasive;
	s.agent->modified_stats.time_units = 2;
	check(Battle::canAffordReaction(*s.unit), "a safe unit reacts with 2 TUs");
	s.agent->modified_stats.time_units = 1;
	check(!Battle::canAffordReaction(*s.unit), "but not with 1");
	s.unit->behavior_mode = BattleUnit::BehaviorMode::Aggressive;
	s.unit->fire_aiming_mode = WeaponAimingMode::Aimed;
	const int shot = s.weapon->getFireCost(WeaponAimingMode::Aimed, 60);
	s.agent->modified_stats.time_units = shot;
	check(Battle::canAffordReaction(*s.unit), "an aggressive unit needs a shot's TUs");
	s.agent->modified_stats.time_units = shot - 1;
	check(!Battle::canAffordReaction(*s.unit), "and no less");
	state->current_battle = nullptr;
}

// Turn-based: switching a medikit on stops the gun firing from the other hand (rules spec 11)
void checkOtherHand()
{
	auto state = prepare();
	auto s = withTU(*state, 60);
	auto kit = s.agent->addEquipmentByType(*state, {state.get(), "AEQUIPMENTTYPE_MEDI-KIT"},
	                                       EquipmentSlotType::LeftHand, false);
	check(kit != nullptr, "the medikit is in the left hand");
	s.unit->weaponStatus = WeaponStatus::FiringRightHand;
	s.unit->useItem(*state, kit);
	check(s.unit->weaponStatus == WeaponStatus::NotFiring,
	      "turn-based: the gun in the other hand stops");
	kit->inUse = false;
	state->current_battle->mode = Battle::Mode::RealTime;
	s.unit->weaponStatus = WeaponStatus::FiringRightHand;
	s.unit->useItem(*state, kit);
	check(s.unit->weaponStatus == WeaponStatus::FiringRightHand, "real time: it keeps firing");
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

	checkPercentages();
	checkThrow();
	checkStance();
	checkReserve();
	checkLegWound();
	checkActions();
	checkReactionCost();
	checkOtherHand();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_tu_costs passed");
	return EXIT_SUCCESS;
}
