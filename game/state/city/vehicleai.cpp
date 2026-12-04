#include "game/state/city/vehicleai.h"
#include "framework/logger.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/vehicletype.h"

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
} // namespace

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

void VehicleAI::decide(GameState &state [[maybe_unused]], Vehicle &v)
{
	LogDebug("Vehicle AI: {0} profile {1} health {2} damage {3}", v.name, v.aiProfile, v.health,
	         v.damageSinceDecision);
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
	}
}

} // namespace OpenApoc
