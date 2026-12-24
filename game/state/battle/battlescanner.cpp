#include "game/state/battle/battlescanner.h"
#include "game/state/battle/battlemappart.h"
#include "game/state/battle/battleunit.h"
#include "game/state/gamestate.h"
#include "game/state/rules/battle/battlemapparttype.h"
#include "game/state/tilemap/tilemap.h"
#include "game/state/tilemap/tileobject_battlemappart.h"

namespace OpenApoc
{

BattleScanner::BattleScanner()
{
	movementTicks = std::vector<int>(MOTION_SCANNER_GRID * MOTION_SCANNER_GRID, 0);
	snapshot = movementTicks;
	previousSnapshot = movementTicks;
}

template <> const UString &StateObject<BattleScanner>::getPrefix()
{
	static UString prefix = "BATTLESCANNER_";
	return prefix;
}

template <> const UString &StateObject<BattleScanner>::getTypeName()
{
	static UString name = "BattleScanner";
	return name;
}

template <>
sp<BattleScanner> StateObject<BattleScanner>::get(const GameState &state, const UString &id)
{
	auto it = state.current_battle->scanners.find(id);
	if (it == state.current_battle->scanners.end())
	{
		LogError("No scanner type matching ID \"{0}\"", id);
		return nullptr;
	}
	return it->second;
}

std::vector<int> BattleScanner::takeSnapshot(GameState &state) const
{
	static const int half = MOTION_SCANNER_GRID / 2;
	std::vector<int> grid(MOTION_SCANNER_GRID * MOTION_SCANNER_GRID, 0);
	const Vec3<int> centre = holder->position;
	const int minX = centre.x - half, minY = centre.y - half;
	// Every unit whose whole footprint is inside, on any level
	for (auto &u : state.current_battle->units)
	{
		if (u.second->destroyed || u.second->retreated)
		{
			continue;
		}
		const Vec3<int> pos = u.second->position;
		const int size = u.second->isLarge() ? 2 : 1;
		if (pos.x < minX || pos.x + size > minX + MOTION_SCANNER_GRID || pos.y < minY ||
		    pos.y + size > minY + MOTION_SCANNER_GRID)
		{
			continue;
		}
		for (int x = 0; x < size; x++)
		{
			for (int y = 0; y < size; y++)
			{
				grid[(pos.y - minY + y) * MOTION_SCANNER_GRID + pos.x - minX + x] += 10;
			}
		}
	}
	// The map parts of the holder's level
	auto &map = *state.current_battle->map;
	for (int y = std::max(0, minY); y < std::min(map.size.y, minY + MOTION_SCANNER_GRID); y++)
	{
		for (int x = std::max(0, minX); x < std::min(map.size.x, minX + MOTION_SCANNER_GRID); x++)
		{
			if (!map.tileIsValid({x, y, centre.z}))
			{
				continue;
			}
			for (auto &obj : map.getTile(x, y, centre.z)->ownedObjects)
			{
				switch (obj->getType())
				{
					case TileObject::Type::Ground:
					case TileObject::Type::LeftWall:
					case TileObject::Type::RightWall:
					case TileObject::Type::Feature:
						grid[(y - minY) * MOTION_SCANNER_GRID + x - minX] +=
						    std::static_pointer_cast<TileObjectBattleMapPart>(obj)
						        ->getOwner()
						        ->type->size;
						break;
					default:
						break;
				}
			}
		}
	}
	return grid;
}

void BattleScanner::update(GameState &state, unsigned int ticks)
{
	updateTicksAccumulated += ticks;
	bool changed = false;
	while (updateTicksAccumulated >= TICKS_PER_SCANNER_STEP)
	{
		updateTicksAccumulated -= TICKS_PER_SCANNER_STEP;
		switch (cycleStep)
		{
			case 0:
				previousSnapshot = snapshot;
				break;
			case 2:
				snapshot = takeSnapshot(state);
				break;
			case 4:
				// The change since the last snapshot lights a cell, at most 14; every lit cell
				// fades by 1
				for (size_t i = 0; i < movementTicks.size(); i++)
				{
					int value = movementTicks[i] + std::abs(snapshot[i] - previousSnapshot[i]);
					if (value > MOTION_SCANNER_MAX)
					{
						value = MOTION_SCANNER_MAX;
					}
					else if (value > 0)
					{
						value--;
					}
					if (value != movementTicks[i])
					{
						movementTicks[i] = value;
						changed = true;
					}
				}
				break;
			default:
				break;
		}
		cycleStep = (cycleStep + 1) % 6;
	}
	lastPosition = holder->position;
	if (changed)
	{
		version++;
	}
}

int BattleScanner::getDisplayValue(int x, int y) const
{
	// The screen shows 38 x 39 of the grid with the holder under the unit icon
	const int gx = x + MOTION_SCANNER_GRID / 2 - MOTION_SCANNER_X / 2;
	const int gy = y + MOTION_SCANNER_GRID / 2 - MOTION_SCANNER_Y / 2;
	return movementTicks[gy * MOTION_SCANNER_GRID + gx];
}

std::vector<int> BattleScanner::getTurnBasedGrid(GameState &state, Vec3<int> holderPosition)
{
	static const int half = MOTION_SCANNER_GRID / 2;
	std::vector<int> grid(MOTION_SCANNER_GRID * MOTION_SCANNER_GRID, 0);
	for (auto &u : state.current_battle->units)
	{
		if (u.second->destroyed || u.second->retreated)
		{
			continue;
		}
		const int dx = (int)u.second->position.x - holderPosition.x;
		const int dy = (int)u.second->position.y - holderPosition.y;
		if (std::abs(dx) > half || std::abs(dy) > half)
		{
			continue;
		}
		auto &cell = grid[(dy + half) * MOTION_SCANNER_GRID + dx + half];
		cell = std::min(MOTION_SCANNER_MAX, cell + (int)u.second->tilesMoved / 2);
	}
	return grid;
}
} // namespace OpenApoc
