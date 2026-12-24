#include "game/state/battle/ai/unitaibehavior.h"
#include "game/state/battle/ai/aidecision.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battleunit.h"
#include "game/state/battle/battleunitmission.h"
#include "game/state/gamestate.h"
#include "game/state/rules/agenttype.h"
#include "game/state/shared/aequipment.h"
#include "game/state/tilemap/tilemap.h"
#include "game/state/tilemap/tileobject_battleunit.h"

namespace OpenApoc
{

namespace
{
static const std::tuple<AIDecision, bool> NULLTUPLE2 = std::make_tuple(AIDecision(), false);
}

UnitAIBehavior::UnitAIBehavior() { type = Type::Behavior; }

void UnitAIBehavior::reset(GameState &, BattleUnit &) {}

bool UnitAIBehavior::canFireAt(GameState &state, BattleUnit &u, BattleUnit &target)
{
	// A hand weapon that can fire, has the target in range and a line to it
	for (auto &e : {u.agent->getFirstItemInSlot(EquipmentSlotType::RightHand),
	                u.agent->getFirstItemInSlot(EquipmentSlotType::LeftHand)})
	{
		if (e && e->canFire(state, target.position) && u.hasLineToUnit(target.shared_from_this()))
		{
			return true;
		}
	}
	return false;
}

Vec3<int> UnitAIBehavior::findFleeTile(GameState &state, BattleUnit &u, BattleUnit &threat)
{
	// The 9 x 9 tiles around the unit on its level (the original's turn-based window); the best
	// tile is out of the threat's line, far from it and near the unit, and reachable with the
	// TUs left (doc/battle-behaviour-spec.md 3)
	auto &map = *state.current_battle->map;
	const Vec3<int> from = u.position;
	const Vec3<int> threatPos = threat.position;
	BattleUnitTileHelper helper{map, u};
	Vec3<int> best = {-1, -1, -1};
	int bestScore = 0;
	for (int dx = -4; dx <= 4; dx++)
	{
		for (int dy = -4; dy <= 4; dy++)
		{
			const Vec3<int> pos = {from.x + dx, from.y + dy, from.z};
			if ((dx == 0 && dy == 0) || !map.tileIsValid(pos))
			{
				continue;
			}
			auto tile = map.getTile(pos);
			if (!tile->getCanStand(u.isLarge()) || tile->getUnitIfPresent(true, true))
			{
				continue;
			}
			const int distThreat =
			    std::max(std::abs(pos.x - threatPos.x), std::abs(pos.y - threatPos.y));
			const int distUnit = std::max(std::abs(dx), std::abs(dy));
			const bool exposed =
			    threat.hasLineToPosition(Vec3<float>(pos) + Vec3<float>{0.5f, 0.5f, 0.5f}, true);
			const int score = (exposed ? 0 : 100) + distThreat * 5 + (20 - distUnit) * 2;
			if (score <= bestScore)
			{
				continue;
			}
			float cost = 0.0f;
			auto path = map.findShortestPath(from, pos, 100, helper, false, false, true, false,
			                                 &cost, (float)u.agent->modified_stats.time_units);
			if (path.empty() || path.back() != pos ||
			    cost > (float)u.agent->modified_stats.time_units)
			{
				continue;
			}
			best = pos;
			bestScore = score;
		}
	}
	return best;
}

std::tuple<AIDecision, bool> UnitAIBehavior::think(GameState &state, BattleUnit &u, bool interrupt)
{
	// The behaviour setting decides a turn-based reaction (doc/battle-behaviour-spec.md 2): the
	// unit reacts to the unit in focus, which gave it the chance; units that cannot move
	// (chrysalis, queenspawn) neither turn nor move away
	auto &battle = *state.current_battle;
	active = interrupt && battle.mode == Battle::Mode::TurnBased &&
	         u.owner != battle.currentActiveOrganisation && u.focusUnit && u.isConscious() &&
	         u.agent->type->bodyType->allowed_movement_states.size() > 1;
	if (!active)
	{
		return NULLTUPLE2;
	}
	auto &threat = *u.focusUnit;
	// A threat within sight range that it has a line to but is not facing: turn to it, with more
	// than 4 TUs
	if (u.visibleUnits.find(u.focusUnit) == u.visibleUnits.end())
	{
		const auto diff = (Vec3<int>)threat.position - (Vec3<int>)u.position;
		const auto facing = BattleUnitMission::getFacing(u, (Vec3<int>)threat.position);
		if (u.agent->modified_stats.time_units <= 4 || u.facing == facing ||
		    u.goalFacing == facing || BattleUnit::getSightBudgetLeft(threat, diff) <= 0 ||
		    !u.hasLineToUnit(u.focusUnit.getSp(), true))
		{
			return std::make_tuple(AIDecision(), true);
		}
		auto movement = mksp<AIMovement>();
		movement->type = AIMovement::Type::Turn;
		movement->targetLocation = threat.position;
		return std::make_tuple(AIDecision(nullptr, movement), true);
	}
	bool flee = false;
	switch (u.behavior_mode)
	{
		case BattleUnit::BehaviorMode::Aggressive:
			// Fires only (the default AI's attack)
			return NULLTUPLE2;
		case BattleUnit::BehaviorMode::Normal:
			// Fires if it can, else moves away
			flee = !canFireAt(state, u, threat);
			break;
		case BattleUnit::BehaviorMode::Evasive:
			flee = true;
			break;
	}
	if (!flee)
	{
		return NULLTUPLE2;
	}
	auto target = findFleeTile(state, u, threat);
	if (target.x < 0)
	{
		// Nowhere to go: no reaction
		return std::make_tuple(AIDecision(), true);
	}
	auto movement = mksp<AIMovement>();
	movement->type = AIMovement::Type::TakeCover;
	movement->targetLocation = target;
	return std::make_tuple(AIDecision(nullptr, movement), true);
}
} // namespace OpenApoc
