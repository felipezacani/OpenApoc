#pragma once

#include "game/state/gametime.h"
#include "library/strings.h"

namespace OpenApoc
{

class GameState;
class Vehicle;

// The vehicle AI spec counts the original's ticks (36 a second); OpenApoc runs TICKS_MULTIPLIER
// times as many. Every original tick count goes through this.
constexpr unsigned fromOriginalTicks(unsigned ticks) { return ticks * TICKS_MULTIPLIER; }

// The original game's city vehicle AI (doc/vehicle-ai-spec.md), shared by every vehicle and
// steered by its behaviour profile (Vehicle::aiProfile). The decisions live here; the vehicle
// keeps the memory they read and OpenApoc's mover and weapons carry them out.
class VehicleAI
{
  public:
	// A decision every 18 original ticks (half a second), staggered over the vehicles (spec 3)
	static constexpr unsigned DECISION_INTERVAL = fromOriginalTicks(18);
	// "Was fired at by this type" lasts 35 original ticks (spec 2, 7)
	static constexpr unsigned FIRED_AT_MEMORY = fromOriginalTicks(35);

	// Every tick, for every vehicle in the current city: the memory timers
	static void updateMemory(Vehicle &v, unsigned ticks);
	// Every tick, for a vehicle out in the current city and not under stasis: the decision when its
	// turn comes
	static void update(GameState &state, Vehicle &v, unsigned ticks);
	// The half-second decision step (spec 3)
	static void decide(GameState &state, Vehicle &v);
	// True when this update's ticks reach the vehicle's turn to decide
	static bool decisionDue(const GameState &state, const Vehicle &v, unsigned ticks);

	// A weapon of `attacker` was fired at `target`: the target remembers it (spec 7)
	static void recordShot(GameState &state, Vehicle &target, Vehicle &attacker);
	// Damage to the health, for the emergency teleport (spec 8)
	static void recordDamage(Vehicle &v, int damage);
	// `v` was fired at by a vehicle of the type with this AI index within the memory
	static bool firedAtByType(const Vehicle &v, int aiTypeIndex);
	// A vehicle is gone: forget it wherever it is remembered
	static void forget(GameState &state, const UString &vehicleId);
};

} // namespace OpenApoc
