#pragma once

#include "game/state/stateobject.h"
#include "library/sp.h"
#include "library/vec.h"
#include <vector>

// The original's explosion model: doc/explosions-and-hazards-spec.md 2

namespace OpenApoc
{
class GameState;
class DamageType;
class Organisation;
class BattleUnit;

// The 21 x 21 x 13 blast grid of spec 2.2. Grid cell (11, 11, 7) is the centre tile.
class BattleExplosionGrid
{
  public:
	static constexpr int SIZE_X = 21;
	static constexpr int SIZE_Y = 21;
	static constexpr int SIZE_Z = 13;
	static constexpr int CENTRE_X = 11;
	static constexpr int CENTRE_Y = 11;
	static constexpr int CENTRE_Z = 7;

	// Map tile of the centre (after the move up of spec 2.2)
	Vec3<int> centre;
	// Grid cells on the map: [min, max)
	Vec3<int> min;
	Vec3<int> max;
	std::vector<int> values;

	// Value of a map tile, 0 outside the grid
	int get(Vec3<int> tile) const;
	Vec3<int> tileOf(Vec3<int> cell) const;

	// Work out the blast (spec 2.1 to 2.4); kind as in BattleHazardMap::damageTypeKind
	static BattleExplosionGrid compute(GameState &state, Vec3<int> position, int power,
	                                   int depletion, int kind);

  private:
	int &at(Vec3<int> cell);
	void castRay(GameState &state, Vec3<int> target, int power, int depletion, int kind);
	void step(GameState &state, Vec3<int> &prev, Vec3<int> next, int &power, int depletion,
	          int kind);
};

class BattleExplosion : public std::enable_shared_from_this<BattleExplosion>
{
  public:
	Vec3<int> getPosition() const { return this->position; }
	Vec3<int> position;

	int power = 0;
	int depletionRate = 0;
	// OpenApoc ticks until the blast takes effect (spec 2.1)
	int ticksUntilEffect = 0;

	StateRef<DamageType> damageType;
	StateRef<BattleUnit> ownerUnit;
	StateRef<Organisation> ownerOrganisation;

	// Ticks of delay for a blast (spec 2.1)
	static int delayTicks(int kind, int power, int depletion);
	// Apply the blast to the map, units and items (spec 2.5)
	void applyEffect(GameState &state);
	// Show the blast where it will reach
	void placeDoodads(GameState &state);
	void update(GameState &state, unsigned int ticks);

	BattleExplosion(Vec3<int> position, StateRef<DamageType> damageType, int power,
	                int depletionRate, bool instant, StateRef<Organisation> ownerOrg,
	                StateRef<BattleUnit> ownerUnit = nullptr);
	BattleExplosion() = default;
	~BattleExplosion() = default;
};
} // namespace OpenApoc
