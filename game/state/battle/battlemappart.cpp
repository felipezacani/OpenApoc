#include "game/state/battle/battlemappart.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battledoor.h"
#include "game/state/battle/battlehazard.h"
#include "game/state/battle/battleitem.h"
#include "game/state/gamestate.h"
#include "game/state/rules/battle/battlemapparttype.h"
#include "game/state/rules/battle/damage.h"
#include "game/state/shared/projectile.h"
#include "game/state/tilemap/collision.h"
#include "game/state/tilemap/tilemap.h"
#include "game/state/tilemap/tileobject_battleitem.h"
#include "game/state/tilemap/tileobject_battlemappart.h"
#include "game/state/tilemap/tileobject_battleunit.h"
#include "library/strings_format.h"
#include <algorithm>
#include <set>

namespace OpenApoc
{

void BattleMapPart::die(GameState &state, bool explosive, bool violently)
{
	if (state.current_battle)
	{
		state.current_battle->mapPartsDamaged++;
	}
	if (violently)
	{
		if (type->explosion_power > 0)
		{
			state.current_battle->addExplosion(state, position, nullptr, type->explosion_type,
			                                   type->explosion_power,
			                                   type->explosion_depletion_rate, owner);
			// Make it die so that it doesn't blow up twice!
			explosive = false;
		}
	}

	bool mustCheckForObjective = type->missionObjective;

	// If falling just cease to be, do damage
	if (falling)
	{
		this->tileObject->removeFromMap();
		this->tileObject.reset();
		destroyed = true;
	}
	else
	{
		// Doodad
		switch (type->type)
		{
			case BattleMapPartType::Type::Ground:
				// No doodad for grounds
				break;
			case BattleMapPartType::Type::LeftWall:
				state.current_battle->placeDoodad({&state, "DOODAD_29_EXPLODING_TERRAIN"},
				                                  tileObject->getCenter() +
				                                      Vec3<float>(-0.5f, 0.0f, 0.0f));
				break;
			case BattleMapPartType::Type::RightWall:
				state.current_battle->placeDoodad({&state, "DOODAD_29_EXPLODING_TERRAIN"},
				                                  tileObject->getCenter() +
				                                      Vec3<float>(0.0f, -0.5f, 0.0f));
				break;
			case BattleMapPartType::Type::Feature:
				state.current_battle->placeDoodad({&state, "DOODAD_29_EXPLODING_TERRAIN"},
				                                  tileObject->getCenter());
				break;
		}

		// Replace with damaged
		if (type->damaged_map_part)
		{
			this->type = type->damaged_map_part;
			this->damaged = true;
		}
		// Destroy
		else
		{
			// Don't destroy bottom tiles, else everything will leak out
			// Replace ground with destroyed
			if (this->position.z == 0 && this->type->type == BattleMapPartType::Type::Ground)
			{
				this->damaged = true;
				this->type = type->destroyed_ground_tile;
			}
			// Destroy map part
			else
			{
				if (explosive)
				{
					queueCollapse();
				}
				else
				{
					destroyed = true;
				}
			}
		}

		// A tile left with no ground and no feature loses its hazard
		// (doc/explosions-and-hazards-spec.md 6.2)
		if (!isAlive() && (type->type == BattleMapPartType::Type::Ground ||
		                   type->type == BattleMapPartType::Type::Feature))
		{
			Vec3<int> tile = position;
			if (!BattleHazardMap::getPart(state, tile, 0) &&
			    !BattleHazardMap::getPart(state, tile, 3))
			{
				BattleHazardMap::set(state, tile, 0);
			}
		}

		// Queue updates
		state.current_battle->queueVisionRefresh(position);
		state.current_battle->queuePathfindingRefresh(position);

		// Cease functioning
		ceaseBeingSupported();
		ceaseDoorFunction();
		ceaseSupportProvision();

		// Re-establish support for this if still alive
		if (isAlive())
		{
			if (!findSupport())
			{
				queueCollapse();
			}
		}
		// Destroy if destroyed
		else if (destroyed)
		{
			this->tileObject->removeFromMap();
			this->tileObject.reset();
		}
	}

	if (mustCheckForObjective)
	{
		state.current_battle->checkIfBuildingDisabled(state);
	}
}

namespace
{
// The original drops a falling part 124 x t x t / 2048 voxels after t of its ticks, so its speed
// grows by 248 / 2048 voxels a tick every tick (doc/explosions-and-hazards-spec.md 6.3).
// fallingSpeed is in 1/720 of a level per OpenApoc tick: 4.5 x voxels per original tick.
constexpr float FALL_ACCELERATION_VOXELS = 248.0f / 2048.0f;
constexpr float FALLING_SPEED_PER_VOXEL_SPEED = 4.5f;
constexpr float FALLING_ACCELERATION_BATTLE =
    FALL_ACCELERATION_VOXELS * FALLING_SPEED_PER_VOXEL_SPEED / TICKS_MULTIPLIER;
} // namespace

// doc/explosions-and-hazards-spec.md 6.3: max(1, speed) x weight x 4 x (80 + random(40)) / 100,
// where the original's speed is round(0.242 x the ticks fallen)
int BattleMapPart::getDebrisDamage(GameState &state) const
{
	float ticksFallen = fallingSpeed / FALLING_SPEED_PER_VOXEL_SPEED / FALL_ACCELERATION_VOXELS;
	int speed = std::max(1, (int)std::lround(0.484f * 0.5f * ticksFallen));
	return speed * type->size * 4 * (80 + randBoundsInclusive(state.rng, 0, 40)) / 100;
}

int BattleMapPart::getMaxFrames()
{
	return alternative_type ? (int)alternative_type->animation_frames.size()
	                        : (int)type->animation_frames.size();
}

int BattleMapPart::getAnimationFrame()
{
	if (door)
	{
		return std::min(getMaxFrames() - 1, door->getAnimationFrame());
	}
	else
	{
		return type->animation_frames.empty() ? -1
		                                      : animation_frame_ticks / TICKS_PER_FRAME_MAP_PART;
	}
}

bool BattleMapPart::applyDamage(GameState &state, int power, StateRef<DamageType> damageType)
{
	if (!this->tileObject)
	{
		// It's possible multiple projectiles hit the same tile in the same
		// tick, so if the object has already been destroyed just NOP this.
		// The projectile will still 'hit' this tile though.
		return false;
	}
	if (this->falling)
	{
		// Already falling, just continue
		return false;
	}

	int damage;
	if (damageType->explosive)
	{
		// Apparently Apoc uses 100% explosive damage instead of 50% like in UFO1&2
		damage = damageType->dealDamage(power, type->damageModifier);
	}
	else
	{
		// Apparently Apoc uses 50-150 damage model for shots vs terrain,
		// unlike UFO1&2, which used 25-75
		damage = randDamage050150(state.rng, damageType->dealDamage(power, type->damageModifier));
	}
	applyDamageDirect(state, damage, damageType->explosive);
	return false;
}

// doc/explosions-and-hazards-spec.md 6.1: constitution 255 is never damaged, damage at or above
// the constitution destroys the part, and what is left over can destroy its damaged part too
bool BattleMapPart::applyDamageDirect(GameState &state, int damage, bool explosive)
{
	if (!this->tileObject || this->falling || !isAlive())
	{
		return false;
	}
	if (type->constitution == 255 || damage < type->constitution)
	{
		return false;
	}
	int leftOver = damage - type->constitution;
	auto damagedType = type->damaged_map_part;
	die(state, explosive);
	if (damagedType && type == damagedType && isAlive() && !falling && type->constitution != 255 &&
	    leftOver >= type->constitution)
	{
		die(state, explosive);
	}
	return true;
}

bool BattleMapPart::handleCollision(GameState &state, Collision &c)
{
	return applyDamage(state, c.projectile->damage, c.projectile->damageType);
}

void BattleMapPart::ceaseDoorFunction()
{
	if (!door)
	{
		return;
	}

	if (alternative_type)
		type = alternative_type;
	// Remove from door's map parts
	wp<BattleMapPart> sft = shared_from_this();
	door->mapParts.remove_if(
	    [sft](wp<BattleMapPart> p)
	    {
		    auto swp = sft.lock();
		    auto sp = p.lock();
		    if (swp && sp)
			    return swp == sp;
		    return false;
	    });
	door.clear();
}

bool BattleMapPart::attachToSomething(bool checkType, bool checkHard)
{
	providesHardSupport = false;
	auto pos = tileObject->getOwningTile()->position;
	auto &map = tileObject->map;
	// Cling to ceiling
	if (pos.z == map.size.z - 1)
	{
		return true;
	}
	auto tileType = tileObject->getType();
	auto sft = shared_from_this();

	// List of directions (for ground and feature)
	static const std::list<Vec3<int>> directionGDFTList = {
	    {0, 0, -1}, {0, 0, 1}, {0, -1, 0}, {1, 0, 0}, {0, 1, 0}, {-1, 0, 0},
	};

	// List of directions for left wall
	static const std::list<Vec3<int>> directionLWList = {
	    {0, 0, -1}, {0, -1, 0}, {0, 1, 0}, {0, 0, 1}, {-1, 0, 0}, {0, 0, 0},
	};

	// List of directions for right wall
	static const std::list<Vec3<int>> directionRWList = {
	    {0, 0, -1}, {1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, -1, 0}, {0, 0, 0},
	};

	auto &directionList =
	    tileType == TileObject::Type::LeftWall
	        ? directionLWList
	        : (tileType == TileObject::Type::RightWall ? directionRWList : directionGDFTList);

	// Search for map parts
	for (auto &dir : directionList)
	{
		int x = pos.x + dir.x;
		int y = pos.y + dir.y;
		int z = pos.z + dir.z;
		if (x < 0 || x >= map.size.x || y < 0 || y >= map.size.y || z < 0 || z >= map.size.z)
		{
			continue;
		}
		auto tile = map.getTile(x, y, z);
		for (auto &o : tile->ownedObjects)
		{
			if (o->getType() != tileType && checkType)
			{
				continue;
			}
			// Even if we're not doing type checking, we cannot allow for walls to cling to other
			// type of walls through gaps
			if (tileType == TileObject::Type::RightWall)
			{
				if ((o->getType() == TileObject::Type::LeftWall && x < pos.x) ||
				    (o->getType() == TileObject::Type::RightWall && y < pos.y))
				{
					continue;
				}
			}
			if (tileType == TileObject::Type::LeftWall)
			{
				if ((o->getType() == TileObject::Type::RightWall && y < pos.y) ||
				    (o->getType() == TileObject::Type::LeftWall && x < pos.x))
				{
					continue;
				}
			}
			if (o->getType() == TileObject::Type::Ground ||
			    o->getType() == TileObject::Type::Feature ||
			    o->getType() == TileObject::Type::LeftWall ||
			    o->getType() == TileObject::Type::RightWall)
			{
				auto mp = std::static_pointer_cast<TileObjectBattleMapPart>(o)->getOwner();
				if (mp != sft && mp->isAlive())
				{
					bool canSupport =
					    !mp->damaged && (mp->providesHardSupport || !checkHard) &&
					    (mp->type->type != BattleMapPartType::Type::Ground || z == pos.z) &&
					    (mp->type->provides_support || z >= pos.z);
					if (canSupport)
					{
						mp->supportedParts.emplace_back(position, type->type);
						return true;
					}
				}
			}
		}
	}
	return false;
}

bool BattleMapPart::findSupport(bool allowClinging)
{
	std::ignore = allowClinging;
	// Initial setup and quick checks
	providesHardSupport = true;
	if (type->floating)
	{
		return true;
	}
	auto pos = tileObject->getOwningTile()->position;
	if (pos.z == 0)
	{
		return true;
	}
	auto &map = tileObject->map;
	if (pos.z == map.size.z - 1 && type->supportedByAbove)
	{
		return true;
	}
	auto tileType = tileObject->getType();
	auto sft = shared_from_this();

	// There are several ways battle map part can get supported:
	//
	// (following conditions provide "hard" support)
	//
	// Ground:
	//  - G1: Feature Below
	//  - G2: Wall Adjacent Below
	//  - G3: Feature Adjacent Below
	//
	// Feature:
	//  - F1: Ground Current
	//  - F2: Feature Below
	//  - F3: Feature Above (if "Above" supported by)
	//
	// Wall:
	//  - W2: Feature Current
	//  - W2: Ground Adjacent Current
	//  - W3: Feature Adjacent Below
	//  - W4: Wall Below
	//  - W5: Wall Above (if "Above" supported by)
	//
	// Then, there is a specified "Supported By Direction" condition:
	//  - Ground will get support from a Ground only
	//  - Feature will get support from a Feature or a matching perpendicular Wall
	//    (Right if N/S, Left if E/W)
	//  - Wall will get support from the same type of Wall
	//	  (provided the Wall's type matches direction: Left for N/S, Right for E/W)
	//
	// If "Supported By Type: is also specified, then:
	//  - Ground/Wall allows support from Ground/Wall on a current level
	//  - Feature allows support from Feature on a level below
	//
	// (following conditions provide "soft" support)
	//
	// Then, object with no direction specified can cling to two adjacent objects:
	//  - Ground and Feature can cling to objects of the same type
	//  - Walls can cling to walls of their type or a Feature
	//
	// Finally, every UNDAMAGED map part can be supported if it has established support lines
	// on both sides that connect to an object providing "hard" support
	//  - Object "shoots" a line in both directions and as long as there is an object on every tile
	//    the line continues, and if an object providing hard support is reached,
	//	  then "soft" support can be attained
	//
	// Implementation:
	//  - We will first check for special conditions
	//  - Then we will gather information about adjacent map parts and check for "Supported By"
	//  - Finally we will try to cling to two objects of the same type
	//  - If all fails, we will scan on axes in search of distant support

	// Step 01: Check for special conditions

	// Bounds to check for special conditions in
	int startX = pos.x - 1;
	int endX = pos.x + 1;
	int startY = pos.y - 1;
	int endY = pos.y + 1;
	int startZ = pos.z - 1;
	int endZ = pos.z + 1;
	switch (type->type)
	{
		case BattleMapPartType::Type::Ground:
			// We're only interested in tiles current or below
			endZ = pos.z;
			break;
		case BattleMapPartType::Type::Feature:
			// We're only interested in tiles with matching x and y
			startX = pos.x;
			endX = startX;
			startY = pos.y;
			endY = startY;
			break;
		case BattleMapPartType::Type::LeftWall:
			// We're only interested in tiles above/below and to the west
			endX = pos.x;
			startY = pos.y;
			endY = startY;
			break;
		case BattleMapPartType::Type::RightWall:
			// We're only interested in tiles above/below and to the north
			endY = pos.y;
			startX = pos.x;
			endX = startX;
			break;
	}
	// Do the check
	for (int x = startX; x <= endX; x++)
	{
		for (int y = startY; y <= endY; y++)
		{
			for (int z = startZ; z <= endZ; z++)
			{
				if (x < 0 || x >= map.size.x || y < 0 || y >= map.size.y || z < 0 ||
				    z >= map.size.z)
				{
					continue;
				}
				auto tile = map.getTile(x, y, z);
				for (auto &o : tile->ownedObjects)
				{
					bool canSupport = false;

					switch (type->type)
					{
						case BattleMapPartType::Type::Ground:
							//  - G1: Feature Below
							canSupport = canSupport || (x == pos.x && y == pos.y && z < pos.z &&
							                            o->getType() == TileObject::Type::Feature);
							//  - G2: Wall Adjacent Below
							if ((x >= pos.x || y >= pos.y) && z < pos.z)
							{
								canSupport =
								    canSupport ||
								    (x >= pos.x && o->getType() == TileObject::Type::LeftWall);
								canSupport =
								    canSupport ||
								    (y >= pos.y && o->getType() == TileObject::Type::RightWall);
							}
							//  - G3: Feature Adjacent Below
							if ((x == pos.x || y == pos.y) && z < pos.z)
							{
								canSupport =
								    canSupport || (o->getType() == TileObject::Type::Feature);
							}
							break;
						case BattleMapPartType::Type::Feature:
							//  - F1: Ground Current
							canSupport = canSupport ||
							             (z == pos.z && o->getType() == TileObject::Type::Ground);
							//  - F2: Feature Below
							canSupport = canSupport ||
							             (z < pos.z && o->getType() == TileObject::Type::Feature);
							//  - F3: Feature Above (if "Above" supported by)
							canSupport = canSupport ||
							             (z > pos.z && o->getType() == TileObject::Type::Feature &&
							              type->supportedByAbove);
							break;
						case BattleMapPartType::Type::LeftWall:
							//  - W1: Feature Current
							canSupport = canSupport || (x == pos.x && y == pos.y && z == pos.z &&
							                            o->getType() == TileObject::Type::Feature);
							//  - W2: Ground Adjacent Current
							canSupport = canSupport ||
							             (z == pos.z && o->getType() == TileObject::Type::Ground);
							//  - W3: Feature Adjacent Below
							canSupport = canSupport ||
							             (z < pos.z && o->getType() == TileObject::Type::Feature);
							//  - W4: Wall Below
							canSupport = canSupport || (x == pos.x && z < pos.z &&
							                            o->getType() == TileObject::Type::LeftWall);
							//  - W5: Wall Above (if "Above" supported by)
							canSupport =
							    canSupport || (x == pos.x && z > pos.z &&
							                   o->getType() == TileObject::Type::LeftWall &&
							                   type->supportedByAbove);
							break;
						case BattleMapPartType::Type::RightWall:
							//  - W1: Feature Current
							canSupport = canSupport || (x == pos.x && y == pos.y && z == pos.z &&
							                            o->getType() == TileObject::Type::Feature);
							//  - W2: Ground Adjacent Current
							canSupport = canSupport ||
							             (z == pos.z && o->getType() == TileObject::Type::Ground);
							//  - W3: Feature Adjacent Below
							canSupport = canSupport ||
							             (z < pos.z && o->getType() == TileObject::Type::Feature);
							//  - W4: Wall Below
							canSupport =
							    canSupport || (y == pos.y && z < pos.z &&
							                   o->getType() == TileObject::Type::RightWall);
							//  - W5: Wall Above (if "Above" supported by)
							canSupport =
							    canSupport || (y == pos.y && z > pos.z &&
							                   o->getType() == TileObject::Type::RightWall &&
							                   type->supportedByAbove);
							break;
					}

					if (canSupport)
					{
						auto mp = std::static_pointer_cast<TileObjectBattleMapPart>(o)->getOwner();
						// Seems that "provide support" flag only matters for providing support
						// upwards
						if (mp != sft && mp->isAlive() &&
						    (!mp->damaged || mp->type->type == BattleMapPartType::Type::Ground) &&
						    (mp->type->type != BattleMapPartType::Type::Ground || z == pos.z) &&
						    (mp->type->provides_support || z >= pos.z))
						{
							mp->supportedParts.emplace_back(position, type->type);
							return true;
						}
					}
				}
			}
		}
	}

	// Step 02: Check "supported by direction" condition
	if (!type->supportedByDirections.empty())
	{
		// List of types to search for and locations where
		std::list<std::pair<Vec3<int>, TileObject::Type>> partList;
		// List for types to search for and z-where
		std::list<std::pair<int, TileObject::Type>> typeList;
		// Every type is supported by it's type on the same level
		typeList.emplace_back(0, tileType);
		// Add other supported by types
		for (auto &t : type->supportedByTypes)
		{
			switch (t)
			{
				case BattleMapPartType::Type::Ground:
					typeList.emplace_back(0, TileObject::Type::Ground);
					break;
				case BattleMapPartType::Type::LeftWall:
					typeList.emplace_back(0, TileObject::Type::LeftWall);
					break;
				case BattleMapPartType::Type::RightWall:
					typeList.emplace_back(0, TileObject::Type::RightWall);
					break;
				case BattleMapPartType::Type::Feature:
					typeList.emplace_back(-1, TileObject::Type::Feature);
					break;
			}
		}
		// Fill parts list based on direction
		for (auto &d : type->supportedByDirections)
		{
			for (auto &p : typeList)
			{
				// Feature to feature on the same level also allows for a matching wall
				if (type->type == BattleMapPartType::Type::Feature && p.first == 0 &&
				    p.second == TileObject::Type::Feature)
				{
					switch (d)
					{
						case MapDirection::North:
							partList.emplace_back(Vec3<int>{pos.x, pos.y, pos.z + p.first},
							                      TileObject::Type::RightWall);
							break;
						case MapDirection::East:
							partList.emplace_back(Vec3<int>{pos.x + 1, pos.y, pos.z + p.first},
							                      TileObject::Type::LeftWall);
							break;
						case MapDirection::South:
							partList.emplace_back(Vec3<int>{pos.x, pos.y + 1, pos.z + p.first},
							                      TileObject::Type::RightWall);
							break;
						case MapDirection::West:
							partList.emplace_back(Vec3<int>{pos.x, pos.y, pos.z + p.first},
							                      TileObject::Type::LeftWall);
							break;
						case MapDirection::Up:
							[[fallthrough]];
						case MapDirection::Down:
							// Up and Down don't have map parts
							break;
					}
				}

				// Going N/S for Right Wall or E/W for Left Wall is impossible for same type walls
				if ((p.second == TileObject::Type::RightWall &&
				     tileType == TileObject::Type::RightWall &&
				     (d == MapDirection::North || d == MapDirection::South)) ||
				    (p.second == TileObject::Type::LeftWall &&
				     tileType == TileObject::Type::LeftWall &&
				     (d == MapDirection::East || d == MapDirection::West)))
				{
					continue;
				}
				// Going North into Right Wall and West into Left Wall means checking our own tile
				// (South for Right and East for Left is fine))
				int negInc = -1;
				if ((d == MapDirection::North && p.second == TileObject::Type::RightWall) ||
				    (d == MapDirection::West && p.second == TileObject::Type::LeftWall))
				{
					negInc = 0;
				}

				// Get part in this direction
				int dx = 0;
				int dy = 0;
				switch (d)
				{
					case MapDirection::North:
						dy = negInc;
						break;
					case MapDirection::East:
						dx = 1;
						break;
					case MapDirection::South:
						dy = 1;
						break;
					case MapDirection::West:
						dx = negInc;
						break;
					case MapDirection::Up:
						[[fallthrough]];
					case MapDirection::Down:
						// Up and Down don't have map parts
						break;
				}
				partList.emplace_back(Vec3<int>{pos.x + dx, pos.y + dy, pos.z + p.first}, p.second);

				// Get diagonal directions
				for (auto &d2 : type->supportedByDirections)
				{
					if (d2 == d || p.second == TileObject::Type::LeftWall ||
					    p.second == TileObject::Type::RightWall)
					{
						continue;
					}
					switch (d)
					{
						case MapDirection::North:
							[[fallthrough]];
						case MapDirection::South:
							switch (d)
							{
								case MapDirection::East:
									dx = 1;
									break;
								case MapDirection::West:
									dx = -1;
									break;
								case MapDirection::North:
									[[fallthrough]];
								case MapDirection::South:
									continue;
								case MapDirection::Up:
									[[fallthrough]];
								case MapDirection::Down:
									// Up and Down don't have map parts
									break;
							}
							break;
						case MapDirection::East:
							[[fallthrough]];
						case MapDirection::West:
							switch (d)
							{
								case MapDirection::North:
									dy = -1;
									break;
								case MapDirection::South:
									dy = 1;
									break;
								case MapDirection::East:
									[[fallthrough]];
								case MapDirection::West:
									continue;
								case MapDirection::Up:
									[[fallthrough]];
								case MapDirection::Down:
									// Up and Down don't have map parts
									break;
							}
							break;
						case MapDirection::Up:
							[[fallthrough]];
						case MapDirection::Down:
							// Up and Down don't have map parts
							break;
					}
					partList.emplace_back(Vec3<int>{pos.x + dx, pos.y + dy, pos.z + p.first},
					                      p.second);
				}
			}
		}
		// Look for parts
		for (auto &pair : partList)
		{
			if (pair.first.x < 0 || pair.first.x >= map.size.x || pair.first.y < 0 ||
			    pair.first.y >= map.size.y || pair.first.z < 0 || pair.first.z >= map.size.z)
			{
				continue;
			}
			auto tile = map.getTile(pair.first.x, pair.first.y, pair.first.z);
			for (auto &o : tile->ownedObjects)
			{
				// Matching battle map parts that fit the criteria of axis differences
				// Also must provide support
				if (o->getType() == pair.second)
				{
					auto mp = std::static_pointer_cast<TileObjectBattleMapPart>(o)->getOwner();
					if (mp != sft && mp->isAlive())
					{
						bool canSupport = !mp->damaged &&
						                  (mp->type->type != BattleMapPartType::Type::Ground ||
						                   pair.first.z == pos.z) &&
						                  (mp->type->provides_support || pair.first.z >= pos.z);
						if (canSupport)
						{
							mp->supportedParts.emplace_back(position, type->type);
							return true;
						}
					}
				}
			}
		}
	}

// DISABLED clinging to 2 neighbouring objects, because that can introduce circular references
// Besides, I *think* vanilla didn't have it that way
#if 0
	// If we reached this - we can not provide hard support
	providesHardSupport = false;

	// Step 03: Try to cling to two adjacent objects of the same type
	// (wall can also cling to feature)

	// List of four directions (for ground and feature)
	static const std::list<Vec3<int>> directionGDFTList = {
		{0, -1, 0}, {1, 0, 0}, {0, 1, 0}, {-1, 0, 0},
	};

	// List of directions for left wall
	static const std::list<Vec3<int>> directionLWList = {
		{0, -1, 0}, {0, 1, 0},
	};

	// List of directions for right wall
	static const std::list<Vec3<int>> directionRWList = {
		{1, 0, 0}, {-1, 0, 0},
	};

	auto &directionList =
		tileType == TileObject::Type::LeftWall
		? directionLWList
		: (tileType == TileObject::Type::RightWall ? directionRWList : directionGDFTList);

	// List of found map parts to cling on to
	std::list<sp<BattleMapPart>> supports;
	// Search for map parts
	for (auto &dir : directionList)
	{
		int x = pos.x + dir.x;
		int y = pos.y + dir.y;
		int z = pos.z + dir.z;
		if (x < 0 || x >= map.size.x || y < 0 || y >= map.size.y || z < 0 || z >= map.size.z)
		{
			continue;
		}
		auto tile = map.getTile(x, y, z);
		for (auto &o : tile->ownedObjects)
		{
			if (o->getType() == tileType || (o->getType() == TileObject::Type::Feature &&
				(tileType == TileObject::Type::LeftWall ||
					tileType == TileObject::Type::RightWall)))
			{
				auto mp = std::static_pointer_cast<TileObjectBattleMapPart>(o)->getOwner();
				if (mp != sft && mp->isAlive())
				{
					bool canSupport =
						!mp->damaged &&
						(mp->type->type != BattleMapPartType::Type::Ground || z == pos.z) &&
						(mp->type->provides_support || z >= pos.z);
					if (canSupport)
					{
						supports.emplace_back(mp);
						// No need to further look in this area
						break;
					}
				}
			}
		}
	}
	// Calculate if we have enough supports (map edge counts as support)
	auto supportCount = supports.size();
	if (pos.x == 0 || pos.x == map.size.x - 1)
	{
		supportCount++;
	}
	if (pos.y == 0 || pos.y == map.size.y - 1)
	{
		supportCount++;
	}
	// Get support if we have enough
	if (supportCount >= 2)
	{
		for (auto &mp : supports)
		{
			mp->supportedParts.emplace_back(position, type->type);
		}
		return true;
	}
#endif

	// Step 04: Shoot "support lines" and try to find something

	// Scan on X
	if (type->type != BattleMapPartType::Type::LeftWall && !damaged)
	{
		int y = pos.y;
		int z = pos.z;

		bool found;
		for (int increment = -1; increment <= 1; increment += 2)
		{
			found = false;
			int x = pos.x + increment;
			do
			{
				if (x < 0 || x >= map.size.x)
				{
					found = true;
					break;
				}
				sp<BattleMapPart> mp = nullptr;
				auto tile = map.getTile(x, y, z);
				for (auto &o : tile->ownedObjects)
				{
					if (o->getType() == tileType)
					{
						mp = std::static_pointer_cast<TileObjectBattleMapPart>(o)->getOwner();
					}
				}
				// Could not find map part of this type or it cannot provide support
				// We ignore those that have positive "ticksUntilFalling" as those can be saved yet
				if (!mp || mp->destroyed || mp->damaged || mp->falling)
				{
					// fail
					break;
				}
				// Found map part that provides hard support and won't collapse
				if (mp->providesHardSupport && !mp->willCollapse())
				{
					// success
					found = true;
					break;
				}
				// continue
				x += increment;
			} while (true);
			if (!found)
			{
				break;
			}
		}
		// If found both ways - cling to neighbours on X
		if (found)
		{
			for (int increment = -1; increment <= 1; increment += 2)
			{
				int x = pos.x + increment;
				if (x < 0 || x >= map.size.x)
				{
					continue;
				}
				sp<BattleMapPart> mp = nullptr;
				auto tile = map.getTile(x, y, z);
				for (auto &o : tile->ownedObjects)
				{
					if (o->getType() == tileType)
					{
						mp = std::static_pointer_cast<TileObjectBattleMapPart>(o)->getOwner();
					}
				}
				if (!mp)
				{
					LogError("Map part disappeared? {0} {1} {2}", x, y, z);
					return false;
				}
				mp->supportedParts.emplace_back(position, type->type);
			}
			return true;
		}
	}

	// Scan on Y
	if (type->type != BattleMapPartType::Type::RightWall && !damaged)
	{
		int x = pos.x;
		int z = pos.z;

		bool found;
		for (int increment = -1; increment <= 1; increment += 2)
		{
			found = false;
			int y = pos.y + increment;
			do
			{
				if (y < 0 || y >= map.size.y)
				{
					found = true;
					break;
				}
				sp<BattleMapPart> mp = nullptr;
				auto tile = map.getTile(x, y, z);
				for (auto &o : tile->ownedObjects)
				{
					if (o->getType() == tileType)
					{
						mp = std::static_pointer_cast<TileObjectBattleMapPart>(o)->getOwner();
					}
				}
				// Could not find map part of this type or it cannot provide support
				// We ignore those that have positive "ticksUntilCollapse" as those can be saved yet
				if (!mp || mp->destroyed || mp->damaged || mp->falling)
				{
					// fail
					break;
				}
				// Found map part that provides hard support and won't collapse
				if (mp->providesHardSupport && !mp->willCollapse())
				{
					// success
					found = true;
					break;
				}
				// continue
				y += increment;
			} while (true);
			if (!found)
			{
				break;
			}
		}
		// If found both ways - cling to neighbours on Y
		if (found)
		{
			for (int increment = -1; increment <= 1; increment += 2)
			{
				int y = pos.y + increment;
				if (y < 0 || y >= map.size.y)
				{
					continue;
				}
				sp<BattleMapPart> mp = nullptr;
				auto tile = map.getTile(x, y, z);
				for (auto &o : tile->ownedObjects)
				{
					if (o->getType() == tileType)
					{
						mp = std::static_pointer_cast<TileObjectBattleMapPart>(o)->getOwner();
					}
				}
				if (!mp)
				{
					LogError("Map part disappeared? {0} {1} {2}", x, y, z);
					return false;
				}
				mp->supportedParts.emplace_back(position, type->type);
			}
			return true;
		}
	}

	providesHardSupport = false;
	return false;
}

sp<std::set<SupportedMapPart *>> BattleMapPart::getSupportedParts()
{
	sp<std::set<SupportedMapPart *>> supportedMapParts = mksp<std::set<SupportedMapPart *>>();
	auto &map = tileObject->map;
	// Since we reference supported parts by type we have to find each in it's tile by type
	for (auto &p : supportedParts)
	{
		auto tile = map.getTile(p.first);
		for (auto &obj : tile->ownedObjects)
		{
			if (obj->getType() == TileObjectBattleMapPart::convertType(p.second))
			{
				auto mp = std::static_pointer_cast<TileObjectBattleMapPart>(obj)->getOwner();
				if (mp->destroyed)
				{
					continue;
				}
				supportedMapParts->insert(mp.get());
			}
		}
	}
	return supportedMapParts;
}

void BattleMapPart::clearSupportedParts() { supportedParts.clear(); }

void BattleMapPart::ceaseBeingSupported()
{
	auto pos = tileObject->getOwningTile()->position;
	auto &map = tileObject->map;

	// Clean support providers for this map part
	for (int x = pos.x - 1; x <= pos.x + 1; x++)
	{
		for (int y = pos.y - 1; y <= pos.y + 1; y++)
		{
			for (int z = pos.z - 1; z <= pos.z + 1; z++)
			{
				if (x < 0 || x >= map.size.x || y < 0 || y >= map.size.y || z < 0 ||
				    z >= map.size.z)
				{
					continue;
				}
				auto tile = map.getTile(x, y, z);
				for (auto &o : tile->ownedObjects)
				{
					if (o->getType() == TileObject::Type::Ground ||
					    o->getType() == TileObject::Type::Feature ||
					    o->getType() == TileObject::Type::LeftWall ||
					    o->getType() == TileObject::Type::RightWall)
					{
						auto mp = std::static_pointer_cast<TileObjectBattleMapPart>(o)->getOwner();
						auto it = mp->supportedParts.begin();
						while (it != mp->supportedParts.end())
						{
							auto &p = *it;
							if (p.first == pos && p.second == type->type)
							{
								it = mp->supportedParts.erase(it);
							}
							else
							{
								it++;
							}
						}
					}
				}
			}
		}
	}
}

void BattleMapPart::ceaseSupportProvision()
{
	providesHardSupport = false;
	attemptReLinkSupports(getSupportedParts());
	supportedParts.clear();
	if (supportedItems)
	{
		for (auto &obj : this->tileObject->getOwningTile()->ownedObjects)
		{
			if (obj->getType() == TileObject::Type::Item)
			{
				std::static_pointer_cast<TileObjectBattleItem>(obj)->getItem()->tryCollapse();
			}
		}
		supportedItems = false;
	}
}

void BattleMapPart::collapse(GameState &state)
{
	// If it's already falling or destroyed or supported do nothing
	if (falling || !tileObject)
	{
		return;
	}
	// Level 0 can't collapse
	if (this->position.z == 0 && this->type->type == BattleMapPartType::Type::Ground)
	{
		this->damaged = true;
		this->type = type->destroyed_ground_tile;
	}
	else
	{
		falling = true;
		state.current_battle->queueVisionRefresh(position);
		state.current_battle->queuePathfindingRefresh(position);
		// Note: Pathfinding refresh relies on tile's battlescape parameters being updated
		// before it happens, so that battlescape parameters already account for the
		// now dysfunctional map part. Pathfinding update will only happen
		// after we call setPosition() on the map part, which will
		// call update to the battlescape parameters of the tile, which will
		// in turn make us ignore the falling map part properly
		// If we would somehow call collapse() in a way that would set falling to true but
		// would not trigger the setPosition() afterwards, this logic would fail
	}
	ceaseBeingSupported();
	ceaseSupportProvision();
	ceaseDoorFunction();
}

void BattleMapPart::update(GameState &state, unsigned int ticks)
{
	if (!tileObject)
	{
		return;
	}

	if (ticksUntilCollapse > 0)
	{
		if (ticksUntilCollapse > ticks)
		{
			ticksUntilCollapse -= ticks;
		}
		else
		{
			ticksUntilCollapse = 0;
			collapse(state);
		}
	}

	// Process falling
	if (falling)
	{
		updateFalling(state, ticks);
		return;
	}

	// Animate non-doors
	if (!door && type->animation_frames.size() > 0)
	{
		animation_frame_ticks += ticks;
		animation_frame_ticks %= TICKS_PER_FRAME_MAP_PART * type->animation_frames.size();
	}
}

void BattleMapPart::updateFalling(GameState &state, unsigned int ticks)
{
	auto fallTicksRemaining = ticks;
	auto newPosition = position;
	while (fallTicksRemaining-- > 0)
	{
		fallingSpeed += FALLING_ACCELERATION_BATTLE;
		newPosition -= Vec3<float>{0.0f, 0.0f, (fallingSpeed / TICK_SCALE)} / VELOCITY_SCALE_BATTLE;
	}

	// Collision with this tile happens when map part moves from this tile to the next
	if (floorf(newPosition.z) != floorf(position.z))
	{
		sp<BattleMapPart> rubble;
		// we may kill a unit by applying fall damage, this will trigger a stance change which will
		// remove its tile and shadow objects from the ownedObjects set (invalidating iterators)
		// we work around this by iterating over a set's copy
		auto set = tileObject->getOwningTile()->ownedObjects;
		for (auto &obj : set)
		{
			if (tileObject->getOwningTile()->ownedObjects.find(obj) ==
			    tileObject->getOwningTile()->ownedObjects.end())
			{
				continue;
			}
			switch (obj->getType())
			{
				// If there's a live ground or map mart of our type here - die
				case TileObject::Type::Ground:
				case TileObject::Type::LeftWall:
				case TileObject::Type::RightWall:
				case TileObject::Type::Feature:
				{
					auto mp = std::static_pointer_cast<TileObjectBattleMapPart>(obj)->getOwner();

					// Find if we collide into it
					if (mp->type->type == type->type ||
					    mp->type->type == BattleMapPartType::Type::Ground)
					{
						if (tileObject && mp->isAlive())
						{
							destroyed = true;
						}
					}

					// Find if we deposit rubble into it
					if ((type->type != BattleMapPartType::Type::Ground &&
					     mp->type->type == type->type) ||
					    (type->type == BattleMapPartType::Type::Ground &&
					     mp->type->type == BattleMapPartType::Type::Feature))
					{
						if (mp->isAlive())
						{
							rubble = mp;
						}
					}

					break;
				}
				case TileObject::Type::Unit:
				{
					auto u = std::static_pointer_cast<TileObjectBattleUnit>(obj)->getUnit();
					// The head of a prone unit, else the body
					// (doc/explosions-and-hazards-spec.md 4.4)
					u->applyDamage(state, getDebrisDamage(state),
					               {&state, "DAMAGETYPE_FALLING_OBJECT"},
					               u->current_body_state == BodyState::Prone ? BodyPart::Helmet
					                                                         : BodyPart::Body,
					               DamageSource::Hazard);
					break;
				}
				default:
					// Ignore other object types?
					break;
			}
		}

		if (newPosition.z < 0)
		{
			// Do not let the tiles fall through the level 0 regardless of type or collisions; a
			// part over a destroyed ground of the lowest level ends here, as an event of play
			if (!destroyed)
			{
				LogWarning("Tile at {0}, {1} fell through the ground", position.x, position.y);
			}
			destroyed = true;
		}

		// Cease to exist if destroyed
		if (destroyed)
		{
			// Landing (doc/explosions-and-hazards-spec.md 6.3): the ground and feature here take
			// the debris damage as explosive damage; debris with an explosion of its own goes off
			// when it dies below, other debris leaves smoke
			Vec3<int> tile = position;
			int damage = StateRef<DamageType>(&state, "DAMAGETYPE_EXPLOSIVE")
			                 ->dealDamage(getDebrisDamage(state), type->damageModifier);
			for (int part : {0, 3})
			{
				auto mp = BattleHazardMap::getPart(state, tile, part);
				if (mp && mp.get() != this)
				{
					mp->applyDamageDirect(state, damage, true);
				}
			}
			if (type->explosion_power <= 0)
			{
				BattleHazardMap::addSmoke(state, tile,
				                          5 * type->size + randBoundsInclusive(state.rng, 0, 10));
			}

			if (!type->rubble.empty())
			{
				if (!rubble)
				{
					// If no rubble present - spawn rubble
					rubble = mksp<BattleMapPart>();
					Vec3<int> initialPosition = position;
					rubble->damaged = true;
					rubble->owner = owner;
					rubble->position = initialPosition;
					rubble->position += Vec3<float>(0.5f, 0.5f, 0.0f);
					rubble->type = type->rubble.front();
					state.current_battle->map_parts.push_back(rubble);
					state.current_battle->map->addObjectToMap(rubble);
				}
				else
				{
					// If rubble present - increment it if possible
					auto it = std::find(type->rubble.begin(), type->rubble.end(), rubble->type);
					if (it != type->rubble.end() && ++it != type->rubble.end())
					{
						rubble->type = *it;
						rubble->setPosition(state, rubble->position);
					}
				}
			}

			die(state);
			return;
		}
	}

	setPosition(state, newPosition);
}

Vec3<int> BattleMapPart::getTilePosition() const { return tileObject->getOwningTile()->position; }

const TileMap &BattleMapPart::getMap() const { return tileObject->map; }

UString BattleMapPart::getId() const { return type.id; }

int BattleMapPart::getType() const { return (int)type->type; }

UString BattleMapPart::getSupportString() const { return providesHardSupport ? "HARD" : "SOFT"; }

void BattleMapPart::setPosition(GameState &, const Vec3<float> &pos)
{
	position = pos;
	if (!this->tileObject)
	{
		LogError("setPosition called on map part with no tile object");
		return;
	}

	this->tileObject->setPosition(pos);
}

bool BattleMapPart::isAlive() const
{
	if (falling || destroyed || willCollapse())
		return false;
	return true;
}

bool BattleMapPart::isOpenDoorWithoutPart() const
{
	// An opened door that has an open part keeps its closed type in alternative_type
	return door && door->open && !alternative_type;
}

void BattleMapPart::queueCollapse(unsigned additionalDelay)
{
	ticksUntilCollapse = TICKS_MULTIPLIER + additionalDelay;
	providesHardSupport = false;
}

void BattleMapPart::cancelCollapse() { ticksUntilCollapse = 0; }
} // namespace OpenApoc
