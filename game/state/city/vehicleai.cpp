#include "game/state/city/vehicleai.h"
#include "framework/logger.h"
#include "game/state/city/agentmission.h"
#include "game/state/city/building.h"
#include "game/state/city/vehicle.h"
#include "game/state/city/vehiclemission.h"
#include "game/state/city/vequipment.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/rules/city/vequipmenttype.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
#include <cmath>
#include <limits>

namespace OpenApoc
{

namespace
{
// The original staggers the decisions by vehicle record; OpenApoc spreads them by name over the
// 18 original ticks of the interval
unsigned decisionPhase(const Vehicle &v)
{
	uint32_t hash = 2166136261u;
	for (const char c : v.name)
	{
		hash = (hash ^ static_cast<uint8_t>(c)) * 16777619u;
	}
	return fromOriginalTicks(hash % (VehicleAI::DECISION_INTERVAL / TICKS_MULTIPLIER));
}

Vec3<int> tileOf(const Vehicle &v)
{
	return {static_cast<int>(std::floor(v.position.x)), static_cast<int>(std::floor(v.position.y)),
	        static_cast<int>(std::floor(v.position.z))};
}

// Transtellar taxis carrying X-COM agents are never targets, unless Transtellar is hostile
// (spec 4)
bool sparedTaxi(GameState &state, const Vehicle &v, const Vehicle &candidate)
{
	if (candidate.owner.id != "ORG_TRANSTELLAR" || VehicleAI::hostile(candidate.owner, v.owner))
	{
		return false;
	}
	for (const auto &a : candidate.currentAgents)
	{
		if (a->owner == state.getPlayer())
		{
			return true;
		}
	}
	return false;
}

} // namespace

// Parked armed flyers of the organisations take off when they pick a target, ordered back to the
// same building (spec 4)
void VehicleAI::scramble(GameState &state, Vehicle &v)
{
	if (v.tileObject || !v.currentBuilding || v.owner == state.getPlayer() || !v.canDefend() ||
	    v.getTopSpeed() <= 0 || v.type->isGround() || !v.missions.empty())
	{
		return;
	}
	auto building = v.currentBuilding;
	LogDebug("Vehicle AI: {0} scrambles from {1}", v.name, building.id);
	v.setMission(state, VehicleMission::takeOff(v));
	v.addMission(state, VehicleMission::gotoBuilding(state, v, building), true);
}

bool VehicleAI::hostile(const StateRef<Organisation> &ours, const StateRef<Organisation> &theirs)
{
	return ours->getRelationTo(theirs) <= -50.0f;
}

bool VehicleAI::allied(const StateRef<Organisation> &ours, const StateRef<Organisation> &theirs)
{
	return ours->getRelationTo(theirs) >= 75.0f;
}

int VehicleAI::tileDistance(const Vehicle &a, const Vehicle &b)
{
	const auto pa = tileOf(a), pb = tileOf(b);
	const int dx = std::abs(pa.x - pb.x), dy = std::abs(pa.y - pb.y);
	return 2 * std::max(dx, dy) + std::min(dx, dy);
}

int VehicleAI::fineBoxDistance(const Vehicle &a, const Vehicle &b)
{
	const auto d = a.position - b.position;
	return static_cast<int>(
	    std::max({std::abs(d.x) * 32.0f, std::abs(d.y) * 32.0f, std::abs(d.z) * 16.0f}));
}

bool VehicleAI::canBeTargeted(const Vehicle &v)
{
	return v.tileObject && !v.isDead() && !v.crashed && !v.falling && !v.sliding &&
	       v.health > v.type->crash_health;
}

StateRef<Vehicle> VehicleAI::orderedVehicle(const Vehicle &v)
{
	for (const auto &m : v.missions)
	{
		if (m.type == VehicleMission::MissionType::TakeOff ||
		    m.type == VehicleMission::MissionType::Land)
		{
			continue;
		}
		if (m.type == VehicleMission::MissionType::AttackVehicle ||
		    m.type == VehicleMission::MissionType::FollowVehicle)
		{
			return m.targetVehicle;
		}
		break;
	}
	return {};
}

int VehicleAI::targetScore(const Vehicle &v, const Vehicle &candidate)
{
	int score = -fineBoxDistance(v, candidate);
	if (candidate.aiTarget == &v)
	{
		score += 200;
	}
	const int shield = v.getMaxShield();
	for (const auto &e : candidate.equipment)
	{
		if (e->type->type == EquipmentSlotType::VehicleWeapon)
		{
			score += 10 * (e->type->damage - shield);
		}
	}
	return score;
}

void VehicleAI::chooseTarget(GameState &state, Vehicle &v)
{
	const auto &profile = v.getAIProfile(state);
	const int range = 2 * profile.detectionRange;
	StateRef<Vehicle> target;

	// The standing order's vehicle: Evasive and Defensive only take it when hostile
	auto ordered = orderedVehicle(v);
	if (ordered && canBeTargeted(*ordered) && ordered->owner != v.owner &&
	    (hostile(v.owner, ordered->owner) || v.aiProfile == VehicleAIProfile::STANDARD ||
	     v.aiProfile == VehicleAIProfile::AGGRESSIVE))
	{
		target = ordered;
	}
	else if (profile.looksForTargets)
	{
		int bestScore = std::numeric_limits<int>::min();
		for (auto &pair : state.vehicles)
		{
			auto &c = *pair.second;
			if (&c == &v || c.city != v.city || !canBeTargeted(c) || !hostile(v.owner, c.owner) ||
			    tileDistance(v, c) > range || sparedTaxi(state, v, c))
			{
				continue;
			}
			const int score = targetScore(v, c);
			if (score > bestScore)
			{
				bestScore = score;
				target = {&state, pair.first};
			}
		}
	}
	else if (v.lastAttacker && canBeTargeted(*v.lastAttacker) &&
	         tileDistance(v, *v.lastAttacker) <= range)
	{
		// Only answers fire
		target = v.lastAttacker;
	}

	v.aiTarget = target;
	if (target)
	{
		scramble(state, v);
	}
}

bool VehicleAI::decisionDue(const GameState &state, const Vehicle &v, unsigned ticks)
{
	// This update runs the ticks after the current time; due when they cross the vehicle's slot
	const uint64_t start = state.gameTime.getTicks() + DECISION_INTERVAL - decisionPhase(v);
	return (start + ticks) / DECISION_INTERVAL > start / DECISION_INTERVAL;
}

void VehicleAI::updateMemory(Vehicle &v, unsigned ticks)
{
	for (auto it = v.firedAtByType.begin(); it != v.firedAtByType.end();)
	{
		if (it->second <= ticks)
		{
			it = v.firedAtByType.erase(it);
		}
		else
		{
			it->second -= ticks;
			it++;
		}
	}
}

void VehicleAI::update(GameState &state, Vehicle &v, unsigned ticks)
{
	if (decisionDue(state, v, ticks))
	{
		decide(state, v);
	}
}

void VehicleAI::decide(GameState &state, Vehicle &v)
{
	chooseTarget(state, v);
	LogDebug("Vehicle AI: {0} profile {1} health {2} damage {3} target {4}", v.name, v.aiProfile,
	         v.health, v.damageSinceDecision, v.aiTarget ? v.aiTarget->name : UString("none"));
	v.damageSinceDecision = 0;
}

void VehicleAI::recordShot(GameState &state, Vehicle &target, Vehicle &attacker)
{
	target.lastAttacker = {&state, attacker.shared_from_this()};
	target.firedAtByType[attacker.type->aiTypeIndex] = FIRED_AT_MEMORY;
}

void VehicleAI::recordDamage(Vehicle &v, int damage) { v.damageSinceDecision += damage; }

bool VehicleAI::firedAtByType(const Vehicle &v, int aiTypeIndex)
{
	return v.firedAtByType.find(aiTypeIndex) != v.firedAtByType.end();
}

void VehicleAI::forget(GameState &state, const UString &vehicleId)
{
	for (auto &pair : state.vehicles)
	{
		auto &v = *pair.second;
		if (v.lastAttacker.id == vehicleId)
		{
			v.lastAttacker.clear();
		}
		if (v.aiTarget.id == vehicleId)
		{
			v.aiTarget.clear();
		}
	}
}

} // namespace OpenApoc
