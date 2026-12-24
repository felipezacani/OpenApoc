#include "game/state/battle/ai/unitailowmorale.h"
#include "game/state/battle/ai/aidecision.h"
#include "game/state/battle/ai/aitype.h"
#include "game/state/battle/ai/unitaibehavior.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battleunit.h"
#include "game/state/gamestate.h"
#include "game/state/shared/aequipment.h"

namespace OpenApoc
{

namespace
{
static const std::tuple<AIDecision, bool> NULLTUPLE2 = std::make_tuple(AIDecision(), false);
}

UnitAILowMorale::UnitAILowMorale() { type = Type::LowMorale; }

void UnitAILowMorale::reset(GameState &, BattleUnit &) { ticksActionAvailable = 0; }

// A unit in a low morale state takes no orders and is left out of the other AIs. What it does at
// each morale check is BattleUnit::applyMoraleState; between checks it only shoots, as the
// original's engine has every unit shoot that may (doc/morale-spec.md section 4)
std::tuple<AIDecision, bool> UnitAILowMorale::think(GameState &state, BattleUnit &u, bool interrupt)
{
	std::ignore = interrupt;
	switch (u.getAIType())
	{
		case AIType::PanicFreeze:
		case AIType::PanicRun:
		case AIType::Berserk:
			active = true;
			break;
		case AIType::None:
		case AIType::Civilian:
		case AIType::Loner:
		case AIType::Group:
			active = false;
			break;
	}
	if (!active)
	{
		return NULLTUPLE2;
	}

	if (state.current_battle->mode == Battle::Mode::TurnBased)
	{
		u.actLowMoraleTurnBased(state);
		return std::make_tuple(AIDecision(), true);
	}

	// Real time: a panicked unit (state 1, behaviour safe) takes the engine's positioning like
	// any other unit (doc/battle-behaviour-spec.md 4)
	if (u.moraleState == MoraleState::Panic)
	{
		UnitAIBehavior::positioningDue(state, u);
	}
	// A unit allowed to fire shoots at the engine's target choice; a berserk unit firing at a
	// random spot turns to an enemy as soon as there is one
	if (u.fire_permission_mode == BattleUnit::FirePermissionMode::CeaseFire ||
	    (u.isAttacking() && u.targetingMode == BattleUnit::TargetingMode::Unit))
	{
		return std::make_tuple(AIDecision(), true);
	}
	auto e1 = u.agent->getFirstItemInSlot(EquipmentSlotType::LeftHand);
	auto e2 = u.agent->getFirstItemInSlot(EquipmentSlotType::RightHand);
	if (!(e1 && e1->canFire(state)) && !(e2 && e2->canFire(state)))
	{
		return std::make_tuple(AIDecision(), true);
	}
	auto target = u.getLowMoraleTarget(state);
	if (!target || u.canAttackUnit(state, target) == WeaponStatus::NotFiring)
	{
		return std::make_tuple(AIDecision(), true);
	}
	auto decision = AIDecision();
	decision.action = mksp<AIAction>();
	decision.action->type = AIAction::Type::AttackWeaponUnit;
	decision.action->targetUnit = {&state, target->id};
	decision.action->weaponStatus = WeaponStatus::FiringBothHands;
	return std::make_tuple(decision, true);
}
} // namespace OpenApoc
