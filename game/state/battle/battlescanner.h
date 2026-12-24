#pragma once

#include "game/state/battle/battle.h"
#include "game/state/gametime.h"
#include "game/state/stateobject.h"
#include "library/vec.h"
#include <vector>

// The original's scanner grid: 41 x 41 tiles around the holder (doc/battle-rules-spec.md 11.2)
#define MOTION_SCANNER_GRID 41
// The part of it the scanner screen shows, 2 pixels a tile
#define MOTION_SCANNER_X 38
#define MOTION_SCANNER_Y 39

namespace OpenApoc
{

// The original steps its real-time scanner once per battle clock count (4 ticks), in a cycle of six
// steps: keep the last snapshot, take a new one, add the difference to the display
static const unsigned TICKS_PER_SCANNER_STEP = TICKS_MULTIPLIER;
// Brightest display value
static const int MOTION_SCANNER_MAX = 14;

class BattleUnit;

class BattleScanner : public StateObject<BattleScanner>
{

  public:
	BattleScanner();

	// The display grid (0..14), MOTION_SCANNER_GRID x MOTION_SCANNER_GRID in y * size + x order,
	// the holder at the centre
	std::vector<int> movementTicks;
	// The newest and the previous snapshot of the grid
	std::vector<int> snapshot;
	std::vector<int> previousSnapshot;
	// Step of the six-step cycle
	int cycleStep = 0;
	// Updated every update, this indicates content has changed
	uint64_t version = 0;
	unsigned int updateTicksAccumulated = 0;
	Vec3<int> lastPosition;
	StateRef<BattleUnit> holder;

	void update(GameState &state, unsigned int ticks);
	// Units (10 a tile of their footprint, any level) and the map parts of the holder's level
	// (their size byte) around the holder
	std::vector<int> takeSnapshot(GameState &state) const;
	// The display value of a grid cell for the scanner screen's cell (x, y)
	int getDisplayValue(int x, int y) const;
	// Turn-based display: half the tiles moved this turn by every unit, per cell, at most 14
	static std::vector<int> getTurnBasedGrid(GameState &state, Vec3<int> holderPosition);
};
} // namespace OpenApoc
