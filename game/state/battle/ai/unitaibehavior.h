#pragma once
#include "game/state/battle/ai/unitai.h"
#include "library/vec.h"
#include <cstdint>
#include <functional>
#include <vector>

namespace OpenApoc
{

// AI that handles unit's behavior (Aggressive, Normal, Cautious): the original's engine
// positioning, reactions and target choice (doc/battle-behaviour-spec.md)
class UnitAIBehavior : public UnitAI
{
  public:
	UnitAIBehavior();

	void reset(GameState &state, BattleUnit &u) override;
	std::tuple<AIDecision, bool> think(GameState &state, BattleUnit &u, bool interrupt) override;

	// Rules on plain numbers (spec 3 and 4)

	// Horizontal tile distance: 2 x the longer plus the shorter difference
	static int tileDistance(Vec3<int> a, Vec3<int> b);
	// Map distance: h = tileDistance, v = 2 x the height difference, (2 x max + min) / 2
	static int mapDistance(Vec3<int> a, Vec3<int> b);
	// Side of the square of tiles searched for a cover tile
	static int coverWindow(bool turnBased, bool cautious, int nearestEnemy);
	// The tiles of the original's line from one tile to another, without the first
	static std::vector<Vec3<int>> tileLine(Vec3<int> from, Vec3<int> to);
	// Height of a blocking wall part (1 the x-min side wall, 2 the y-min side wall) of a tile, 0
	// for none
	using WallHeight = std::function<int(Vec3<int> tile, int part)>;
	// Height of the wall crossed stepping from one tile to a neighbour on the given level
	static int wallBetween(Vec3<int> prev, Vec3<int> cur, int z, const WallHeight &wall);
	// Cover a tile has from a viewer's tile: 0 none, up to 39 full, -1 out of sight
	static int coverFrom(Vec3<int> from, Vec3<int> to, const WallHeight &wall,
	                     const std::function<int(Vec3<int>)> &featureHeight,
	                     const std::function<bool(Vec3<int>)> &floor);
	// Score of a cover tile (0: not taken)
	static int coverScore(int cover, int unitHeight, int distUnit, int near, int distStep,
	                      bool heldTarget);
	// Danger of a hazard byte to a unit with the given vulnerability (bit per hazard kind)
	static int hazardDanger(uint8_t hazard, unsigned vulnerable);
	// The original's line-of-fire counts: friends, enemies, others and minus the relation sum
	struct FireLine
	{
		int friends = 0;
		int enemies = 0;
		int others = 0;
		int sum = 0;
	};
	// Whether a behaviour (0 safe, 1 cautious, 2 aggressive) lets a unit fire along this line
	static bool fireLineAllows(int behaviour, const FireLine &line);
	// Score of a target for the engine's target choice (distance in fine units)
	static int targetScore(int fineDistance, bool targetsUnit, bool shotAtUnit, bool lastSeen,
	                       bool currentTarget, bool orderTarget);
	// Whether a move to the cover tile is worth it with the target at that distance
	static bool coverWorthIt(int distTarget, int distCover, int behaviour);
	// The reaction a behaviour chooses (0 none, 1 fire, 2 move)
	static int reactionChoice(int behaviour, bool canFire, bool canMove, int timeUnits,
	                          int moveCost, int fireCost);

	// Rules on the battle

	// The original's behaviour number of a unit (0 safe, 1 cautious, 2 aggressive)
	static int behaviourOf(const BattleUnit &u);
	// Kinds of hazard that can harm a unit (bit 0 smoke, 1 alien gas, 2 fire, 3 stun gas)
	static unsigned hazardVulnerability(GameState &state, BattleUnit &u);
	// Whether a tile has cover next to it (walls on its sides or a high feature around it)
	static bool tileHasCover(GameState &state, Vec3<int> pos);
	// The original's straight-line walk test from the unit to a tile
	static bool canWalkTo(GameState &state, BattleUnit &u, Vec3<int> pos);
	// The best cover tile for a unit ({-1, -1, -1}: none); it may be the unit's own tile
	static Vec3<int> findCoverTile(GameState &state, BattleUnit &u);
	// Counts the known units in the line of fire from the unit to the target
	static FireLine getFireLine(GameState &state, BattleUnit &u, BattleUnit &target);
	// Whether a hand weapon can fire at the target now (reaction fire test); gives the cost
	static bool canFireAt(GameState &state, BattleUnit &u, BattleUnit &target,
	                      int *fireCost = nullptr);
	// The engine's choice of target among the enemies the unit's side sees; the order's target
	// gets the original's bonus
	static sp<BattleUnit> chooseTarget(GameState &state, BattleUnit &u,
	                                   const BattleUnit *orderTarget = nullptr);
	// The time units of a move to a tile (-1: no path)
	static int moveCost(GameState &state, BattleUnit &u, Vec3<int> pos);
	// One step of the positioning (every 18 original ticks per unit)
	static void positioningStep(GameState &state, BattleUnit &u);
	// The positioning step when it is due; true when one was run
	static bool positioningDue(GameState &state, BattleUnit &u);
};
} // namespace OpenApoc
