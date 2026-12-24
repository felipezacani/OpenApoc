#pragma once
#include "game/state/battle/ai/unitai.h"
#include "library/vec.h"

namespace OpenApoc
{

// AI that handles unit's behavior (Aggressive, Normal, Cautious)
class UnitAIBehavior : public UnitAI
{
  public:
	UnitAIBehavior();

	void reset(GameState &state, BattleUnit &u) override;
	std::tuple<AIDecision, bool> think(GameState &state, BattleUnit &u, bool interrupt) override;

	// Whether a hand weapon can fire at the target now
	static bool canFireAt(GameState &state, BattleUnit &u, BattleUnit &target);
	// Where a unit moving away from a threat goes ({-1, -1, -1}: nowhere)
	static Vec3<int> findFleeTile(GameState &state, BattleUnit &u, BattleUnit &threat);
};
} // namespace OpenApoc