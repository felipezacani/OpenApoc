#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif

#include "game/state/city/vehicle.h"
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "framework/sound.h"
#include "game/state/city/agentmission.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/research.h"
#include "game/state/city/scenery.h"
#include "game/state/city/vehicleai.h"
#include "game/state/city/vehiclemission.h"
#include "game/state/city/vequipment.h"
#include "game/state/gameevent.h"
#include "game/state/gamestate.h"
#include "game/state/gametime.h"
#include "game/state/rules/aequipmenttype.h"
#include "game/state/rules/city/citycommonsamplelist.h"
#include "game/state/rules/city/scenerytiletype.h"
#include "game/state/rules/city/ufopaedia.h"
#include "game/state/rules/city/vammotype.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/rules/city/vequipmenttype.h"
#include "game/state/shared/doodad.h"
#include "game/state/shared/organisation.h"
#include "game/state/shared/projectile.h"
#include "game/state/tilemap/collision.h"
#include "game/state/tilemap/tilemap.h"
#include "game/state/tilemap/tileobject_projectile.h"
#include "game/state/tilemap/tileobject_scenery.h"
#include "game/state/tilemap/tileobject_shadow.h"
#include "game/state/tilemap/tileobject_vehicle.h"
#include "library/sp.h"
#include "library/voxel.h"
#include <array>
#include <cstdlib>
#include <fstream>
#include <glm/glm.hpp>
#include <glm/gtx/vector_angle.hpp>
#include <iostream>
#include <limits>
#include <random>

namespace OpenApoc
{

namespace
{
static const float M_2xPI = 2.0f * M_PI;
float xyToFacing(const Vec2<float> &xy)
{
	float a1 = acosf(-xy.y);
	float a2 = asinf(xy.x);
	return a2 >= 0 ? a1 : M_2xPI - a1;
}
Vec2<float> facingToXY(float facing) { return {sinf(facing), -cosf(facing)}; }
// The velocity of a vehicle moving at the given speed along a direction in fine units. The
// original takes 1536 / (3 x speed) OpenApoc ticks for a tile step, and 1536 / (2 x speed) for a
// diagonal one (doc/city-rules-spec.md 8); OpenApoc moves a velocity's length / TICK_SCALE fine
// units a tick, so the speed is scaled by the step's length in fine units over that time
Vec3<float> cityVelocity(Vec3<float> fineDirection, float speed)
{
	const auto tiles = fineDirection / VELOCITY_SCALE_CITY;
	const float longest = std::max({std::abs(tiles.x), std::abs(tiles.y), std::abs(tiles.z)});
	if (longest <= 0.0f)
	{
		return {0.0f, 0.0f, 0.0f};
	}
	const auto step = tiles / longest;
	const bool diagonal = std::abs(step.x) > 0.5f && std::abs(step.y) > 0.5f;
	const float factor = glm::length(step * VELOCITY_SCALE_CITY) * (float)TICK_SCALE *
	                     (diagonal ? 2.0f : 3.0f) / (float)VEHICLE_STEP_PROGRESS;
	return glm::normalize(fineDirection) * speed * factor;
}
// return the difference f1-f2 in the range [-pi;pi]
// a negative return value means f1 is CCW from f2.
float facingDistance(float f1, float f2)
{
	float result = f1 - f2;
	while (result > M_PI)
	{
		result -= M_2xPI;
	}
	while (result <= -M_PI)
	{
		result += M_2xPI;
	}
	return result;
}

// Road traffic (doc/city-rules-spec.md 15). The original moves a road vehicle along a track
// through each tile, from the edge it came in by to the edge it leaves by; OpenApoc moves it from
// tile centre to tile centre. Here a vehicle's place is the tile it is in, the direction it
// leaves that tile by (the original's heading), the tile beyond that edge, the direction it will
// leave that one by, and how far through its tile it is (0 to 1).
struct RoadTrafficPlace
{
	Vec3<int> tile;
	Vec2<int> exit;
	Vec3<int> next;
	Vec2<int> nextExit;
	float progress = 0.0f;
	bool straight = true;
};

// One of the four road directions from one tile to another, {0, 0} for none
Vec2<int> roadDirection(Vec3<int> from, Vec3<int> to)
{
	const int dx = to.x - from.x;
	const int dy = to.y - from.y;
	if (dx != 0 && std::abs(dx) >= std::abs(dy))
	{
		return {dx > 0 ? 1 : -1, 0};
	}
	if (dy != 0)
	{
		return {0, dy > 0 ? 1 : -1};
	}
	return {0, 0};
}

Vec2<int> roadDirection(Vec3<float> vector)
{
	if (vector.x != 0.0f && std::abs(vector.x) >= std::abs(vector.y))
	{
		return {vector.x > 0.0f ? 1 : -1, 0};
	}
	if (vector.y != 0.0f)
	{
		return {0, vector.y > 0.0f ? 1 : -1};
	}
	return {0, 0};
}

// Where a road vehicle out in the city is, as above; false when it is not a road vehicle on its
// way somewhere (in a building, carried, crashed, falling, sliding, or standing with no goal)
bool getRoadTrafficPlace(const Vehicle &v, RoadTrafficPlace &place)
{
	if (v.type->type != VehicleType::Type::Road || !v.tileObject || v.currentBuilding ||
	    v.carriedByVehicle || v.crashed || v.falling || v.sliding || v.isDead())
	{
		return false;
	}
	const auto finalGoal = v.goalWaypoints.empty() ? v.goalPosition : v.goalWaypoints.back();
	const Vec2<int> motion = roadDirection(v.goalPosition - v.position);
	if (motion == Vec2<int>{0, 0})
	{
		return false;
	}
	place.tile = v.tileObject->getOwningTile()->position;
	const Vec3<int> goalTile = {(int)std::floor(finalGoal.x), (int)std::floor(finalGoal.y),
	                            (int)std::floor(finalGoal.z)};
	// The tiles of the route after the goal's
	std::vector<Vec3<int>> after;
	if (!v.missions.empty())
	{
		const auto &path = v.missions.front().currentPlannedPath;
		auto it = std::find(path.begin(), path.end(), goalTile);
		if (it != path.end())
		{
			for (++it; it != path.end() && after.size() < 2; ++it)
			{
				after.push_back(*it);
			}
		}
	}
	// The route from the vehicle's tile on: the tile beyond the exit edge and the one after it
	std::vector<Vec3<int>> ahead;
	if (Vec2<int>{goalTile.x, goalTile.y} != Vec2<int>{place.tile.x, place.tile.y})
	{
		// On the way out of its tile
		ahead.push_back(goalTile);
		ahead.insert(ahead.end(), after.begin(), after.end());
	}
	else
	{
		// On the way in, to the centre of its tile
		ahead = after;
		place.straight = ahead.empty() || roadDirection(place.tile, ahead[0]) == motion;
	}
	place.exit = ahead.empty() ? motion : roadDirection(place.tile, ahead[0]);
	if (place.exit == Vec2<int>{0, 0})
	{
		place.exit = motion;
	}
	place.next = {place.tile.x + place.exit.x, place.tile.y + place.exit.y, place.tile.z};
	if (!ahead.empty() && ahead[0].x == place.next.x && ahead[0].y == place.next.y)
	{
		place.next.z = ahead[0].z;
	}
	place.nextExit = place.exit;
	if (ahead.size() > 1)
	{
		const auto direction = roadDirection(ahead[0], ahead[1]);
		if (direction != Vec2<int>{0, 0})
		{
			place.nextExit = direction;
		}
	}
	// Through its tile: half way at the centre, along the way it moves
	const Vec2<float> centre = {place.tile.x + 0.5f, place.tile.y + 0.5f};
	const Vec2<float> offset = Vec2<float>{v.position.x, v.position.y} - centre;
	const float along = offset.x * motion.x + offset.y * motion.y;
	place.progress = std::clamp(0.5f + along, 0.0f, 1.0f);
	return true;
}

// The road vehicles that own a tile, other than the given one
std::vector<sp<Vehicle>> roadVehiclesIn(const Tile &tile, const Vehicle &except)
{
	std::vector<sp<Vehicle>> found;
	for (auto &object : tile.ownedObjects)
	{
		if (object->getType() != TileObject::Type::Vehicle)
		{
			continue;
		}
		auto vehicle = std::static_pointer_cast<TileObjectVehicle>(object)->getVehicle();
		if (vehicle && vehicle.get() != &except)
		{
			found.push_back(vehicle);
		}
	}
	return found;
}
} // namespace

template <> const UString &StateObject<Vehicle>::getPrefix()
{
	static UString prefix = "VEHICLE_";
	return prefix;
}

template <> const UString &StateObject<Vehicle>::getTypeName()
{
	static UString name = "Vehicle";
	return name;
}

template <>
const UString &StateObject<Vehicle>::getId(const GameState &state, const sp<Vehicle> ptr)
{
	static const UString emptyString = "";
	for (auto &v : state.vehicles)
	{
		if (v.second == ptr)
			return v.first;
	}
	LogError("No vehicle matching pointer {0:p}", static_cast<void *>(ptr.get()));
	return emptyString;
}

class FlyingVehicleMover : public VehicleMover
{
  public:
	FlyingVehicleMover(Vehicle &v) : VehicleMover(v) {}
	// Vehicle is considered idle whenever it's at goal in its tile, even if it has missions to do
	void updateIdle(GameState &state)
	{
		// Crashed/falling/sliding aren't doing anything
		if (vehicle.crashed || vehicle.falling || vehicle.sliding)
		{
			return;
		}
		// Vehicles on take off mission don't do anything
		if (!vehicle.missions.empty())
		{
			if (vehicle.missions.front().type == VehicleMission::MissionType::TakeOff ||
			    vehicle.missions.front().type == VehicleMission::MissionType::Land)
			{
				return;
			}
		}
		// Vehicles below ground don't do anything
		if (vehicle.position.z < 2.0f)
		{
			return;
		}
		// Don't idle every frame
		if (vehicle.ticksAutoActionAvailable > state.gameTime.getTicks())
		{
			return;
		}
		vehicle.ticksAutoActionAvailable = state.gameTime.getTicks() + TICKS_AUTO_ACTION_DELAY;

		// Step 01: Drop carried vehicle if we ever are w/o mission
		if (vehicle.missions.empty() && vehicle.carriedVehicle)
		{
			vehicle.dropCarriedVehicle(state);
		}

		// Step 02: Try to move to preferred altitude if no mission
		if (vehicle.missions.empty() && (int)vehicle.position.z != (int)vehicle.altitude)
		{
			auto targetPos = vehicle.position;
			float diff = std::abs((int)vehicle.position.z - (int)vehicle.altitude);
			if (vehicle.position.z < (int)vehicle.altitude)
			{
				targetPos.z += diff;
			}
			else
			{
				targetPos.z -= diff;
			}
			auto tFrom = vehicle.tileObject->getOwningTile();
			auto tTo = tFrom->map.getTile(targetPos);
			if (FlyingVehicleTileHelper{vehicle.tileObject->map, vehicle}.canEnterTile(tFrom, tTo))
			{
				if (!vehicle.missions.empty())
				{
					// Will need new path after moving
					vehicle.missions.front().currentPlannedPath.clear();
				}
				auto adjustHeightMission = VehicleMission::gotoLocation(state, vehicle, targetPos);
				adjustHeightMission.currentPlannedPath.emplace_front(targetPos);
				adjustHeightMission.currentPlannedPath.emplace_front(vehicle.position);
				vehicle.addMission(state, adjustHeightMission);
				return;
			}
		}

		// Evasion under fire is the AI's (VehicleAI::evasiveStep, spec 6)
	}

	void update(GameState &state, unsigned int ticks) override
	{
		if (vehicle.falling)
		{
			updateFalling(state, ticks);
			return;
		}
		if (vehicle.sliding)
		{
			updateSliding(state, ticks);
			return;
		}
		if (vehicle.carriedByVehicle)
		{
			if (vehicle.tileObject)
			{
				auto newPos = vehicle.carriedByVehicle->position;
				newPos.z = std::max(0.0f, newPos.z - 0.5f);
				vehicle.setPosition(newPos);
				vehicle.facing = vehicle.carriedByVehicle->facing;
				vehicle.updateSprite(state);
			}
			return;
		}
		if (vehicle.crashed)
		{
			if (vehicle.smokeDoodad)
			{
				vehicle.smokeDoodad->update(state, ticks);
			}
			// Craft glide down like any flight (doc/city-rules-spec.md 9); nothing falls
			if (vehicle.type->type != VehicleType::Type::UFO &&
			    vehicle.type->type != VehicleType::Type::Flying)
			{
				updateCrashed(state, ticks);
				return;
			}
		}
		auto ticksToTurn = ticks;
		auto ticksToMove = ticks;

		unsigned lastTicksToTurn = 0;
		unsigned lastTicksToMove = 0;

		// This is amount of ticks (on average) per 1 tile travelled
		// a units travels 4 speed per second in tiles, where 4 is ticks_per_sec/tick_scale
		// so this = ticks_per_sec / (speed * ticks_per_sec / tick_scale / city_scale )
		// which simplifies to 1 / (speed / tick_scale / city_scale)
		// or to tick_scale * city_scale / speed
		int ticksPerTile = VEHICLE_STEP_PROGRESS / (3 * vehicle.getSpeed());

		// Flag whether we need to update banking and direction
		bool updateSprite = false;
		// Move until we become idle or run out of ticks
		while (ticksToMove != lastTicksToMove || ticksToTurn != lastTicksToTurn)
		{
			lastTicksToMove = ticksToMove;
			lastTicksToTurn = ticksToTurn;

			// We may have left the map and need to cease to move
			auto vehicleTile = this->vehicle.tileObject;
			if (!vehicleTile)
			{
				break;
			}

			// Advance vehicle facing to goal
			if (ticksToTurn > 0 && vehicle.facing != vehicle.goalFacing)
			{
				updateSprite = true;
				if (vehicle.ticksToTurn > 0)
				{
					if (vehicle.ticksToTurn > ticksToTurn)
					{
						vehicle.ticksToTurn -= ticksToTurn;
						vehicle.facing += vehicle.angularVelocity * (float)ticksToTurn;
						ticksToTurn = 0;
						if (vehicle.facing < 0.0f)
						{
							vehicle.facing += M_2xPI;
						}
						if (vehicle.facing >= M_2xPI)
						{
							vehicle.facing -= M_2xPI;
						}
					}
					else
					{
						ticksToTurn -= vehicle.ticksToTurn;
						vehicle.facing = vehicle.goalFacing;
						vehicle.ticksToTurn = 0;
						vehicle.angularVelocity = 0.0f;
						vehicle.ticksAutoActionAvailable = 0;
					}
				}
			}

			// Advance vehicle position to goal
			if (ticksToMove > 0 && vehicle.goalPosition != vehicle.position)
			{
				updateSprite = true;
				Vec3<float> vectorToGoal = vehicle.goalPosition - vehicle.position;
				// The speed changes while moving (doc/city-rules-spec.md 8)
				if (vehicle.velocity != Vec3<float>{0.0f, 0.0f, 0.0f})
				{
					vehicle.velocity = cityVelocity(vehicle.velocity, vehicle.getMoveSpeed());
				}
				int distanceToGoal =
				    glm::length(vectorToGoal * VELOCITY_SCALE_CITY) /
				    std::max(0.00001f, glm::length(vehicle.velocity / (float)TICK_SCALE));
				// Cannot reach in one go
				if (distanceToGoal > ticksToMove)
				{
					auto newPos = vehicle.position;
					newPos += vehicle.velocity * (float)ticksToMove / VELOCITY_SCALE_CITY /
					          (float)TICK_SCALE;
					vehicle.setPosition(newPos);
					ticksToMove = 0;
				}
				else
				// Can reach in one go
				{
					vehicle.setPosition(vehicle.goalPosition);
					vehicle.velocity = {0.0f, 0.0f, 0.0f};
					ticksToMove -= distanceToGoal;
				}
			}

			// Request new goal
			if (vehicle.position == vehicle.goalPosition && vehicle.facing == vehicle.goalFacing)
			{
				// Need to pop before checking idle
				vehicle.popFinishedMissions(state);
				// Vehicle is considered idle if at goal even if there's more missions to do
				updateIdle(state);
				int turboTiles = state.skipTurboCalculations ? ticksToMove / ticksPerTile : 0;
				int turboTilesBefore = turboTiles;
				// Get new goal from mission
				if (!vehicle.getNewGoal(state, turboTiles))
				{
					if (!vehicle.tileObject)
					{
						return;
					}
					break;
				}
				// Turbo movement
				int turboTilesMoved = turboTilesBefore - turboTiles;
				if (turboTilesMoved > 0)
				{
					// Figure out facing
					Vec3<float> vectorToGoal = vehicle.goalPosition - vehicle.position;
					Vec2<float> targetFacingVector = {vectorToGoal.x, vectorToGoal.y};
					// New facing as well?
					if (targetFacingVector.x != 0.0f || targetFacingVector.y != 0.0f)
					{
						targetFacingVector = glm::normalize(targetFacingVector);
						vehicle.goalFacing = xyToFacing(targetFacingVector);
					}
					// Move and turn instantly
					vehicle.position = vehicle.goalPosition;
					vehicle.facing = vehicle.goalFacing;
					vehicle.ticksToTurn = 0;
					vehicle.angularVelocity = 0.0f;
					updateSprite = true;
					ticksToMove -= ticksPerTile * turboTilesMoved;
				}
				float speed = vehicle.getMoveSpeed();
				// New position goal acquired, set velocity and angles
				if (vehicle.position != vehicle.goalPosition)
				{
					Vec3<float> vectorToGoal =
					    (vehicle.goalPosition - vehicle.position) * VELOCITY_SCALE_CITY;
					vehicle.velocity = cityVelocity(vectorToGoal, speed);
					Vec2<float> targetFacingVector = {vectorToGoal.x, vectorToGoal.y};
					// New facing as well?
					if (targetFacingVector.x != 0.0f || targetFacingVector.y != 0.0f)
					{
						targetFacingVector = glm::normalize(targetFacingVector);
						vehicle.goalFacing = xyToFacing(targetFacingVector);
					}
				}
				// If new position requires new facing or we acquired new facing only
				if (vehicle.facing != vehicle.goalFacing)
				{
					float d = facingDistance(vehicle.goalFacing, vehicle.facing);
					if (d > 0.0f)
					{
						// Rotate CW towards goal
						vehicle.angularVelocity = std::min(vehicle.getAngularSpeed(), d);
					}
					else
					{
						// Rotate CCW towards goal
						vehicle.angularVelocity = std::max(-vehicle.getAngularSpeed(), d);
					}
					// Establish ticks to turn
					// (turn further than we need, again, for animation purposes)
					// d += 0.12f * (float)M_PI;
					vehicle.ticksToTurn = floorf(d / vehicle.angularVelocity);

					// Here we just slow down velocity if we're moving too quickly
					if (vehicle.position != vehicle.goalPosition)
					{
						Vec3<float> vectorToGoal =
						    (vehicle.goalPosition - vehicle.position) * VELOCITY_SCALE_CITY;
						int ticksToMove =
						    std::max(floorf(glm::length(vectorToGoal) /
						                    glm::length(vehicle.velocity) * (float)TICK_SCALE) -
						                 5.0f,
						             2.0f);
						if (ticksToMove < vehicle.ticksToTurn)
						{
							vehicle.velocity *=
							    std::abs(vehicle.angularVelocity) * TURNING_SLOW_DOWN_CORRECTION;
						}
					}
				}
			}
		}
		// Update sprite if required
		if (updateSprite)
		{
			vehicle.updateSprite(state);
		}
	}
};

class GroundVehicleMover : public VehicleMover
{
  public:
	GroundVehicleMover(Vehicle &v) : VehicleMover(v) {}

	void update(GameState &state, unsigned int ticks) override
	{
		if (vehicle.falling)
		{
			updateFalling(state, ticks);
			return;
		}
		if (vehicle.sliding)
		{
			updateSliding(state, ticks);
			return;
		}
		if (vehicle.carriedByVehicle)
		{
			auto newPos = vehicle.carriedByVehicle->position;
			newPos.z = std::max(0.0f, newPos.z - 0.5f);
			vehicle.setPosition(newPos);
			vehicle.facing = vehicle.carriedByVehicle->facing;
			vehicle.updateSprite(state);
			return;
		}
		if (vehicle.crashed)
		{
			if (vehicle.smokeDoodad)
			{
				vehicle.smokeDoodad->update(state, ticks);
			}
			updateCrashed(state, ticks);
			return;
		}

		auto ticksToMove = ticks;
		// This is amount of ticks (on average) per 1 tile travelled
		// a units travels 4 speed per second in tiles, where 4 is ticks_per_sec/tick_scale
		// so this = ticks_per_sec / (speed * ticks_per_sec / tick_scale / city_scale )
		// which simplifies to 1 / (speed / tick_scale / city_scale)
		// or to tick_scale * city_scale / speed
		int ticksPerTile = VEHICLE_STEP_PROGRESS / (3 * vehicle.getSpeed());

		unsigned lastTicksToMove = 0;

		// A road vehicle whose tile is no longer a road is destroyed (doc/city-rules-spec.md 14);
		// falling when the tile is gone is an OpenApoc extra
		if (vehicle.tileObject && vehicle.type->type == VehicleType::Type::Road)
		{
			auto scenery = vehicle.tileObject->getOwningTile()->presentScenery;
			if (!scenery || scenery->type->tile_type != SceneryTileType::TileType::Road)
			{
				if (!scenery && config().getBool("OpenApoc.NewFeature.CrashingGroundVehicles"))
				{
					vehicle.startFalling(state);
				}
				else
				{
					vehicle.die(state);
				}
				return;
			}
		}
		// See that we're not in the air
		if (vehicle.tileObject && !vehicle.tileObject->getOwningTile()->presentScenery &&
		    !vehicle.city->map->getTile(vehicle.goalPosition)->presentScenery &&
		    (vehicle.goalWaypoints.empty() ||
		     !vehicle.city->map->getTile(vehicle.goalWaypoints.back())->presentScenery))
		{
			if (config().getBool("OpenApoc.NewFeature.CrashingGroundVehicles"))
			{
				vehicle.startFalling(state);
			}
			else
			{
				vehicle.die(state);
			}
			return;
		}

		// Flag whether we need to update banking and direction
		bool updateSprite = false;
		// Move until we become idle or run out of ticks
		while (ticksToMove != lastTicksToMove)
		{
			lastTicksToMove = ticksToMove;

			// We may have left the map and need to cease to move
			auto vehicleTile = this->vehicle.tileObject;
			if (!vehicleTile)
			{
				break;
			}

			// Advance vehicle position to goal
			if (ticksToMove > 0 && vehicle.goalPosition != vehicle.position)
			{
				updateSprite = true;
				Vec3<float> vectorToGoal = vehicle.goalPosition - vehicle.position;
				// The speed changes while moving (doc/city-rules-spec.md 8)
				if (vehicle.velocity != Vec3<float>{0.0f, 0.0f, 0.0f})
				{
					vehicle.velocity = cityVelocity(vehicle.velocity, vehicle.getMoveSpeed());
				}
				int distanceToGoal =
				    glm::length(vectorToGoal * VELOCITY_SCALE_CITY) /
				    std::max(0.00001f, glm::length(vehicle.velocity / (float)TICK_SCALE));
				// Stopped behind the traffic ahead (doc/city-rules-spec.md 15)
				if (vehicle.trafficSpeedCap == 0 && vehicle.currentSpeed == 0)
				{
					break;
				}
				const bool reaches = distanceToGoal <= (int)ticksToMove;
				auto newPos = vehicle.goalPosition;
				if (!reaches)
				{
					newPos = vehicle.position + vehicle.velocity * (float)ticksToMove /
					                                VELOCITY_SCALE_CITY / (float)TICK_SCALE;
				}
				// Waiting for the next tile to clear: no further than the edge of this one
				if (vehicle.trafficStopAtEdge)
				{
					const auto tile = vehicleTile->getOwningTile()->position;
					static const float EDGE = 0.01f;
					float part = 1.0f;
					for (int axis = 0; axis < 2; axis++)
					{
						const float from = vehicle.position[axis];
						const float to = newPos[axis];
						if ((int)std::floor(to) == tile[axis] || to == from)
						{
							continue;
						}
						const float edge = to > from ? tile[axis] + 1.0f - EDGE : tile[axis] + EDGE;
						part = std::min(part, std::max(0.0f, (edge - from) / (to - from)));
					}
					if (part < 1.0f)
					{
						vehicle.setPosition(vehicle.position + (newPos - vehicle.position) * part);
						vehicle.currentSpeed = 0;
						ticksToMove = 0;
						continue;
					}
				}
				// Cannot reach in one go
				if (!reaches)
				{
					vehicle.setPosition(newPos);
					ticksToMove = 0;
				}
				else
				// Can reach in one go
				{
					vehicle.setPosition(vehicle.goalPosition);
					vehicle.velocity = {0.0f, 0.0f, 0.0f};
					ticksToMove -= distanceToGoal;
				}
			}

			// Request new goal
			if (vehicle.position == vehicle.goalPosition)
			{
				bool waypoint = false;
				if (!vehicle.goalWaypoints.empty())
				{
					vehicle.goalPosition = vehicle.goalWaypoints.front();
					vehicle.goalWaypoints.pop_front();
					waypoint = true;
				}
				else
				{
					vehicle.popFinishedMissions(state);
					int turboTiles = state.skipTurboCalculations ? ticksToMove / ticksPerTile : 0;
					int turboTilesBefore = turboTiles;
					// Get new goal from mission
					if (!vehicle.getNewGoal(state, turboTiles))
					{
						if (!vehicle.tileObject)
						{
							return;
						}
						break;
					}
					// Turbo movement
					int turboTilesMoved = turboTilesBefore - turboTiles;
					if (turboTilesMoved > 0)
					{
						vehicle.position = vehicle.goalPosition;
						vehicle.facing = vehicle.goalFacing;
						updateSprite = true;
						ticksToMove -= ticksPerTile * turboTilesMoved;
					}
				}
				float speed = vehicle.getMoveSpeed();
				// New position goal acquired, set velocity and angles
				if (vehicle.position != vehicle.goalPosition)
				{
					// Set up waypoint if got new position from mission
					if (!waypoint)
					{
						// If changing height
						if (vehicle.position.z != vehicle.goalPosition.z)
						{
							auto heightCurrent = vehicle.position.z - floorf(vehicle.position.z);
							auto heightGoal =
							    vehicle.goalPosition.z - floorf(vehicle.goalPosition.z);
							bool fromFlat = heightCurrent < 0.25f || heightCurrent > 0.75f;
							bool toFlat = heightGoal < 0.25f || heightGoal > 0.75f;
							// If we move from flat to flat then we're changing from into to onto
							// Change Z in the middle of the way
							if (fromFlat && toFlat)
							{
								vehicle.goalWaypoints.push_back(vehicle.goalPosition);
								// Add waypoint after midpoint at target z level
								Vec3<float> waypoint = {
								    vehicle.position.x * 0.45f + vehicle.goalPosition.x * 0.55f,
								    vehicle.position.y * 0.45f + vehicle.goalPosition.y * 0.55f,
								    vehicle.goalPosition.z};
								vehicle.goalWaypoints.push_front(waypoint);
								// Add waypoint before midpoint at current z level
								vehicle.goalPosition.x =
								    vehicle.position.x * 0.55f + vehicle.goalPosition.x * 0.45f;
								vehicle.goalPosition.y =
								    vehicle.position.y * 0.55f + vehicle.goalPosition.y * 0.45f;
								vehicle.goalPosition.z = vehicle.position.z;
							}
							else
								// If we're on flat surface then first move to midpoint then start
								// to
								// change Z
								if (fromFlat)
								{
									vehicle.goalWaypoints.push_back(vehicle.goalPosition);
									// Add midpoint waypoint at target z level
									vehicle.goalPosition.x =
									    (vehicle.position.x + vehicle.goalPosition.x) / 2.0f;
									vehicle.goalPosition.y =
									    (vehicle.position.y + vehicle.goalPosition.y) / 2.0f;
									vehicle.goalPosition.z = vehicle.position.z;
								}
								// Else if we end on flat surface first change Z then move flat
								else if (toFlat)
								{
									vehicle.goalWaypoints.push_back(vehicle.goalPosition);
									// Add midpoint waypoint at current z level
									vehicle.goalPosition.x =
									    (vehicle.position.x + vehicle.goalPosition.x) / 2.0f;
									vehicle.goalPosition.y =
									    (vehicle.position.y + vehicle.goalPosition.y) / 2.0f;
								}
							// If we're moving from nonflat to nonflat then we need no midpoint at
							// all
						}
					}

					Vec3<float> vectorToGoal =
					    (vehicle.goalPosition - vehicle.position) * VELOCITY_SCALE_CITY;
					vehicle.velocity = cityVelocity(vectorToGoal, speed);
					Vec2<float> targetFacingVector = {vectorToGoal.x, vectorToGoal.y};
					// New facing as well?
					if (targetFacingVector.x != 0.0f || targetFacingVector.y != 0.0f)
					{
						targetFacingVector = glm::normalize(targetFacingVector);
						vehicle.goalFacing = xyToFacing(targetFacingVector);
					}
				}
				// If new position requires new facing or we acquired new facing only
				if (vehicle.facing != vehicle.goalFacing)
				{
					vehicle.facing = vehicle.goalFacing;
					updateSprite = true;
				}
			}
		}
		// Update sprite if required
		if (updateSprite)
		{
			vehicle.updateSprite(state);
		}
	}
};

// A walker (the Overspawn, doc/vehicle-ai-spec.md section 11): tile steps from its mission's
// path, turning one eighth per original tick before moving, its height following the ground tiles
// by the progress through the step; solid scenery in a step's box stops it to smash the scenery
class WalkerVehicleMover : public VehicleMover
{
	Vec3<float> stepStart;
	Vec3<int> stepFrom = {0, 0, 0};

	static int eighth(float facing)
	{
		const int e = (int)std::lround(facing / (float)(M_PI / 4.0));
		return ((e % 8) + 8) % 8;
	}

	Vec3<int> tilePosition() const { return vehicle.tileObject->getOwningTile()->position; }
	Vec3<int> goalTile() const
	{
		return {(int)std::floor(vehicle.goalPosition.x), (int)std::floor(vehicle.goalPosition.y),
		        (int)std::floor(vehicle.goalPosition.z)};
	}

	// The smash check (`0x41580`), on starting a step and when a smash animation ends
	void checkObstacle(GameState &state)
	{
		auto &map = *vehicle.city->map;
		const auto to = goalTile();
		auto obstacle = VehicleAI::walkerObstacle(map, stepFrom, to);
		if (obstacle && vehicle.walkerState == VehicleType::WALKER_SMASHING)
		{
			VehicleAI::walkerSmash(state, vehicle, obstacle);
			obstacle = VehicleAI::walkerObstacle(map, stepFrom, to);
		}
		if (obstacle)
		{
			vehicle.walkerState = VehicleType::WALKER_SMASHING;
			vehicle.walkerFrame = 0;
			vehicle.walkerHold = VehicleAI::WALKER_SMASH_HOLD;
		}
		else
		{
			vehicle.walkerState = VehicleType::WALKER_STANDING;
			vehicle.walkerFrame = 0;
			// The ground of the goal may have changed
			if (map.tileIsValid(to))
			{
				vehicle.goalPosition = map.getTile(to)->getRestingPosition();
			}
		}
	}

  public:
	WalkerVehicleMover(Vehicle &v) : VehicleMover(v), stepStart(v.position)
	{
		if (v.tileObject)
		{
			stepFrom = tilePosition();
		}
	}

	void update(GameState &state, unsigned int ticks) override
	{
		if (vehicle.falling)
		{
			updateFalling(state, ticks);
			return;
		}
		if (vehicle.crashed || !vehicle.tileObject)
		{
			return;
		}
		bool updateSprite = false;

		// Original ticks: the smash animation, the hold and turning
		vehicle.walkerTicks += ticks;
		while (vehicle.walkerTicks >= (int)TICKS_MULTIPLIER)
		{
			vehicle.walkerTicks -= TICKS_MULTIPLIER;
			if (vehicle.walkerState == VehicleType::WALKER_SMASHING)
			{
				vehicle.walkerFrame++;
				if (vehicle.walkerFrame >= VehicleAI::WALKER_SMASH_FRAMES)
				{
					checkObstacle(state);
				}
			}
			if (vehicle.walkerHold > 0)
			{
				vehicle.walkerHold--;
				continue;
			}
			if (vehicle.position == vehicle.goalPosition)
			{
				continue;
			}
			const Vec2<float> toGoal = {vehicle.goalPosition.x - vehicle.position.x,
			                            vehicle.goalPosition.y - vehicle.position.y};
			if (toGoal.x == 0.0f && toGoal.y == 0.0f)
			{
				continue;
			}
			const int wanted = eighth(xyToFacing(glm::normalize(toGoal)));
			const int current = eighth(vehicle.facing);
			if (wanted != current)
			{
				const int clockwise = (wanted - current + 8) % 8;
				const int next = (current + (clockwise <= 4 ? 1 : 7)) % 8;
				vehicle.facing = (float)next * (float)(M_PI / 4.0);
				vehicle.goalFacing = vehicle.facing;
				updateSprite = true;
			}
		}

		const bool turning = (vehicle.goalPosition.x != vehicle.position.x ||
		                      vehicle.goalPosition.y != vehicle.position.y) &&
		                     eighth(xyToFacing(glm::normalize(
		                         Vec2<float>{vehicle.goalPosition.x - vehicle.position.x,
		                                     vehicle.goalPosition.y - vehicle.position.y}))) !=
		                         eighth(vehicle.facing);
		if (vehicle.walkerHold > 0 || vehicle.walkerState == VehicleType::WALKER_SMASHING ||
		    turning)
		{
			vehicle.velocity = {0.0f, 0.0f, 0.0f};
			if (updateSprite)
			{
				vehicle.updateSprite(state);
			}
			return;
		}

		// Under way again after a smash or a turn
		if (vehicle.goalPosition != vehicle.position)
		{
			vehicle.velocity =
			    glm::normalize((vehicle.goalPosition - vehicle.position) * VELOCITY_SCALE_CITY) *
			    vehicle.getMoveSpeed();
		}
		unsigned ticksToMove = ticks;
		unsigned lastTicksToMove = 0;
		while (ticksToMove != lastTicksToMove)
		{
			lastTicksToMove = ticksToMove;
			if (!vehicle.tileObject)
			{
				return;
			}
			if (ticksToMove > 0 && vehicle.goalPosition != vehicle.position)
			{
				updateSprite = true;
				const Vec3<float> vectorToGoal = vehicle.goalPosition - vehicle.position;
				const float speed = std::max(0.00001f, glm::length(vehicle.velocity));
				const int ticksToGoal =
				    glm::length(vectorToGoal * VELOCITY_SCALE_CITY) / (speed / (float)TICK_SCALE);
				if (ticksToGoal > (int)ticksToMove)
				{
					vehicle.setPosition(vehicle.position + vehicle.velocity * (float)ticksToMove /
					                                           VELOCITY_SCALE_CITY /
					                                           (float)TICK_SCALE);
					ticksToMove = 0;
				}
				else
				{
					vehicle.setPosition(vehicle.goalPosition);
					ticksToMove -= ticksToGoal;
				}
				// The walking frame: the progress through the step, 10 frames
				const float total = glm::length(vehicle.goalPosition - stepStart);
				const float done = glm::length(vehicle.position - stepStart);
				vehicle.walkerFrame =
				    total > 0.0f ? std::min(9, (int)(done / total * 384.0f) / 39) : 0;
			}
			if (vehicle.position != vehicle.goalPosition)
			{
				continue;
			}
			// A new step
			vehicle.velocity = {0.0f, 0.0f, 0.0f};
			vehicle.walkerFrame = 0;
			vehicle.popFinishedMissions(state);
			int turboTiles = 0;
			if (!vehicle.getNewGoal(state, turboTiles))
			{
				break;
			}
			if (!vehicle.tileObject)
			{
				return;
			}
			stepStart = vehicle.position;
			stepFrom = tilePosition();
			if (vehicle.position == vehicle.goalPosition)
			{
				continue;
			}
			checkObstacle(state);
			const Vec3<float> vectorToGoal =
			    (vehicle.goalPosition - vehicle.position) * VELOCITY_SCALE_CITY;
			vehicle.velocity = glm::normalize(vectorToGoal) * vehicle.getMoveSpeed();
			// Stop to smash or turn first
			if (vehicle.walkerState == VehicleType::WALKER_SMASHING ||
			    ((vectorToGoal.x != 0.0f || vectorToGoal.y != 0.0f) &&
			     eighth(xyToFacing(glm::normalize(Vec2<float>{vectorToGoal.x, vectorToGoal.y}))) !=
			         eighth(vehicle.facing)))
			{
				vehicle.velocity = {0.0f, 0.0f, 0.0f};
				break;
			}
		}
		if (updateSprite)
		{
			vehicle.updateSprite(state);
		}
	}
};

VehicleMover::VehicleMover(Vehicle &v) : vehicle(v) {}

namespace
{
float inline reduceAbsValue(float value, float by)
{
	if (value > 0)
	{
		if (value > by)
		{
			value -= by;
		}
		else
		{
			value = 0;
		}
	}
	else
	{
		if (value < -by)
		{
			value += by;
		}
		else
		{
			value = 0;
		}
	}
	return value;
}
} // namespace

void VehicleMover::updateFalling(GameState &state, unsigned int ticks)
{
	auto fallTicksRemaining = ticks;

	auto &map = *vehicle.city->map;

	if (vehicle.angularVelocity != 0)
	{
		vehicle.facing += vehicle.angularVelocity * (float)ticks;
		if (vehicle.facing < 0.0f)
		{
			vehicle.facing += M_2xPI;
		}
		if (vehicle.facing >= M_2xPI)
		{
			vehicle.facing -= M_2xPI;
		}
	}

	while (fallTicksRemaining-- > 0)
	{
		auto newPosition = vehicle.position;

		// Random doodads 2% chance if low health
		auto vehicleHealth = vehicle.getHealth();
		// Check that vehicle health is not zero or we try to divide by zero
		if (vehicleHealth != 0 && vehicle.getMaxHealth() / vehicle.getHealth() >= 3 &&
		    randBoundsExclusive(state.rng, 0, 100) < 2)
		{
			LogWarning("Doodads");
			UString doodadId = randBool(state.rng) ? "DOODAD_1_AUTOCANNON" : "DOODAD_2_AIRGUARD";
			auto doodadPos = vehicle.position;
			doodadPos.x += (float)randBoundsInclusive(state.rng, -3, 3) / 10.0f;
			doodadPos.y += (float)randBoundsInclusive(state.rng, -3, 3) / 10.0f;
			doodadPos.z += (float)randBoundsInclusive(state.rng, -3, 3) / 10.0f;
			vehicle.city->placeDoodad({&state, doodadId}, doodadPos);
			fw().soundBackend->playSample(state.city_common_sample_list->vehicleExplosion,
			                              vehicle.position, 0.25f);
		}

		vehicle.velocity.z -= FV_ACCELERATION;
		vehicle.velocity.x = reduceAbsValue(vehicle.velocity.x, FV_ACCELERATION / 8);
		vehicle.velocity.y = reduceAbsValue(vehicle.velocity.y, FV_ACCELERATION / 8);
		newPosition += vehicle.velocity / (float)TICK_SCALE / VELOCITY_SCALE_BATTLE;

		// If we fell downwards see if we went from a tile with into scenery
		if ((int)vehicle.position.z != (int)newPosition.z)
		{
			if (vehicle.tileObject && vehicle.tileObject->getOwningTile() &&
			    vehicle.tileObject->getOwningTile()->presentScenery)
			{
				auto presentScenery = vehicle.tileObject->getOwningTile()->presentScenery;
				if (presentScenery &&
				    presentScenery->type->getATVMode() == SceneryTileType::WalkMode::Into)
				{
					// We went through "Into" scenery, force landing on it
					newPosition = vehicle.position;
					newPosition.z = floorf(vehicle.position.z);
				}
			}
		}

		// Fell outside map
		if (!map.tileIsValid(newPosition))
		{
			vehicle.die(state, false, nullptr);
			return;
		}

		// Check tile we're in (or falling into)
		auto tile = map.getTile(newPosition);
		bool newTile = (Vec3<int>)newPosition != (Vec3<int>)vehicle.position;
		if (tile->presentScenery)
		{
			auto collisionDamage =
			    std::max((float)vehicle.type->health * FV_COLLISION_DAMAGE_MIN,
			             (float)std::min(FV_COLLISION_DAMAGE_LIMIT,
			                             (float)tile->presentScenery->type->constitution *
			                                 FV_COLLISION_DAMAGE_CONSTITUTION_MULTIPLIER));
			auto atvMode = tile->presentScenery->type->getATVMode();
			bool tryPlowThrough = tile->presentScenery->initialPosition.z != -1;
			if (tryPlowThrough)
			{
				switch (atvMode)
				{
					case SceneryTileType::WalkMode::Into:
					case SceneryTileType::WalkMode::Onto:
						if (newPosition.z >= tile->getRestingPosition(false, true).z)
						{
							tryPlowThrough = false;
						}
						break;
					case SceneryTileType::WalkMode::None:
						if (tile->presentScenery->type->height >= 12)
						{
							// Only try to plow through high Nones once
							tryPlowThrough = newTile;
						}
						else if (newPosition.z >= tile->getRestingPosition(false, true).z)
						{
							tryPlowThrough = false;
						}
						break;
				}
			}
			bool plowedThrough = false;
			if (tryPlowThrough)
			{
				// Crash chance depends on velocity and weight, scenery resists with constitution
				// Weight of Annihilator is >4500, Hawk >5300, Valkyrie >3300, Phoenix ~900
				// Provided:
				// - Velocity mult of 1.5 for high speed, divisor of 125 and flat value of 50
				// - Constitution of 20
				// Typical results are:
				// - Fast Hawk			: 113%/73% plow chance before/after reduction
				// - Fast Annihilator	: 104%/64% plow chance before/after reduction
				// - Fast Valkyrie		: 90%/50% plow chance before/after reduction
				// - Fast Phoenix		: 61%/21% plow chance before/after reduction
				float velocityMult =
				    (glm::length(vehicle.velocity) > FV_PLOW_CHANCE_HIGH_SPEED_THRESHOLD)
				        ? FV_PLOW_CHANCE_HIGH_SPEED_MULTIPLIER
				        : 1.0f;
				int plowThroughChance =
				    FV_PLOW_CHANCE_FLAT +
				    velocityMult * vehicle.getWeight() * FV_PLOW_CHANCE_WEIGHT_MULTIPLIER -
				    (float)tile->presentScenery->type->constitution *
				        FV_PLOW_CHANCE_CONSTITUTION_MULTIPLIER;
				plowedThrough = randBoundsExclusive(state.rng, 0, 100) < plowThroughChance;
				if (plowedThrough)
				{
					// Allow "into" to remain damaged, kill others outright
					tile->presentScenery->die(state, atvMode != SceneryTileType::WalkMode::Into);

					// "None" scenery damages our face if we plowed through it
					// Otherwise (Into/Onto) no damage as we will still get damage on landing
					// A 12.5% chance to evade damage
					if (atvMode == SceneryTileType::WalkMode::None &&
					    randBoundsExclusive(state.rng, 0,
					                        FV_COLLISION_DAMAGE_ONE_IN_CHANCE_TO_EVADE) > 0 &&
					    vehicle.applyDamage(state, collisionDamage, 0))
					{
						// Died
						return;
					}
				}
			}
			if (!plowedThrough && atvMode == SceneryTileType::WalkMode::None &&
			    tile->presentScenery->type->height >= 12)
			{
				// Didn't plow through
				bool movedToTheSide = false;
				if ((int)vehicle.position.x != (int)newPosition.x)
				{
					movedToTheSide = true;
					newPosition.x = vehicle.position.x;
					vehicle.velocity.x = 0.0f;
				}
				if ((int)vehicle.position.y != (int)newPosition.y)
				{
					movedToTheSide = true;
					newPosition.y = vehicle.position.y;
					vehicle.velocity.y = 0.0f;
				}
				// If we moved to the side of other tile into scenery then
				// cancel movement on this tick and try again with capped velocity
				if (movedToTheSide)
				{
					// "None" scenery gives half damage for bouncing off
					// A 12.5% chance to evade damage
					if (randBoundsExclusive(state.rng, 0,
					                        FV_COLLISION_DAMAGE_ONE_IN_CHANCE_TO_EVADE) > 0 &&
					    vehicle.applyDamage(state, collisionDamage / 2, 0))
					{
						// Died
						return;
					}
					// Cancel movement
					continue;
				}
				// If we moved only downwards then we land on the scenery, so force it
				newPosition.z = floorf(newPosition.z);
			}
		}
		vehicle.setPosition(newPosition);

		// See if we've landed
		tile = vehicle.tileObject->getOwningTile();
		auto presentScenery = tile->presentScenery;
		if (presentScenery)
		{
			auto atvMode = presentScenery->type->getATVMode();
			switch (atvMode)
			{
				case SceneryTileType::WalkMode::None:
				case SceneryTileType::WalkMode::Onto:
				case SceneryTileType::WalkMode::Into:
				{
					if (newPosition.z <= tile->getRestingPosition(false, true).z)
					{
						vehicle.falling = false;
					}
					break;
				}
			}
			// Landed
			if (!vehicle.falling)
			{
				// A 12.5% chance to evade damage
				auto collisionDamage =
				    std::max((float)vehicle.type->health * FV_COLLISION_DAMAGE_MIN,
				             std::min(FV_COLLISION_DAMAGE_LIMIT,
				                      (float)presentScenery->type->constitution *
				                          FV_COLLISION_DAMAGE_CONSTITUTION_MULTIPLIER));
				if (randBoundsExclusive(state.rng, 0, FV_COLLISION_DAMAGE_ONE_IN_CHANCE_TO_EVADE) >
				        0 &&
				    vehicle.applyDamage(state, collisionDamage / 2, 0))
				{
					// Died
					return;
				}
				// Move to resting position in the tile
				Vec3<float> newGoal = tile->getRestingPosition(false, true);
				vehicle.goalWaypoints.push_back(newGoal);
				newPosition.z = newGoal.z;
				// Translate Z velocity into XY velocity
				Vec2<float> vel2d = {vehicle.velocity.x, vehicle.velocity.y};
				if (vel2d.x != 0.0f || vel2d.y != 0.0f)
				{
					vel2d = glm::normalize(vel2d) * vehicle.velocity.z / 3.0f;
					vehicle.velocity.x -= vel2d.x;
					vehicle.velocity.y -= vel2d.y;
				}
				vehicle.velocity.z = 0;
				vehicle.setPosition(newPosition);
				vehicle.goalPosition = vehicle.position;
				vehicle.angularVelocity /= 2.0f;
				// Start sliding and eventually crash if:
				// - Flying vehicle
				// - Ground vehicle fell into an unpassable tile
				// - Ground vehicle fell into a tile which has different resting height and vehicle
				// height
				//   (which is something like a tunnel or terminus at base)
				if (!vehicle.type->isGround() || atvMode == SceneryTileType::WalkMode::None ||
				    (vehicle.type->type == VehicleType::Type::Road &&
				     presentScenery->type->tile_type != SceneryTileType::TileType::Road) ||
				    vehicle.position.z != tile->getRestingPosition(false, true).z)
				{
					vehicle.sliding = true;
					vehicle.goalWaypoints.clear();
				}
				// Fell into passable tile -> will move to resting position
				else
				{
					// Stop residual movement
					vehicle.velocity = {0.0f, 0.0f, 0.0f};
					vehicle.angularVelocity = 0.0f;
				}
				break;
			}
		}
	}

	vehicle.updateSprite(state);
}

void VehicleMover::updateCrashed(GameState &state, unsigned int ticks [[maybe_unused]])
{
	// Tile underneath us is dead?
	if (vehicle.tileObject && vehicle.tileObject->getOwningTile() &&
	    vehicle.tileObject->getOwningTile()->presentScenery)
	{
		vehicle.setCrashed(state, false);
		vehicle.startFalling(state);
	}
}

void VehicleMover::updateSliding(GameState &state, unsigned int ticks)
{
	// Slided off?
	auto presentScenery =
	    vehicle.tileObject ? vehicle.tileObject->getOwningTile()->presentScenery : nullptr;
	if (!presentScenery)
	{
		vehicle.sliding = false;
		vehicle.startFalling(state);
		return;
	}

	auto crashTicksRemaining = ticks;

	auto &map = *vehicle.city->map;

	if (vehicle.angularVelocity != 0)
	{
		vehicle.facing += vehicle.angularVelocity * (float)ticks;
		if (vehicle.facing < 0.0f)
		{
			vehicle.facing += M_2xPI;
		}
		if (vehicle.facing >= M_2xPI)
		{
			vehicle.facing -= M_2xPI;
		}
	}

	while (crashTicksRemaining-- > 0)
	{
		auto newPosition = vehicle.position;

		// Random doodads 2% chance if low health
		if (vehicle.getMaxHealth() / vehicle.getHealth() >= 3 &&
		    randBoundsExclusive(state.rng, 0, 100) < 2)
		{
			UString doodadId = randBool(state.rng) ? "DOODAD_1_AUTOCANNON" : "DOODAD_2_AIRGUARD";
			auto doodadPos = vehicle.position;
			doodadPos.x += (float)randBoundsInclusive(state.rng, -3, 3) / 10.0f;
			doodadPos.y += (float)randBoundsInclusive(state.rng, -3, 3) / 10.0f;
			doodadPos.z += (float)randBoundsInclusive(state.rng, -3, 3) / 10.0f;
			vehicle.city->placeDoodad({&state, doodadId}, doodadPos);
			fw().soundBackend->playSample(state.city_common_sample_list->vehicleExplosion,
			                              vehicle.position, 0.25f);
		}

		vehicle.velocity.x = reduceAbsValue(vehicle.velocity.x, FV_ACCELERATION);
		vehicle.velocity.y = reduceAbsValue(vehicle.velocity.y, FV_ACCELERATION);
		if (vehicle.velocity.x == 0.0f && vehicle.velocity.y == 0.0f)
		{
			vehicle.angularVelocity = 0.0f;
			vehicle.sliding = false;
			vehicle.crash(state, nullptr);
			vehicle.updateSprite(state);
			break;
		}

		newPosition += vehicle.velocity / (float)TICK_SCALE / VELOCITY_SCALE_BATTLE;

		// Fell outside map
		if (!map.tileIsValid(newPosition))
		{
			vehicle.die(state, false, nullptr);
			return;
		}

		// If moved do a different tile it must not have higher resting position than us and be
		// valid
		if ((Vec3<int>)newPosition != (Vec3<int>)vehicle.position)
		{
			// If no scenery in toTile that means we've slided off
			auto toTile = map.getTile(newPosition);
			if (!toTile->presentScenery)
			{
				vehicle.setPosition(newPosition);
				vehicle.updateSprite(state);
				vehicle.sliding = false;
				vehicle.startFalling(state);
				return;
			}
			// Expecting to have scenery in fromTile as checked above
			auto fromTile = map.getTile(newPosition);

			auto fromATVMode = fromTile->presentScenery->type->getATVMode();
			auto toATVMode = toTile->presentScenery->type->getATVMode();
			switch (fromATVMode)
			{
				case SceneryTileType::WalkMode::Into:
					// Bumped into something, stop
					if (toATVMode != SceneryTileType::WalkMode::Into)
					{
						// Stop moving and cancel this tick movement (will crash on next update)
						vehicle.velocity = {0.0f, 0.0f, 0.0f};
						continue;
					}
					break;
				case SceneryTileType::WalkMode::None:
				case SceneryTileType::WalkMode::Onto:
					// Went from high enough onto/none to into, falling
					if (toATVMode == SceneryTileType::WalkMode::Into &&
					    newPosition.z - floorf(newPosition.z) > 0.15f)
					{
						vehicle.setPosition(newPosition);
						vehicle.updateSprite(state);
						vehicle.sliding = false;
						vehicle.startFalling(state);
						return;
					}
					// Otherwise see that nothing blocks us
					auto upPos = newPosition;
					upPos.z += 1.0f;
					if (map.tileIsValid(upPos) && map.getTile(upPos)->presentScenery)
					{
						// Stop moving and cancel this tick movement (will crash on next update)
						vehicle.velocity = {0.0f, 0.0f, 0.0f};
						continue;
					}
					break;
			}
		}
		vehicle.setPosition(newPosition);
	}
	vehicle.updateSprite(state);
}

VehicleMover::~VehicleMover() = default;

Vehicle::~Vehicle() = default;

void Vehicle::leaveDimensionGate(GameState &state)
{
	// No portals to leave from. return here
	if (city->portals.empty())
	{
		return;
	}
	auto portal = city->portals.begin();
	std::uniform_int_distribution<int> portal_rng(0, city->portals.size() - 1);
	std::advance(portal, portal_rng(state.rng));
	auto initialPosition = (*portal)->getPosition();
	auto initialFacing = 0.0f;

	LogInfo("Leaving dimension gate {0}", this->name);
	LogAssert(this->betweenDimensions == true);
	if (this->tileObject)
	{
		LogError("Trying to launch already-launched vehicle");
		return;
	}
	if (this->currentBuilding)
	{
		LogError("Vehicle leaving dimension gate from a building?");
		return;
	}
	this->position = initialPosition;
	this->goalPosition = initialPosition;
	this->facing = initialFacing;
	this->goalFacing = initialFacing;
	if (city->map)
	{
		city->map->addObjectToMap(state, shared_from_this());
	}
	if (state.current_city == city)
	{
		fw().soundBackend->playSample(state.city_common_sample_list->dimensionShiftOut, position);
		if (owner == state.getAliens())
		{
			fw().pushEvent(
			    new GameVehicleEvent(GameEventType::UfoSpotted, {&state, shared_from_this()}));
		}
	}
	this->betweenDimensions = false;
}

void Vehicle::enterDimensionGate(GameState &state)
{
	LogAssert(this->betweenDimensions == false);
	carriedByVehicle.clear();
	crashed = false;
	if (this->currentBuilding)
	{
		LogError("Vehicle entering dimension gate from a building?");
		return;
	}
	if (carriedVehicle)
	{
		dropCarriedVehicle(state);
	}
	removeFromMap(state);
	if (state.current_city == city)
	{
		fw().soundBackend->playSample(state.city_common_sample_list->dimensionShiftIn, position);
	}
	this->position = {-9001, -9001, -9001};
	this->facing = 0.0f;
	this->goalFacing = 0.0f;
	this->ticksToTurn = 0;
	this->angularVelocity = 0.0f;
	this->betweenDimensions = true;
}

void Vehicle::leaveBuilding(GameState &state, Vec3<float> initialPosition, float initialFacing)
{
	LogInfo("Launching {0}", this->name);
	if (this->tileObject)
	{
		LogError("Trying to launch already-launched vehicle");
		return;
	}
	auto bld = this->currentBuilding;
	if (bld)
	{
		bld->currentVehicles.erase({&state, shared_from_this()});
		this->currentBuilding = "";
	}
	this->position = initialPosition;
	this->goalPosition = initialPosition;
	this->facing = initialFacing;
	this->goalFacing = initialFacing;
	// A craft leaves a building at speed 4 at most (doc/city-rules-spec.md 8)
	this->currentSpeed = std::min(4, static_cast<int>(getSpeed()));
	this->speedTicks = 0;
	if (city->map)
	{
		city->map->addObjectToMap(state, shared_from_this());
	}
}

void Vehicle::enterBuilding(GameState &state, StateRef<Building> b)
{
	carriedByVehicle.clear();
	crashed = false;
	if (b->currentVehicles.find(&state) != b->currentVehicles.end())
	{
		LogError("Vehicle already in a building?");
		return;
	}
	this->currentBuilding = b;
	b->currentVehicles.insert({&state, shared_from_this()});

	if (carriedVehicle)
	{
		carriedVehicle->enterBuilding(state, b);
		carriedVehicle->processRecoveredVehicle(state);
		carriedVehicle.clear();
	}

	removeFromMap(state);

	this->position = type->isGround() ? b->carEntranceLocation : *b->landingPadLocations.begin();
	this->position += Vec3<float>{0.5f, 0.5f, 0.5f};
	this->facing = 0.0f;
	this->goalFacing = 0.0f;
	this->ticksToTurn = 0;
	this->angularVelocity = 0.0f;
	fuelShortageReported = false;
}

void Vehicle::setupMover()
{
	if (type->type == VehicleType::Type::Walker)
	{
		this->mover.reset(new WalkerVehicleMover(*this));
	}
	else if (type->isGround())
	{
		this->mover.reset(new GroundVehicleMover(*this));
	}
	else
	{
		this->mover.reset(new FlyingVehicleMover(*this));
	}
	animationDelay = 0;
	animationFrame = type->animation_sprites.begin();
}

/**
 * Remove all tile objects that belongs to vehicle.
 */
void Vehicle::removeFromMap(GameState &state)
{
	if (smokeDoodad)
	{
		smokeDoodad->remove(state);
		smokeDoodad = nullptr;
	}
	if (shadowObject)
	{
		shadowObject->removeFromMap();
		shadowObject = nullptr;
	}
	if (tileObject)
	{
		tileObject->removeFromMap();
		tileObject = nullptr;
	}
}

/**
 * Set the vehicle crashed (or not).
 */
void Vehicle::setCrashed(GameState &state, bool crashed)
{
	if (smokeDoodad)
	{
		smokeDoodad->remove(state);
		smokeDoodad = nullptr;
	}
	if (crashed)
	{
		sp<Doodad> smoke = mksp<Doodad>(position + SMOKE_DOODAD_SHIFT,
		                                StateRef<DoodadType>{&state, "DOODAD_13_SMOKE_FUME"});
		city->map->addObjectToMap(smoke);
		smokeDoodad = smoke;
	}
	this->crashed = crashed;
}

void Vehicle::processRecoveredVehicle(GameState &state)
{
	std::list<sp<VEquipment>> scrappedEquipment;
	for (auto &e : equipment)
	{
		if (!moduleInUse(e))
		{
			if (randBoundsExclusive(state.rng, 0, 100) >= FV_CHANCE_TO_RECOVER_EQUIPMENT)
			{
				scrappedEquipment.push_back(e);
			}
		}
	}
	for (auto &e : scrappedEquipment)
	{
		removeEquipment(e);
		if (state.economy.find(e->type.id) != state.economy.end())
		{
			auto &economy = state.economy[e->type.id];
			owner->balance += economy.currentPrice * FV_SCRAPPED_COST_PERCENT / 100;
		}
		if (e->ammo > 0 && e->type->ammo_type &&
		    state.economy.find(e->type->ammo_type.id) != state.economy.end())
		{
			auto &economy = state.economy[e->type->ammo_type.id];
			owner->balance +=
			    e->getAmmoStoreUnits() * economy.currentPrice * FV_SCRAPPED_COST_PERCENT / 100;
		}
		if (owner == state.getPlayer())
		{
			fw().pushEvent(new GameSomethingDiedEvent(
			    GameEventType::VehicleModuleScrapped,
			    format("{0} - {1}", getFormattedVehicleNameForEventMessage(state), e->type->name),
			    position));
		}
	}
	if (randBoundsExclusive(state.rng, 0, 100) > FV_CHANCE_TO_RECOVER_VEHICLE)
	{
		while (!currentAgents.empty())
		{
			auto agent = *currentAgents.begin();
			agent->enterBuilding(state, currentBuilding);
		}
		if (currentBuilding->base)
		{
			// Base, de-equip
			for (auto &e : equipment)
			{
				e->unequipToBase(state, currentBuilding->base);
			}
		}
		else
		{
			// No base, sell
			for (auto &e : equipment)
			{
				int price = 0;
				if (state.economy.find(e->type.id) != state.economy.end())
				{
					auto &economy = state.economy[e->type.id];
					price = economy.currentPrice;
				}
				owner->balance += price * FV_SCRAPPED_COST_PERCENT / 100;
				if (e->ammo > 0)
				{
					price = 0;
					if (state.economy.find(e->type->ammo_type.id) != state.economy.end())
					{
						auto &economy = state.economy[e->type->ammo_type.id];
						price = economy.currentPrice;
					}
					owner->balance +=
					    e->getAmmoStoreUnits() * price * FV_SCRAPPED_COST_PERCENT / 100;
				}
			}
		}
		int price = 0;
		if (state.economy.find(type.id) != state.economy.end())
		{
			auto &economy = state.economy[type.id];
			price = economy.currentPrice;
		}
		owner->balance += price * FV_SCRAPPED_COST_PERCENT / 100;
		if (owner == state.getPlayer())
		{
			fw().pushEvent(new GameSomethingDiedEvent(GameEventType::VehicleRecovered,
			                                          getFormattedVehicleNameForEventMessage(state),
			                                          "", position));
		}
		die(state, true);
	}
	else
	{
		if (owner == state.getPlayer())
		{
			fw().pushEvent(new GameVehicleEvent(GameEventType::VehicleRecovered,
			                                    {&state, shared_from_this()}));
		}
	}
}

void Vehicle::dropCarriedVehicle(GameState &state)
{
	carriedVehicle->crashed = false;
	carriedVehicle->startFalling(state);
	carriedVehicle->carriedByVehicle.clear();
	carriedVehicle.clear();
}

void Vehicle::provideService(GameState &state, bool otherOrg)
{
	if (!currentBuilding)
	{
		LogError("Called provideService when not in building, wtf?");
		return;
	}
	bool agentPriority = type->provideFreightAgent;
	if (agentPriority)
	{
		provideServicePassengers(state, otherOrg);
		if (type->provideFreightBio || !otherOrg)
		{
			provideServiceCargo(state, true, otherOrg);
		}
		if (type->provideFreightCargo || !otherOrg)
		{
			provideServiceCargo(state, false, otherOrg);
		}
	}
	else
	{
		if (type->provideFreightBio || !otherOrg)
		{
			provideServiceCargo(state, true, otherOrg);
		}
		if (type->provideFreightCargo || !otherOrg)
		{
			provideServiceCargo(state, false, otherOrg);
		}
		if (type->provideFreightAgent || !otherOrg)
		{
			provideServicePassengers(state, otherOrg);
		}
	}
}

void Vehicle::provideServiceCargo(GameState &state, bool bio, bool otherOrg)
{
	StateRef<Building> destination = getServiceDestination(state);
	int spaceRemaining = bio ? getMaxBio() - getBio() : getMaxCargo() - getCargo();
	for (auto &c : currentBuilding->cargo)
	{
		// No space left
		if (spaceRemaining == 0)
		{
			break;
		}
		// Cargo spent
		if (c.count == 0)
		{
			continue;
		}
		// Won't ferry other orgs
		if (c.destination->owner != owner && !otherOrg)
		{
			continue;
		}
		// Won't ferry because dislikes
		if (otherOrg &&
		    (config().getBool("OpenApoc.NewFeature.FerryChecksRelationshipWhenBuying") ||
		     c.cost == 0))
		{
			if (owner->isRelatedTo(c.destination->owner) == Organisation::Relation::Hostile)
			{
				continue;
			}
			if (c.originalOwner &&
			    owner->isRelatedTo(c.originalOwner) == Organisation::Relation::Hostile)
			{
				continue;
			}
		}
		// Won't ferry different kind of cargo
		if ((c.type == Cargo::Type::Bio) != bio)
		{
			continue;
		}
		// Won't ferry if already picked destination and doesn't match
		if (destination && c.destination != destination)
		{
			continue;
		}
		// How much can we pick up
		int maxAmount = (!config().getBool("OpenApoc.NewFeature.EnforceCargoLimits") &&
		                 this->owner == state.getPlayer())
		                    ? c.count
		                    : std::min(spaceRemaining / c.space * c.divisor, c.count);
		if (maxAmount == 0)
		{
			continue;
		}
		// Here's where we're going
		if (!destination)
		{
			destination = c.destination;
		}
		// Split cargo and load up
		auto newCargo = c;
		newCargo.count = maxAmount;
		c.count -= maxAmount;
		cargo.push_back(newCargo);
		spaceRemaining -= maxAmount * c.space / c.divisor;
	}
}

void Vehicle::provideServicePassengers(GameState &state, bool otherOrg)
{
	StateRef<Building> destination = getServiceDestination(state);
	int spaceRemaining = getMaxPassengers() - getPassengers();
	bool pickedUpPassenger = false;
	do
	{
		pickedUpPassenger = false;
		for (auto a : currentBuilding->currentAgents)
		{
			// No space left
			if (spaceRemaining == 0)
			{
				break;
			}
			// Agent doesn't want pickup
			if (a->missions.empty() ||
			    a->missions.front().type != AgentMission::MissionType::AwaitPickup)
			{
				continue;
			}
			// Won't ferry other orgs
			if (a->missions.front().targetBuilding->owner != owner && !otherOrg)
			{
				continue;
			}
			// Won't ferry because dislikes
			if (otherOrg && owner->isRelatedTo(a->owner) == Organisation::Relation::Hostile)
			{
				continue;
			}
			// Won't ferry if already picked destination and doesn't match
			if (destination && a->missions.front().targetBuilding != destination)
			{
				continue;
			}
			// Here's where we're going
			if (!destination)
			{
				destination = a->missions.front().targetBuilding;
			}
			// Load up
			a->enterVehicle(state, {&state, shared_from_this()});
			spaceRemaining--;
			pickedUpPassenger = true;
			break;
		}
	} while (pickedUpPassenger);
}

StateRef<Building> Vehicle::getServiceDestination(GameState &state)
{
	bool cargoArrived = false;
	bool bioArrived = false;
	bool recoveryArrived = false;
	bool transferArrived = false;
	std::set<StateRef<Organisation>> suppliers;
	StateRef<Building> destination;
	// Specimens unloaded at a base, checked against its containment below
	std::map<UString, unsigned> arrivedAliens;

	// Step 01: Find first cargo destination and remove arrived cargo
	for (auto it = cargo.begin(); it != cargo.end();)
	{
		if (cargoDeliverableAtCurrentBuilding(*it))
		{
			it->destination = currentBuilding;
			// Only add aliens if alien containment is available at base
			const auto vehicleContainsAlienLoot = cargoContainsAlienLoot();
			const auto alienContainmentExists =
			    currentBuilding->base ? currentBuilding->base->alienContainmentExists() : false;

			// Vehicle must be stopped from unloading alien cargo when vehicle has alien loot but
			// base has no alien containment
			const auto isVehicleAllowedToUnloadAlienCargo =
			    !(vehicleContainsAlienLoot && !alienContainmentExists);

			if (!isVehicleAllowedToUnloadAlienCargo)
			{
				fw().pushEvent(
				    new GameVehicleEvent(GameEventType::VehicleWithAlienLootInBaseWithNoContainment,
				                         {&state, shared_from_this()}));
			}
			// Only unload alien cargo when base has alien containment
			if (it->type == Cargo::Type::Bio && !isVehicleAllowedToUnloadAlienCargo)
			{
				it++;
				continue;
			}

			if (it->type == Cargo::Type::Bio && currentBuilding->base)
			{
				arrivedAliens[it->id] += it->count;
			}
			it->arrive(state, cargoArrived, bioArrived, recoveryArrived, transferArrived,
			           suppliers);
			it = cargo.erase(it);
		}
		else
		{
			// Only force-ferry non-loot cargoes
			if (it->count != 0 && !destination && it->originalOwner)
			{
				destination = it->destination;
			}
			it++;
		}
	}
	if (!arrivedAliens.empty())
	{
		currentBuilding->base->checkAlienArrival(state, arrivedAliens);
	}
	// Step 02: Find first agent destination and remove arrived agents
	std::list<StateRef<Agent>> agentsToRemove;
	for (auto a : currentAgents)
	{
		// Remove agents if wounded and this is their home base
		if (a->modified_stats.health < a->current_stats.health &&
		    a->homeBuilding == currentBuilding)
		{
			agentsToRemove.push_back(a);
		}
		// Skip agents that are just on this craft without a mission
		if (a->missions.empty() ||
		    a->missions.front().type != AgentMission::MissionType::AwaitPickup)
		{
			continue;
		}
		if (a->missions.front().targetBuilding == currentBuilding)
		{
			agentsToRemove.push_back(a);
			continue;
		}
		if (!destination)
		{
			destination = a->missions.front().targetBuilding;
		}
	}
	for (auto &a : agentsToRemove)
	{
		a->enterBuilding(state, currentBuilding);
	}

	// Step 03: Arrival events
	// Transfer
	if (transferArrived)
	{
		fw().pushEvent(new GameBaseEvent(GameEventType::TransferArrived, currentBuilding->base,
		                                 nullptr, false));
	}
	if (bioArrived)
	{
		fw().pushEvent(new GameBaseEvent(GameEventType::TransferArrived, currentBuilding->base,
		                                 nullptr, true));
	}
	// Loot
	if (recoveryArrived)
	{
		fw().pushEvent(new GameBaseEvent(GameEventType::RecoveryArrived, currentBuilding->base));
	}
	// Purchase
	if (cargoArrived)
	{
		for (auto &o : suppliers)
		{
			fw().pushEvent(
			    new GameBaseEvent(GameEventType::CargoArrived, currentBuilding->base, o));
		}
	}
	return destination;
}

void Vehicle::die(GameState &state, bool silent, StateRef<Vehicle> attacker)
{
	health = 0;
	if (!silent)
	{
		if (this->tileObject)
		{
			auto doodad = city->placeDoodad(StateRef<DoodadType>{&state, "DOODAD_3_EXPLOSION"},
			                                this->tileObject->getCenter());
			fw().soundBackend->playSample(state.city_common_sample_list->vehicleExplosion,
			                              position);
		}
		else
		{
			LogWarning("Tileobject is nullpointer");
		}
	}
	auto id = getId(state, shared_from_this());
	if (carriedVehicle)
	{
		dropCarriedVehicle(state);
	}
	if (carriedByVehicle)
	{
		carriedByVehicle->carriedVehicle.clear();
		carriedByVehicle.clear();
	}
	// Clear projectiles
	for (auto &c : state.cities)
	{
		for (auto &p : c.second->projectiles)
		{
			if (p->trackedVehicle.id == id)
			{
				p->turnRate = 0;
				p->trackedVehicle.clear();
				p->trackedObject = nullptr;
			}
		}
	}
	// Clear targets
	VehicleAI::forget(state, id);
	for (auto &v : state.vehicles)
	{
		for (auto &m : v.second->missions)
		{
			if (m.targetVehicle.id == id)
			{
				m.targetVehicle.clear();
			}
			for (auto it = m.targets.begin(); it != m.targets.end();)
			{
				if ((*it).id == id)
				{
					it = m.targets.erase(it);
				}
				else
				{
					it++;
				}
			}
		}
	}
	removeFromMap(state);

	if (currentBuilding)
	{
		currentBuilding->currentVehicles.erase(StateRef<Vehicle>(&state, shared_from_this()));
	}

	// Everyone aboard dies; the player hears of each (doc/city-rules-spec.md 1).
	// Copy the list before iterating since die() modifies currentAgents
	auto agentsCopy = currentAgents;
	for (auto agent : agentsCopy)
	{
		agent->die(state, false);
	}

	// Adjust relationships: brought down (unless it already was), then destroyed: the victim's
	// owner dislikes the attacker's by 10 more, which likes it by 2 (doc/organisations-spec.md 4)
	if (attacker && !crashed)
	{
		adjustRelationshipOnDowned(state, attacker);
	}
	if (attacker && attacker->owner != owner)
	{
		owner->adjustRelationTo(state, attacker->owner, -10.0f, true);
		if (attacker->owner != state.getPlayer())
		{
			attacker->owner->adjustRelationTo(state, owner, 2.0f, true);
		}
	}

	// A lost police vehicle is replaced later (doc/organisations-spec.md 7)
	if (owner.id == "ORG_MEGAPOL" && city.id == "CITYMAP_HUMAN")
	{
		if (type.id == "VEHICLETYPE_POLICE_HOVERCAR")
		{
			state.policeHovercarsPending = std::min(5, state.policeHovercarsPending + 1);
		}
		else if (type.id == "VEHICLETYPE_POLICE_CAR")
		{
			state.policeCarsPending = std::min(5, state.policeCarsPending + 1);
		}
	}

	if (!silent && city == state.current_city)
	{
		fw().pushEvent(new GameSomethingDiedEvent(
		    GameEventType::VehicleDestroyed, getFormattedVehicleNameForEventMessage(state),
		    attacker ? attacker->getFormattedVehicleNameForEventMessage(state) : "", position));
	}
	state.vehiclesDeathNote.insert(id);
}

void Vehicle::crash(GameState &state, StateRef<Vehicle> attacker)
{
	// Dislike attacker
	if (attacker)
	{
		adjustRelationshipOnDowned(state, attacker);
	}
	// Drop carried vehicle
	if (carriedVehicle)
	{
		dropCarriedVehicle(state);
	}
	// Actually crash
	crashed = true;
	health = std::min(
	    health, std::max(1, (type->crash_health > 0) ? type->crash_health - 1 : type->health / 10));
	switch (type->type)
	{
		// Every craft glides down to open ground (doc/city-rules-spec.md 9)
		case VehicleType::Type::UFO:
		case VehicleType::Type::Flying:
		{
			// Going down ends giving up, whoever the owner (`0x409C0`)
			givingUp = false;
			setMission(state, VehicleMission::crashLand(state, *this));
			addMission(state, VehicleMission::selfDestruct(state, *this), true);
			break;
		}
		case VehicleType::Type::ATV:
		case VehicleType::Type::Road:
		case VehicleType::Type::Walker:
		{
			bool found = false;
			for (auto &m : missions)
			{
				if (m.type == VehicleMission::MissionType::SelfDestruct)
				{
					found = true;
					break;
				}
			}
			if (!found)
			{
				setMission(state, VehicleMission::selfDestruct(state, *this));
			}
			break;
		}
	}
}

void Vehicle::startFalling(GameState &state, StateRef<Vehicle> attacker)
{
	// Dislike attacker
	if (attacker)
	{
		adjustRelationshipOnDowned(state, attacker);
	}
	// Drop carried vehicle
	if (carriedVehicle)
	{
		dropCarriedVehicle(state);
	}
	// Actually start falling
	falling = true;
	if (angularVelocity == 0.0f)
	{
		float vel = getSpeed() * (float)M_PI / (float)TICK_SCALE / VELOCITY_SCALE_CITY.x / 1.5f;

		switch (randBoundsInclusive(state.rng, -1, 1))
		{
			case -1:
				angularVelocity = -vel;
				break;
			case 0:
				break;
			case 1:
				angularVelocity = vel;
				break;
		}
	}
}

void Vehicle::adjustRelationshipOnDowned(GameState &state, StateRef<Vehicle> attacker)
{
	// Give score if downing alien craft
	if (attacker->owner == state.getPlayer() && owner == state.getAliens())
	{
		state.totalScore.craftShotDownUFO += type->score;
		state.weekScore.craftShotDownUFO += type->score;
	}
	// Subtract score if x-com craft
	else if (owner == state.getPlayer())
	{
		state.totalScore.craftShotDownXCom -= type->score;
		state.weekScore.craftShotDownXCom -= type->score;
	}
	// The original: a vehicle brought down dislikes its attacker's owner by 20
	// (doc/organisations-spec.md 4)
	owner->adjustRelationTo(state, attacker->owner, -20.0f, true);
}

bool Vehicle::isDead() const { return health <= 0; }

bool Vehicle::canDefend() const
{
	bool hasWeapons = false;
	for (auto &e : this->equipment)
	{
		if (e->type->type == EquipmentSlotType::VehicleWeapon)
		{
			hasWeapons = true;
		}
	}
	return hasWeapons;
}

Vec3<float> Vehicle::getMuzzleLocation() const
{
	return type->isGround()
	           ? Vec3<float>(position.x, position.y, position.z + (float)type->height / 16.0f)
	           : Vec3<float>(position.x, position.y,
	                         position.z - tileObject->getVoxelOffset().z +
	                             (float)type->height / 16.0f);
}

void Vehicle::update(GameState &state, unsigned int ticks)
{
	if (isDead() && status == VehicleStatus::Operational)
	{
		status = VehicleStatus::Destroyed;

		// Remove from building
		if (currentBuilding)
		{
			currentBuilding->currentVehicles.erase({&state, shared_from_this()});
		}
	}

	if (isDead())
	{
		return;
	}

	bool turbo = ticks > TICKS_PER_SECOND;

	VehicleAI::updateMemory(*this, ticks);

	if (stunTicksRemaining >= ticks)
	{
		stunTicksRemaining -= ticks;
		return;
	}
	else if (stunTicksRemaining > 0)
	{
		ticks -= stunTicksRemaining;
		stunTicksRemaining = 0;
	}

	// The original's decisions; a vehicle under stasis does not decide (above)
	if (VehicleAI::decides(state, *this))
	{
		VehicleAI::update(state, *this, ticks);
	}
	if (tileObject && !currentBuilding)
	{
		updateTraffic(turbo);
		updateSpeed(ticks);
	}
	else
	{
		trafficSpeedCap = -1;
		trafficStopAtEdge = false;
	}

	if (cloakTicksAccumulated < CLOAK_TICKS_REQUIRED_VEHICLE)
	{
		cloakTicksAccumulated += ticks;
	}
	if (!hasCloak())
	{
		cloakTicksAccumulated = 0;
	}
	if (teleportTicksAccumulated < TELEPORT_TICKS_REQUIRED_VEHICLE)
	{
		teleportTicksAccumulated += ticks;
	}
	if (!hasTeleporter())
	{
		teleportTicksAccumulated = 0;
	}

	if (!this->missions.empty())
	{
		this->missions.front().update(state, *this, ticks);
	}

	popFinishedMissions(state);

	int maxShield = this->getMaxShield();
	if (maxShield)
	{
		this->shieldRecharge += ticks;
		if (this->shieldRecharge > TICKS_PER_SECOND)
		{
			this->shield += this->getShieldRechargeRate() * this->shieldRecharge / TICKS_PER_SECOND;
			this->shieldRecharge %= TICKS_PER_SECOND;
			if (this->shield > maxShield)
			{
				this->shield = maxShield;
			}
		}
	}

	// Moving
	if (this->mover)
	{
		this->mover->update(state, ticks);
	}

	// Animation and firing (not on turbo)
	auto vehicleTile = this->tileObject;
	if (vehicleTile && !turbo)
	{
		if (!this->type->animation_sprites.empty())
		{
			nextFrame(ticks);
		}

		// Vehicles that are taking off or landing don't attempt to fire
		bool attemptFire = true;
		if (!type->isGround() && !missions.empty())
		{
			if (missions.front().type == VehicleMission::MissionType::TakeOff ||
			    missions.front().type == VehicleMission::MissionType::Land)
			{
				attemptFire = false;
			}
		}
		if (attemptFire)
		{
			// An organisation's chaser with no weapon left to use turns Evasive (spec 7)
			VehicleAI::checkUnarmedChaser(state, *this);
			bool has_active_weapon = false;
			for (auto &equipment : this->equipment)
			{
				if (equipment->type->type != EquipmentSlotType::VehicleWeapon)
					continue;
				equipment->update(ticks);
				if (!crashed && !falling && getAIProfile(state).mayFire && equipment->canFire())
				{
					has_active_weapon = true;
				}
			}

			if (has_active_weapon)
			{
				// First fire where told to manually
				if (manualFire)
				{
					fireWeaponsManual(state);
				}
				else
				{
					// Each weapon at the building of a building mission or at the AI's target,
					// point defence at the chosen missile (spec 7). No turning in place: a craft
					// turns by flying (spec 6).
					VehicleAI::fire(state, *this);
				}
			}
		}
	}
	manualFire = false;
}

void Vehicle::burnFuel(GameState &state)
{
	// Only X-COM craft out in the city burn fuel, moving or not (city-rules-spec.md 1)
	if (owner != state.getPlayer() || !tileObject || currentBuilding || crashed || falling ||
	    sliding)
	{
		return;
	}
	sp<VEquipment> engine = getEngine();
	if (!engine || engine->type->max_ammo <= 0)
	{
		return;
	}
	const int step = getFuelStep();
	engine->ammo = std::max(0, engine->ammo - step);
	if (engine->ammo > 0)
	{
		// One step or less left: the craft is sent home, with the message unless it is already
		// on its way there (doc/game-sequence-spec.md 6)
		if (engine->ammo <= step && homeBuilding && homeBuilding->base)
		{
			bool goingHome = false;
			for (auto &m : missions)
			{
				goingHome = goingHome || (m.type == VehicleMission::MissionType::GotoBuilding &&
				                          m.targetBuilding == homeBuilding);
			}
			if (!goingHome)
			{
				fw().pushEvent(new GameVehicleEvent(GameEventType::VehicleLowFuel,
				                                    {&state, shared_from_this()}));
				setMission(state, VehicleMission::gotoBuilding(state, *this, homeBuilding));
			}
		}
		return;
	}
	// Out of fuel
	if (config().getBool("OpenApoc.NewFeature.CrashingOutOfFuel"))
	{
		fw().pushEvent(
		    new GameVehicleEvent(GameEventType::VehicleNoFuel, {&state, shared_from_this()}));
		if (type->isGround())
		{
			crash(state, nullptr);
		}
		else
		{
			startFalling(state);
		}
	}
	else
	{
		fw().pushEvent(new GameSomethingDiedEvent(GameEventType::VehicleNoFuel,
		                                          getFormattedVehicleNameForEventMessage(state), "",
		                                          position));
		// An explosion, but no "Vehicle destroyed" message
		city->placeDoodad({&state, "DOODAD_3_EXPLOSION"}, tileObject->getCenter());
		fw().soundBackend->playSample(state.city_common_sample_list->vehicleExplosion, position);
		die(state, true);
	}
}

void Vehicle::updateEachSecond(GameState &state)
{
	// Update cargo
	updateCargo(state);
	// Automated missions
	if (missions.empty() && !currentBuilding && owner != state.getPlayer())
	{
		if (type->type == VehicleType::Type::Walker)
		{
			// The Overspawn walks to buildings whatever it was doing (doc/vehicle-ai-spec.md
			// section 11)
			setMission(state, VehicleMission::overspawnWalk(state, *this, {}));
		}
		else if (owner == state.getAliens())
		{
			// An escort with nobody left gives up (vehicle-ai-spec.md section 5); other aliens with
			// nothing to do take the original's default flight until their legs run out (section
			// 8), in the alien city for ever
			if (city.id == "CITYMAP_HUMAN" && aiProfile == VehicleAIProfile::UFO_ESCORT)
			{
				givingUp = true;
			}
			if (city.id == "CITYMAP_HUMAN" && givingUp)
			{
				setMission(state, VehicleMission::gotoPortal(state, *this));
			}
			else
			{
				setMission(state, VehicleMission::defaultFlight(state, *this));
			}
		}
		else
		{
			setMission(state, VehicleMission::gotoBuilding(state, *this));
		}
	}
}

void Vehicle::updateCargo(GameState &state)
{
	if (crashed || falling)
	{
		return;
	}
	// Cannot order to ferry if aggressive and in city
	if (!currentBuilding && attackMode == AttackMode::Aggressive)
	{
		return;
	}
	// Already ferrying
	if (!missions.empty() && missions.back().type == VehicleMission::MissionType::OfferService)
	{
		return;
	}
	// See if need to ferry
	bool needFerry = false;
	for (auto &c : cargo)
	{
		// Either this is non-combat loot, or this loot belongs to this building
		// Don't keep trying to ferry combat loot to other building as we're NOT going to move
		// when we check it in getServiceDestination method!
		if (c.originalOwner || cargoDeliverableAtCurrentBuilding(c))
		{
			needFerry = true;
			break;
		}
	}
	if (!needFerry)
	{
		for (auto &a : currentAgents)
		{
			if (!a->missions.empty() &&
			    a->missions.front().type == AgentMission::MissionType::AwaitPickup)
			{
				needFerry = true;
				break;
			}
		}
	}
	if (needFerry)
	{
		setMission(state, VehicleMission::offerService(state, *this));
	}
}

int Vehicle::getWalkerFacing() const
{
	switch (VehicleType::getDirectionSmall(facing))
	{
		case VehicleType::Direction::NE:
			return 1;
		case VehicleType::Direction::E:
			return 2;
		case VehicleType::Direction::SE:
			return 3;
		case VehicleType::Direction::S:
			return 4;
		case VehicleType::Direction::SW:
			return 5;
		case VehicleType::Direction::W:
			return 6;
		case VehicleType::Direction::NW:
			return 7;
		default:
			return 0;
	}
}

void Vehicle::updateSprite(GameState &state [[maybe_unused]])
{
	// Walkers are drawn from their animation (TileObjectVehicle::getWalkerFrame)
	if (type->type == VehicleType::Type::Walker)
	{
		banking = VehicleType::Banking::Flat;
		direction = VehicleType::getDirectionSmall(facing);
		shadowDirection = direction;
		return;
	}
	// Set banking
	if (ticksToTurn > 0 && angularVelocity > 0.0f)
	{
		banking = VehicleType::Banking::Right;
	}
	else if (ticksToTurn > 0 && angularVelocity < 0.0f)
	{
		banking = VehicleType::Banking::Left;
	}
	else if ((velocity.x != 0.0f || velocity.y != 0.0f) && velocity.z > 0.0f)
	{
		banking = VehicleType::Banking::Ascending;
	}
	else if ((velocity.x != 0.0f || velocity.y != 0.0f) && velocity.z < 0.0f)
	{
		banking = VehicleType::Banking::Descending;
	}
	else
	{
		banking = VehicleType::Banking::Flat;
	}
	// UFOs don't care about banking and direction being correct
	// Otherwise ensure banking is valid
	if (type->type != VehicleType::Type::UFO)
	{
		if (type->directional_sprites.find(banking) == type->directional_sprites.end())
		{
			banking = VehicleType::Banking::Flat;
		}
	}

	// Set direction
	switch (banking)
	{
		case VehicleType::Banking::Right:
		case VehicleType::Banking::Left:
			direction = VehicleType::getDirectionLarge(facing);
			// UFOs don't care about banking and direction being correct
			// Otherwise ensure direction is valid
			if (type->type == VehicleType::Type::UFO)
			{
				break;
			}
			if (type->directional_sprites.at(banking).find(direction) !=
			    type->directional_sprites.at(banking).end())
			{
				break;
			}
		// Fall-through since this direction is not valid
		case VehicleType::Banking::Ascending:
		case VehicleType::Banking::Descending:
		case VehicleType::Banking::Flat:
			direction = VehicleType::getDirectionSmall(facing);
			// UFOs don't care about banking and direction being correct
			// Otherwise ensure direction is valid
			if (type->type == VehicleType::Type::UFO)
			{
				break;
			}
			// If still invalid we must cancel banking (can happen for grounds)
			if (type->directional_sprites.at(banking).find(direction) !=
			    type->directional_sprites.at(banking).end())
			{
				break;
			}
			banking = VehicleType::Banking::Flat;
			break;
	}

	// Set shadow direction
	shadowDirection = direction;
	if (!type->directional_shadow_sprites.empty() &&
	    type->directional_shadow_sprites.find(shadowDirection) ==
	        type->directional_shadow_sprites.end())
	{
		switch (shadowDirection)
		{
			case VehicleType::Direction::NNE:
			case VehicleType::Direction::NEE:
			case VehicleType::Direction::SEE:
			case VehicleType::Direction::SSE:
			case VehicleType::Direction::SSW:
			case VehicleType::Direction::SWW:
			case VehicleType::Direction::NWW:
			case VehicleType::Direction::NNW:
				// If direction is from large set then try small set
				shadowDirection = VehicleType::getDirectionSmall(facing);
				if (type->directional_shadow_sprites.find(shadowDirection) !=
				    type->directional_shadow_sprites.end())
				{
					break;
				}
			// Fall-through, we have to settle for north
			default:
				shadowDirection = VehicleType::Direction::N;
				break;
		}
	}
}

sp<VEquipment> Vehicle::getEngine() const
{
	for (auto &e : equipment)
	{
		if (e->type->type == EquipmentSlotType::VehicleEngine)
		{
			return e;
		}
	}
	return nullptr;
}

bool Vehicle::hasEngine() const
{
	bool hasSlot = false;
	for (auto &s : type->equipment_layout_slots)
	{
		if (s.type == EquipmentSlotType::VehicleEngine)
		{
			hasSlot = true;
			break;
		}
	}
	if (hasSlot)
	{
		return (bool)getEngine();
	}
	else
	{
		return true;
	}
}

bool Vehicle::applyDamage(GameState &state, int damage, float armour)
{
	bool soundHandled = false;
	return applyDamage(state, damage, armour, soundHandled, nullptr);
}

bool Vehicle::applyDamage(GameState &state, int damage, float armour, bool &soundHandled,
                          StateRef<Vehicle> attacker)
{
	if (this->owner == state.getPlayer())
	{
		damage = (double)damage * config().getFloat("OpenApoc.Cheat.DamageReceivedMultiplier");
	}
	if (attacker && attacker->owner == state.getPlayer())
	{
		damage = (double)damage * config().getFloat("OpenApoc.Cheat.DamageInflictedMultiplier");
	}

	if (this->shield <= damage)
	{
		if (this->shield > 0)
		{
			damage -= this->shield;
			this->shield = 0;

			// destroy the shield modules
			for (auto it = this->equipment.begin(); it != this->equipment.end();)
			{
				if ((*it)->type->type == EquipmentSlotType::VehicleGeneral &&
				    (*it)->type->shielding > 0)
				{
					it = this->equipment.erase(it);
				}
				else
				{
					++it;
				}
			}
		}

		damage -= (int)armour;
		if (damage > 0)
		{
			// Below the crash constitution a craft goes down (doc/city-rules-spec.md 9)
			bool wasBelowCrashThreshold = health < type->crash_health;
			const int healthBefore = health;
			this->health -= damage;
			VehicleAI::recordDamage(*this, damage);
			if (this->health > 0 && owner == state.getPlayer())
			{
				reportDamage(state, healthBefore);
			}
			if (this->health <= 0)
			{
				// Destroying the Overspawn opens its autopsy
				if (type.id == VehicleAI::OVERSPAWN_TYPE_ID)
				{
					StateRef<ResearchTopic>{&state, "RESEARCH_UNLOCK_OVERSPAWN_AUTOPSY"}
					    ->forceComplete();
				}
				die(state, false, attacker);
				soundHandled = true;
				return true;
			}
			else if (!wasBelowCrashThreshold && health < type->crash_health && !crashed && !falling)
			{
				// Nobody keeps it as target once it goes down (`0x582C0`, vehicle-ai-spec 12)
				VehicleAI::dropAsTarget(state, *this);
				crash(state, attacker);
				return false;
			}
		}
	}
	else
	{
		this->shield -= damage;
		if (config().getBool("OpenApoc.NewFeature.AlternateVehicleShieldSound"))
		{
			fw().soundBackend->playSample(state.city_common_sample_list->shieldHit, position);
			soundHandled = true;
		}
	}
	return false;
}

std::optional<GameEventType> Vehicle::damageBand(int maxHealth, int healthBefore, int healthAfter)
{
	// The original reports the most severe band a hit takes an X-COM craft into: below a quarter,
	// half, or one less than its maximum health (doc/game-sequence-spec.md 6)
	const std::array<std::pair<int, GameEventType>, 3> bands = {
	    std::pair<int, GameEventType>{maxHealth / 4, GameEventType::VehicleHeavyDamage},
	    std::pair<int, GameEventType>{maxHealth / 2, GameEventType::VehicleModerateDamage},
	    std::pair<int, GameEventType>{maxHealth - 1, GameEventType::VehicleLightDamage}};
	for (const auto &[threshold, event] : bands)
	{
		if (healthBefore >= threshold && healthAfter < threshold)
		{
			return event;
		}
	}
	return std::nullopt;
}

void Vehicle::reportDamage(GameState &state, int healthBefore)
{
	if (auto band = damageBand(getMaxHealth(), healthBefore, health))
	{
		fw().pushEvent(new GameVehicleEvent(*band, {&state, shared_from_this()}));
	}
}

bool Vehicle::handleCollision(GameState &state, Collision &c, bool &soundHandled)
{
	if (!this->tileObject)
	{
		LogError("It's possible multiple projectiles hit the same tile in the same tick (?)");
		return false;
	}

	auto projectile = c.projectile.get();
	if (projectile)
	{
		// Stasis: a fixed second that a new hit starts again (vehicle-ai-spec.md section 7)
		if (projectile->stunTicks > 0)
		{
			stunTicksRemaining = VehicleAI::STASIS_TICKS;
			currentSpeed = 0;
		}
		const auto armourDirection = hitSide(c.position);

		float armourValue = 0.0f;
		auto armour = this->type->armour.find(armourDirection);
		if (armour != this->type->armour.end())
		{
			armourValue = armour->second;
		}

		return applyDamage(state, randDamage050150(state.rng, projectile->damage), armourValue,
		                   soundHandled, projectile->firerVehicle);
	}
	return false;
}

VehicleType::ArmourDirection Vehicle::hitSide(Vec3<float> point) const
{
	using D = VehicleType::ArmourDirection;
	if (!tileObject)
	{
		return D::Front;
	}
	// The hit voxel in the vehicle's model, found as the collision check finds it
	const auto &voxelSize = tileObject->map.voxelMapSize;
	auto objPos = tileObject->getCenter() - tileObject->getVoxelOffset();
	objPos *= Vec3<float>{voxelSize};
	const Vec3<int> hit = Vec3<int>{glm::round(point * Vec3<float>{voxelSize})} - Vec3<int>{objPos};
	const auto modelSize = type->size.at(type->getVoxelMapFacing(facing)) * voxelSize;
	auto solid = [&](Vec3<int> v)
	{
		if (v.x < 0 || v.y < 0 || v.z < 0 || v.x >= modelSize.x || v.y >= modelSize.y ||
		    v.z >= modelSize.z)
		{
			return false;
		}
		auto voxelMap = tileObject->getVoxelMap(v / voxelSize, false);
		return voxelMap && voxelMap->getBit(v % voxelSize);
	};

	// The hit's direction from the model's centre in eighths clockwise from north (sector 0 from
	// north-west to north), less the facing in eighths, halved to a quarter
	const int dx = hit.x - modelSize.x / 2;
	const int dy = modelSize.y / 2 - hit.y;
	int sector;
	if (dx > 0)
	{
		sector = dy > 0 ? (dy > dx ? 1 : 2) : (-dy > dx ? 4 : 3);
	}
	else
	{
		sector = dy > 0 ? (dy > -dx ? 0 : 7) : (-dy > -dx ? 5 : 6);
	}
	const int facingEighths = (int)std::lround(facing / (float)(M_PI / 4.0)) & 7;
	static const D quarters[4] = {D::Front, D::Right, D::Rear, D::Left};
	auto side = quarters[((sector - facingEighths + 8) % 8) / 2];

	// On the model's bottom or top layer, a hit whose neighbour one step further out (in x and y)
	// is part of the model lies on that face rather than at its edge
	const bool bottom = !solid(hit - Vec3<int>{0, 0, 1});
	const bool top = !solid(hit + Vec3<int>{0, 0, 1});
	if (bottom || top)
	{
		const Vec3<int> out = {hit.x + (hit.x < modelSize.x / 2 ? -1 : 1),
		                       hit.y + (hit.y < modelSize.y / 2 ? -1 : 1), hit.z};
		if (solid(out))
		{
			side = bottom ? D::Bottom : D::Top;
		}
	}
	return side;
}

void Vehicle::fireWeaponsManual(GameState &state) { attackTarget(state, manualFirePosition); }

bool Vehicle::attackTarget(GameState &state, sp<TileObjectVehicle> enemyTile, sp<VEquipment> only)
{
	auto target = enemyTile->getVoxelCentrePosition();
	auto targetVelocity = enemyTile->getVehicle()->velocity;
	bool checkLOF = true;
	auto eq = getFirstFiringWeapon(state, target, checkLOF, targetVelocity, enemyTile, false, only);

	if (eq)
	{
		// Cancel cloak
		cloakTicksAccumulated = 0;

		auto enemyVehicle = enemyTile->getVehicle();
		VehicleAI::recordShot(state, *enemyVehicle, *this);

		// Fire
		eq->fire(state, target, {&state, enemyVehicle});
		return true;
	}

	return false;
}

bool Vehicle::attackBuilding(GameState &state, StateRef<Building> building, sp<VEquipment> weapon)
{
	if (!building)
	{
		return false;
	}
	Vec3<int> part;
	if (!VehicleAI::buildingAimPoint(state, *building, part))
	{
		VehicleAI::noBuildingPartLeft(state, *this);
		return false;
	}
	Vec3<float> target = Vec3<float>{part} + Vec3<float>{0.5f, 0.5f, 0.5f};
	auto initialTarget = target;
	auto eq = getFirstFiringWeapon(state, target, true, {0.0f, 0.0f, 0.0f}, nullptr, false, weapon,
	                               building);
	if (!eq)
	{
		return false;
	}
	cloakTicksAccumulated = 0;
	eq->fire(state, target, initialTarget, nullptr, true);
	return true;
}

bool Vehicle::attackTarget(GameState &state, Vec3<float> target)
{
	auto initialTarget = target;
	auto eq = getFirstFiringWeapon(state, target);

	if (eq)
	{
		// Cancel cloak
		cloakTicksAccumulated = 0;

		// Fire
		eq->fire(state, target, initialTarget, nullptr, true);
		return true;
	}

	return false;
}

bool Vehicle::inFiringArc(const VEquipmentType &weapon, Vec3<float> target) const
{
	if (weapon.firing_arc_1 >= 8 && weapon.firing_arc_2 >= 8)
	{
		return true;
	}
	Vec2<int> arc = {weapon.firing_arc_1, weapon.firing_arc_2};
	auto facing = type->directionToVector(direction);
	auto vecToTarget = target - position;
	if (vecToTarget.x == 0.0f && vecToTarget.y == 0.0f)
	{
		return true;
	}
	float angleXY = glm::angle(glm::normalize(Vec2<float>{facing.x, facing.y}),
	                           glm::normalize(Vec2<float>{vecToTarget.x, vecToTarget.y}));
	float vecToTargetXY = sqrtf(vecToTarget.x * vecToTarget.x + vecToTarget.y * vecToTarget.y);
	float angleZ = glm::angle(
	    Vec2<float>{1.0f, banking == VehicleType::Banking::Ascending
	                          ? 0.5f
	                          : (banking == VehicleType::Banking::Descending ? -0.5f : 0.0f)},
	    glm::normalize(Vec2<float>{vecToTargetXY, vecToTarget.z}));
	return angleXY <= (float)arc.x * (float)M_PI / 8.0f &&
	       angleZ <= (float)arc.y * (float)M_PI / 8.0f;
}

sp<VEquipment> Vehicle::getFirstFiringWeapon(GameState &state, Vec3<float> &target, bool checkLOF,
                                             Vec3<float> targetVelocity,
                                             sp<TileObjectVehicle> enemyTile, bool pd,
                                             sp<VEquipment> only, StateRef<Building> targetBuilding)
{
	static const std::set<TileObject::Type> sceneryVehicleSet = {TileObject::Type::Scenery,
	                                                             TileObject::Type::Vehicle};

	sp<VEquipment> firingWeapon;

	auto firePosition = getMuzzleLocation();
	auto distanceVoxels = this->tileObject->getDistanceTo(target);
	// The original's range test takes the longest axis in fine units (doc/city-rules-spec.md 8)
	const auto offsetVoxels = (target - this->tileObject->getCenter()) * VELOCITY_SCALE_CITY;
	const float rangeVoxels =
	    std::max({std::abs(offsetVoxels.x), std::abs(offsetVoxels.y), std::abs(offsetVoxels.z)});

	for (auto &eq : this->equipment)
	{
		// Not a weapon
		if (eq->type->type != EquipmentSlotType::VehicleWeapon)
		{
			continue;
		}
		if (only && eq != only)
		{
			continue;
		}
		// Not a PD weapon (if need to be)
		if (pd && !eq->type->point_defence)
		{
			continue;
		}
		// Out of ammo or on cooldown
		if (eq->canFire() == false)
		{
			continue;
		}
		// Out of range
		if (rangeVoxels > eq->getRange())
		{
			continue;
		}
		// Check firing arc; the aliens fire in every direction, everyone else's weapons (guided
		// ones too) only inside their arcs (spec 7)
		if (owner != state.getAliens() && !inFiringArc(*eq->type, target))
		{
			continue;
		}
		firingWeapon = eq;
		break;
	}

	if (!firingWeapon)
	{
		return nullptr;
	}

	int attepmpt = 1;
	auto originalTarget = target;
	if (!checkLOF)
	{
		attepmpt = 2;
	}
	else if (targetVelocity.x != 0.0f || targetVelocity.y != 0.0f || targetVelocity.z != 0.0f)
	{
		attepmpt = 0;
		// Lead the target
		auto projectileVelocity = glm::length(Projectile::cityVelocity(
		    (target - firePosition) * VELOCITY_SCALE_CITY, firingWeapon->type->speed));
		float timeToImpact = distanceVoxels * (float)TICK_SCALE / projectileVelocity;
		target +=
		    Collision::getLeadingOffset(target - firePosition, projectileVelocity * timeToImpact,
		                                targetVelocity * timeToImpact);
	}
	// Check if have sight to target
	// Two attempts, at second attempt try to fire at target itself
	bool hitSomethingBad = false;
	for (int i = attepmpt; i < 2; i++)
	{
		hitSomethingBad = false;
		// Checking los as otherwise we're colliding with ground when firing at bogus voxelmaps like
		// bikes
		auto hitObject = tileObject->map.findCollision(firePosition, target, sceneryVehicleSet,
		                                               tileObject, true);
		if (hitObject)
		{
			if (hitObject.obj->getType() == TileObject::Type::Vehicle)
			{
				auto vehicle = std::static_pointer_cast<TileObjectVehicle>(hitObject.obj);
				if (owner->isRelatedTo(vehicle->getVehicle()->owner) !=
				        Organisation::Relation::Hostile &&
				    vehicle != enemyTile)
				{
					hitSomethingBad = true;
				}
			}
			else if (hitObject.obj->getType() == TileObject::Type::Scenery)
			{
				// Firing at a building, its own parts are fair game
				auto scenery =
				    std::static_pointer_cast<TileObjectScenery>(hitObject.obj)->getOwner();
				hitSomethingBad =
				    !targetBuilding || !scenery || scenery->building != targetBuilding;
			}
		}
		if (hitSomethingBad)
		{
			// Can't fire at where it will be so at least fire at where it's now
			target = originalTarget;
		}
		else
		{
			break;
		}
	}
	if (hitSomethingBad)
	{
		return nullptr;
	}

	return firingWeapon;
}

float Vehicle::getFiringRange() const
{
	float range = 0;
	for (auto &equipment : this->equipment)
	{
		if (equipment->type->type != EquipmentSlotType::VehicleWeapon)
			continue;

		if (range < equipment->getRange())
		{
			range = equipment->getRange();
		}
	}
	return range;
}

void Vehicle::setPosition(const Vec3<float> &pos)
{
	this->position = pos;
	if (!this->tileObject)
	{
		LogError("setPosition called on vehicle with no tile object");
	}
	else
	{
		this->tileObject->setPosition(pos);
	}
	if (this->shadowObject)
	{
		this->shadowObject->setPosition(pos);
	}
	if (this->smokeDoodad)
	{
		this->smokeDoodad->setPosition(pos + SMOKE_DOODAD_SHIFT);
	}
}

void Vehicle::setManualFirePosition(const Vec3<float> &pos)
{
	manualFirePosition = pos;
	manualFire = true;
}

bool Vehicle::launches(const VehicleMission &mission) const
{
	switch (mission.type)
	{
		case VehicleMission::MissionType::GotoBuilding:
			return mission.targetBuilding != currentBuilding;
		case VehicleMission::MissionType::GotoLocation:
		case VehicleMission::MissionType::FollowVehicle:
		case VehicleMission::MissionType::RecoverVehicle:
		case VehicleMission::MissionType::AttackVehicle:
		case VehicleMission::MissionType::AttackBuilding:
		case VehicleMission::MissionType::Patrol:
		case VehicleMission::MissionType::GotoPortal:
		case VehicleMission::MissionType::InfiltrateSubvert:
		case VehicleMission::MissionType::InvestigateBuilding:
			return true;
		default:
			return false;
	}
}

typename decltype(Vehicle::missions)::iterator
Vehicle::addMission(GameState &state, VehicleMission mission, bool toBack)
{
	if (!hasEngine())
	{
		if (owner == state.getPlayer())
		{
			fw().pushEvent(
			    new GameVehicleEvent(GameEventType::VehicleNoEngine, {&state, shared_from_this()}));
		}
		return missions.end();
	}
	bool canPlaceInFront = false;
	switch (mission.type)
	{
		// - Can place in front
		// - Can place on crashed vehicles
		// - Can place on carrying vehicles
		case VehicleMission::MissionType::Snooze:
		case VehicleMission::MissionType::RestartNextMission:
			canPlaceInFront = true;
			break;
		// - Cannot place in front
		// - Can place on crashed vehicles
		// - Can place on carrying vehicles
		case VehicleMission::MissionType::Crash:
		case VehicleMission::MissionType::SelfDestruct:
			break;
		// - Cannot place in front
		// - Cannot place on crashed vehicles
		// - Can place on carrying vehicles
		case VehicleMission::MissionType::GotoLocation:
		case VehicleMission::MissionType::Land:
		{
			bool executingCrashMission =
			    !missions.empty() && missions.front().type == VehicleMission::MissionType::Crash;
			if ((crashed && !executingCrashMission) || sliding || falling)
			{
				return missions.end();
			}
			break;
		}
		// - Cannot place in front
		// - Cannot place on crashed vehicles
		// - Cannot place on carrying vehicles
		case VehicleMission::MissionType::GotoBuilding:
		case VehicleMission::MissionType::InvestigateBuilding:
		case VehicleMission::MissionType::FollowVehicle:
		case VehicleMission::MissionType::RecoverVehicle:
		case VehicleMission::MissionType::AttackVehicle:
		case VehicleMission::MissionType::AttackBuilding:
		case VehicleMission::MissionType::TakeOff:
		case VehicleMission::MissionType::Patrol:
		case VehicleMission::MissionType::GotoPortal:
		case VehicleMission::MissionType::InfiltrateSubvert:
		case VehicleMission::MissionType::OfferService:
		case VehicleMission::MissionType::Teleport:
		case VehicleMission::MissionType::DepartToSpace:
		case VehicleMission::MissionType::ArriveFromDimensionGate:
			if (crashed || sliding || falling || carriedVehicle)
			{
				return missions.end();
			}
			break;
	}
	// A craft inside a dimension gate has no place on the map: new orders wait until it comes out
	if (!toBack && !canPlaceInFront && !missions.empty() &&
	    (missions.front().type == VehicleMission::MissionType::Land ||
	     missions.front().type == VehicleMission::MissionType::TakeOff ||
	     missions.front().type == VehicleMission::MissionType::ArriveFromDimensionGate))
	{
		return missions.emplace(++missions.begin(), mission);
	}
	else if (!toBack || missions.empty())
	{
		missions.emplace_front(mission);
		missions.front().start(state, *this);
		return missions.begin();
	}
	else
	{
		missions.emplace_back(mission);
		return --missions.end();
	}
}

bool Vehicle::setMission(GameState &state, VehicleMission mission)
{
	// A new order is planned afresh
	keepDistancePath.clear();
	stepsSinceReplan = 0;
	if (!hasEngine())
	{
		if (owner == state.getPlayer())
		{
			fw().pushEvent(
			    new GameVehicleEvent(GameEventType::VehicleNoEngine, {&state, shared_from_this()}));
		}
		return false;
	}
	// The original refuses to launch an X-COM craft with one step of fuel or less
	// (doc/game-sequence-spec.md 6)
	if (owner == state.getPlayer() && currentBuilding && launches(mission))
	{
		auto engine = getEngine();
		if (engine && engine->type->max_ammo > 0 && engine->ammo <= getFuelStep())
		{
			fw().pushEvent(
			    new GameVehicleEvent(GameEventType::VehicleLowFuel, {&state, shared_from_this()}));
			return false;
		}
	}

	bool forceClear = false;
	switch (mission.type)
	{
		case VehicleMission::MissionType::Crash:
			forceClear = true;
			break;
		case VehicleMission::MissionType::Snooze:
		case VehicleMission::MissionType::SelfDestruct:
			break;
		case VehicleMission::MissionType::GotoLocation:
		case VehicleMission::MissionType::GotoBuilding:
		case VehicleMission::MissionType::InvestigateBuilding:
		case VehicleMission::MissionType::FollowVehicle:
		case VehicleMission::MissionType::RecoverVehicle:
		case VehicleMission::MissionType::AttackVehicle:
		case VehicleMission::MissionType::AttackBuilding:
		case VehicleMission::MissionType::RestartNextMission:
		case VehicleMission::MissionType::TakeOff:
		case VehicleMission::MissionType::Land:
		case VehicleMission::MissionType::Patrol:
		case VehicleMission::MissionType::GotoPortal:
		case VehicleMission::MissionType::InfiltrateSubvert:
		case VehicleMission::MissionType::OfferService:
		case VehicleMission::MissionType::Teleport:
		case VehicleMission::MissionType::DepartToSpace:
		case VehicleMission::MissionType::ArriveFromDimensionGate:
			if (crashed || sliding || falling || carriedVehicle)
			{
				return false;
			}
			break;
	}
	clearMissions(state, forceClear);
	auto it = this->addMission(state, mission, true);
	if (it != missions.begin() && missions.size() > 0)
	{
		// A mission couldn't be cleared and the new mission was inserted behind it
		// need to manually start the mission at the front
		missions.front().start(state, *this);
	}
	return true;
}

bool Vehicle::clearMissions(GameState &state, bool forced)
{
	for (auto it = missions.begin(); it != missions.end();)
	{
		if (((*it).type == VehicleMission::MissionType::Land ||
		     (*it).type == VehicleMission::MissionType::TakeOff ||
		     (*it).type == VehicleMission::MissionType::ArriveFromDimensionGate) &&
		    !forced)
		{
			it++;
		}
		else
		{
			// if we're removing an InvestigateBuilding mission
			// decrease the investigate count so the other investigating vehicles won't dangle
			if ((*it).type == VehicleMission::MissionType::InvestigateBuilding)
			{
				if (!(*it).isFinished(state, *this))
				{
					(*it).targetBuilding->decreasePendingInvestigatorCount(state);
				}
			}
			it = missions.erase(it);
		}
	}
	return missions.empty();
}

bool Vehicle::popFinishedMissions(GameState &state)
{
	bool popped = false;
	while (missions.size() > 0 && missions.front().isFinished(state, *this))
	{
		if (isDead())
		{
			return false;
		}
		LogInfo("Vehicle {0} mission \"{1}\" finished", name, missions.front().getName());
		// An attack order whose target is gone is not simply dropped (doc/vehicle-ai-spec.md
		// section 12)
		const bool attackOrderEnded =
		    missions.front().type == VehicleMission::MissionType::AttackVehicle &&
		    !missions.front().aiChase;
		const Vec3<int> attackGoal = missions.front().targetLocation;
		missions.pop_front();
		popped = true;
		if (!missions.empty())
		{
			LogInfo("Vehicle {0} mission \"{1}\" starting", name, missions.front().getName());
			missions.front().start(state, *this);
			continue;
		}
		else if (attackOrderEnded)
		{
			VehicleAI::attackOrderEnded(state, *this, attackGoal);
			if (!missions.empty())
			{
				continue;
			}
			break;
		}
		else
		{
			LogInfo("No next vehicle mission, going idle");
			break;
		}
	}
	return popped;
}

bool Vehicle::getNewGoal(GameState &state, int &turboTiles)
{
	bool popped = false;
	bool acquired = false;
	// Pop finished missions if present
	popped = popFinishedMissions(state);
	// The original's keeping distance overrides the mission's next step while a threat is near
	if (VehicleAI::nextStep(state, *this, goalPosition))
	{
		return true;
	}
	int debug_deadlock_preventor = 1000;
	do
	{
		debug_deadlock_preventor--;
		// Try to get new destination
		if (!missions.empty())
		{
			acquired = missions.front().getNextDestination(state, *this, goalPosition, goalFacing,
			                                               turboTiles);
		}
		// Pop finished missions if present
		popped = popFinishedMissions(state);
	} while (popped && !acquired && debug_deadlock_preventor > 0);
	if (debug_deadlock_preventor <= 0)
	{
		LogWarning("Vehicle {0} at {1}", name, position);
		for (auto &m : missions)
		{
			LogWarning("Mission {0}", m.getName());
		}
		LogError(
		    "Vehicle {0} deadlocked, please send log to developers. Vehicle will self-destruct "
		    "now...",
		    name);
		die(state);
		return false;
	}
	return acquired;
}

float Vehicle::getSpeed() const
{
	auto et = getEquipmentTypes();
	return this->type->getSpeed(et.begin(), et.end());
}
float Vehicle::getMoveSpeed() const { return std::max(1.0f, static_cast<float>(currentSpeed)); }

void Vehicle::updateSpeed(unsigned int ticks)
{
	const int top = static_cast<int>(getSpeed());
	int target = (wantedSpeed <= 0 || top <= 0) ? top : std::clamp(wantedSpeed, 1, top);
	if (trafficSpeedCap >= 0)
	{
		target = std::min(target, trafficSpeedCap);
	}
	// One step every 2 original ticks, by the acceleration, never past the target
	static const unsigned STEP_TICKS = 2 * TICKS_MULTIPLIER;
	if (ticks > TICKS_PER_SECOND)
	{
		currentSpeed = target;
		speedTicks = 0;
		return;
	}
	const int step = std::max(1, getAcceleration());
	speedTicks += ticks;
	while (speedTicks >= STEP_TICKS)
	{
		speedTicks -= STEP_TICKS;
		currentSpeed = currentSpeed < target ? std::min(target, currentSpeed + step)
		                                     : std::max(target, currentSpeed - step);
	}
}

void Vehicle::updateTraffic(bool turbo)
{
	// The original's road traffic (UFO2P 0x33CF0 with 0x32000 and 0x32190;
	// doc/city-rules-spec.md 15)
	trafficSpeedCap = -1;
	trafficStopAtEdge = false;
	RoadTrafficPlace me;
	if (turbo || !getRoadTrafficPlace(*this, me))
	{
		return;
	}
	auto &map = *city->map;
	// A road vehicle ahead in the same tile, leaving it the same way: stop
	for (auto &other : roadVehiclesIn(*tileObject->getOwningTile(), *this))
	{
		RoadTrafficPlace there;
		if (!getRoadTrafficPlace(*other, there) || there.exit != me.exit)
		{
			continue;
		}
		// On a tie the later one is ahead, as the original's record order
		if (there.progress > me.progress || (there.progress == me.progress && other.get() > this))
		{
			trafficSpeedCap = 0;
			return;
		}
	}
	// Road vehicles in the next tile, leaving it the way this one will: no faster than they go
	if (!map.tileIsValid(me.next))
	{
		return;
	}
	const auto scenery = tileObject->getOwningTile()->presentScenery;
	const bool junction =
	    scenery && scenery->type->road_type == SceneryTileType::RoadType::Junction;
	for (auto &other : roadVehiclesIn(*map.getTile(me.next), *this))
	{
		RoadTrafficPlace there;
		if (!getRoadTrafficPlace(*other, there) || there.exit != me.nextExit)
		{
			continue;
		}
		int allowed = other->currentSpeed;
		if (other->wantedSpeed > 0)
		{
			allowed = std::min(allowed, other->wantedSpeed);
		}
		if (other->trafficSpeedCap >= 0)
		{
			allowed = std::min(allowed, other->trafficSpeedCap);
		}
		trafficSpeedCap = trafficSpeedCap < 0 ? allowed : std::min(trafficSpeedCap, allowed);
		// Creep up behind a stopped vehicle more than 18/32 of a tile ahead on a straight road
		if (trafficSpeedCap == 0 && !junction && there.straight &&
		    (there.progress > 18.0f / 32.0f ||
		     (me.straight && there.progress + 1.0f - me.progress > 18.0f / 32.0f)))
		{
			trafficSpeedCap = 2;
		}
		if (trafficSpeedCap == 0)
		{
			trafficStopAtEdge = true;
			return;
		}
	}
}

float Vehicle::getAngularSpeed() const
{
	// FIXME: Proper turning speed
	// This value was hand-made to look proper on annihilators
	constexpr float TURNING_MULT = (float)M_PI / (float)TICK_SCALE / VELOCITY_SCALE_CITY_X / 1.5f;
	return getSpeed() * TURNING_MULT;
}

int Vehicle::getMaxConstitution() const
{
	auto et = getEquipmentTypes();
	return this->type->getMaxConstitution(et.begin(), et.end());
}

int Vehicle::getConstitution() const { return this->getHealth() + this->getShield(); }

int Vehicle::getMaxHealth() const
{
	auto et = getEquipmentTypes();
	return this->type->getMaxHealth(et.begin(), et.end());
}

int Vehicle::getHealth() const { return this->health; }

int Vehicle::getMaxShield() const
{
	auto et = getEquipmentTypes();
	return this->type->getMaxShield(et.begin(), et.end());
}

int Vehicle::getShieldRechargeRate() const
{
	int shieldRecharge = 0;

	for (auto &e : this->equipment)
	{
		if (e->type->type != EquipmentSlotType::VehicleGeneral)
			continue;
		shieldRecharge += e->type->shielding > 0 ? 1 : 0;
	}

	return shieldRecharge;
}

bool Vehicle::isCloaked() const
{
	// FIXME: Ensure vehicle cloak implemented correctly
	return cloakTicksAccumulated >= CLOAK_TICKS_REQUIRED_VEHICLE;
}

bool Vehicle::hasCloak() const
{
	for (auto &e : this->equipment)
	{
		if (e->type->type != EquipmentSlotType::VehicleGeneral)
			continue;
		if (e->type->cloaking)
		{
			return true;
		}
	}

	return false;
}

bool Vehicle::canTeleport() const
{
	return teleportTicksAccumulated >= TELEPORT_TICKS_REQUIRED_VEHICLE;
}

bool Vehicle::hasTeleporter() const
{
	// Ground can't use teleporter
	if (type->isGround())
	{
		return false;
	}
	for (auto &e : this->equipment)
	{
		if (e->type->type != EquipmentSlotType::VehicleGeneral)
			continue;
		if (e->type->teleporting)
		{
			return true;
		}
	}

	return false;
}

bool Vehicle::hasDimensionShifter() const
{
	if (type->canEnterDimensionGate)
	{
		return true;
	}
	for (auto &e : this->equipment)
	{
		if (e->type->type != EquipmentSlotType::VehicleGeneral)
			continue;
		if (e->type->dimensionShifting)
		{
			return true;
		}
	}
	return false;
}

bool Vehicle::canDamageBuilding(StateRef<Building> target) const
{
	const int averageConstitution = target->getAverageConstitution();

	for (auto &eq : equipment)
	{
		if (eq->type->type == EquipmentSlotType::VehicleWeapon &&
		    (!eq->type->max_ammo || eq->ammo) && eq->type->damage * 1.5 > averageConstitution)
		{
			return true;
		}
	}
	return false;
}

bool Vehicle::isIdle() const { return this->goalWaypoints.empty(); }

std::list<sp<VEquipmentType>> Vehicle::getEquipmentTypes() const
{
	std::list<sp<VEquipmentType>> et;
	for (auto &eq : equipment)
	{
		et.push_back(eq->type);
	}
	return et;
}

int Vehicle::getShield() const { return this->shield; }

int Vehicle::getArmor() const
{
	auto et = getEquipmentTypes();
	return this->type->getArmor(et.begin(), et.end());
}

int Vehicle::getAccuracy() const
{
	auto et = getEquipmentTypes();
	return this->type->getAccuracy(et.begin(), et.end());
}

// FIXME: Check int/float speed conversions
int Vehicle::getTopSpeed() const
{
	auto et = getEquipmentTypes();
	return this->type->getTopSpeed(et.begin(), et.end());
}

int Vehicle::getAcceleration() const
{
	auto et = getEquipmentTypes();
	return this->type->getAcceleration(et.begin(), et.end());
}

int Vehicle::getWeight() const
{
	auto et = getEquipmentTypes();
	return this->type->getWeight(et.begin(), et.end());
}

int Vehicle::getMaxFuel() const
{
	auto et = getEquipmentTypes();
	return this->type->getMaxFuel(et.begin(), et.end()) * FUEL_POINTS_PER_UNIT;
}

int Vehicle::getFuelStep() const { return getWeight() / FUEL_WEIGHT_DIVISOR; }

int Vehicle::getFuel() const
{
	int fuel = 0;
	for (auto eq : equipment)
	{
		if (eq->type->type == EquipmentSlotType::VehicleEngine)
		{
			fuel += eq->ammo;
		}
	}
	return fuel;
}

int Vehicle::getMaxPassengers() const
{
	auto et = getEquipmentTypes();
	return this->type->getMaxPassengers(et.begin(), et.end());
}

int Vehicle::getPassengers() const { return (int)currentAgents.size(); }

int Vehicle::getMaxCargo() const
{
	auto et = getEquipmentTypes();
	return this->type->getMaxCargo(et.begin(), et.end());
}

int Vehicle::getCargo() const
{
	int cargoAmount = 0;
	for (auto &c : cargo)
	{
		if (c.type == Cargo::Type::Bio)
		{
			continue;
		}
		cargoAmount += c.count * c.space / c.divisor;
	}
	return cargoAmount;
}

int Vehicle::getMaxBio() const
{
	auto et = getEquipmentTypes();
	return this->type->getMaxBio(et.begin(), et.end());
}

int Vehicle::getBio() const
{
	int cargoAmount = 0;
	for (auto &c : cargo)
	{
		if (c.type != Cargo::Type::Bio)
		{
			continue;
		}
		cargoAmount += c.count * c.space;
	}
	return cargoAmount;
}

bool Vehicle::canAddEquipment(Vec2<int> pos, StateRef<VEquipmentType> type) const
{
	Vec2<int> slotOrigin;
	bool slotFound = false;
	// Check the slot this occupies hasn't already got something there
	for (auto &slot : this->type->equipment_layout_slots)
	{
		if (slot.bounds.within(pos))
		{
			slotOrigin = slot.bounds.p0;
			slotFound = true;
			// Engine and weapon slots are whole: an item of the slot's type that is no larger
			// fits wherever it is dropped on the slot and goes to its origin, as in the original
			// (doc/bases-spec.md, "Vehicle equipment")
			if (slot.type == EquipmentSlotType::VehicleEngine ||
			    slot.type == EquipmentSlotType::VehicleWeapon)
			{
				if (slot.type != type->type || type->equipscreen_size.x > slot.bounds.size().x ||
				    type->equipscreen_size.y > slot.bounds.size().y)
				{
					return false;
				}
				for (auto &otherEquipment : this->equipment)
				{
					if (otherEquipment->equippedPosition == slotOrigin)
					{
						return false;
					}
				}
				return true;
			}
			break;
		}
	}
	// If this was not within a slot fail
	if (!slotFound)
	{
		return false;
	}
	// Check that the equipment doesn't overlap with any other and doesn't
	// go outside a slot of the correct type
	Rect<int> bounds{pos, pos + type->equipscreen_size};
	for (auto &otherEquipment : this->equipment)
	{
		// Something is already in that slot, fail
		if (otherEquipment->equippedPosition == slotOrigin)
		{
			return false;
		}
		Rect<int> otherBounds{otherEquipment->equippedPosition,
		                      otherEquipment->equippedPosition +
		                          otherEquipment->type->equipscreen_size};
		if (otherBounds.intersects(bounds))
		{
			return false;
		}
	}

	// Check that this doesn't go outside a slot of the correct type
	for (int y = 0; y < type->equipscreen_size.y; y++)
	{
		for (int x = 0; x < type->equipscreen_size.x; x++)
		{
			Vec2<int> slotPos = {x, y};
			slotPos += pos;
			bool validSlot = false;
			for (auto &slot : this->type->equipment_layout_slots)
			{
				if (slot.bounds.within(slotPos) && slot.type == type->type)
				{
					validSlot = true;
					break;
				}
			}
			if (!validSlot)
			{
				return false;
			}
		}
	}
	return true;
}

sp<VEquipment> Vehicle::addEquipment(GameState &state, Vec2<int> pos,
                                     StateRef<VEquipmentType> equipmentType)
{
	// We can't check this here, as some of the non-buyable vehicles have insane initial equipment
	// layouts
	// if (!this->canAddEquipment(pos, type))
	//{
	//	LogError("Trying to add \"{0}\" at {{{1},{2}}} on vehicle \"{3}\" failed", type.id, pos.x,
	//	         pos.y, this->name);
	//}
	Vec2<int> slotOrigin;
	bool slotFound = false;
	// Check the slot this occupies hasn't already got something there
	for (auto &slot : this->type->equipment_layout_slots)
	{
		if (slot.bounds.within(pos))
		{
			slotOrigin = slot.bounds.p0;
			slotFound = true;
			break;
		}
	}
	// If this was not within a slow fail
	if (!slotFound)
	{
		LogError("Equipping \"{0}\" on \"{1}\" at {2} failed: No valid slot", equipmentType->name,
		         this->name, pos);
		return nullptr;
	}

	switch (equipmentType->type)
	{
		case EquipmentSlotType::VehicleEngine:
		{
			auto thisRef = StateRef<Vehicle>(&state, shared_from_this());
			auto engine = mksp<VEquipment>();
			engine->type = equipmentType;
			this->equipment.emplace_back(engine);
			engine->owner = thisRef;
			engine->equippedPosition = slotOrigin;
			LogInfo("Equipped \"{0}\" with engine \"{1}\"", this->name, equipmentType->name);
			return engine;
		}
		case EquipmentSlotType::VehicleWeapon:
		{
			auto thisRef = StateRef<Vehicle>(&state, shared_from_this());
			auto weapon = mksp<VEquipment>();
			weapon->type = equipmentType;
			weapon->owner = thisRef;
			this->equipment.emplace_back(weapon);
			weapon->equippedPosition = slotOrigin;
			LogInfo("Equipped \"{0}\" with weapon \"{1}\"", this->name, equipmentType->name);
			return weapon;
		}
		case EquipmentSlotType::VehicleGeneral:
		{
			auto equipment = mksp<VEquipment>();
			equipment->type = equipmentType;
			LogInfo("Equipped \"{0}\" with general equipment \"{1}\"", this->name,
			        equipmentType->name);
			equipment->equippedPosition = slotOrigin;
			this->equipment.emplace_back(equipment);
			return equipment;
		}
		default:
			LogError("Equipment \"{0}\" for \"{1}\" at pos ({2},{3}} has invalid type",
			         equipmentType->name, this->name, pos.x, pos.y);
			return nullptr;
	}
}

sp<VEquipment> Vehicle::addEquipment(GameState &state, StateRef<VEquipmentType> equipmentType)
{
	Vec2<int> pos;
	bool slotFound = false;
	for (auto &slot : type->equipment_layout_slots)
	{
		if (canAddEquipment(slot.bounds.p0, equipmentType))
		{
			pos = slot.bounds.p0;
			slotFound = true;
			break;
		}
	}
	if (!slotFound)
	{
		return nullptr;
	}

	return addEquipment(state, pos, equipmentType);
}

void Vehicle::removeEquipment(sp<VEquipment> object)
{
	this->equipment.remove(object);
	// TODO: Any other variable values here?
	// Clamp shield
	if (this->shield > this->getMaxShield())
	{
		this->shield = this->getMaxShield();
	}
}

void Vehicle::setAIProfile(GameState &state, int profile)
{
	if (profile < 0 || profile >= static_cast<int>(state.vehicle_ai_profiles.size()))
	{
		LogError("Vehicle {0}: no AI profile {1}", name, profile);
		return;
	}
	aiProfile = profile;
	retreatThreshold = state.vehicle_ai_profiles[profile].retreatPercent * type->health / 100;
	switch (profile)
	{
		case VehicleAIProfile::EVASIVE:
			attackMode = AttackMode::Evasive;
			break;
		case VehicleAIProfile::DEFENSIVE:
			attackMode = AttackMode::Defensive;
			break;
		case VehicleAIProfile::STANDARD:
			attackMode = AttackMode::Standard;
			break;
		case VehicleAIProfile::AGGRESSIVE:
			attackMode = AttackMode::Aggressive;
			break;
		default:
			break;
	}
}

void Vehicle::setAttackMode(GameState &state, AttackMode mode)
{
	switch (mode)
	{
		case AttackMode::Evasive:
			setAIProfile(state, VehicleAIProfile::EVASIVE);
			break;
		case AttackMode::Defensive:
			setAIProfile(state, VehicleAIProfile::DEFENSIVE);
			break;
		case AttackMode::Standard:
			setAIProfile(state, VehicleAIProfile::STANDARD);
			break;
		case AttackMode::Aggressive:
			setAIProfile(state, VehicleAIProfile::AGGRESSIVE);
			break;
	}
}

const VehicleAIProfile &Vehicle::getAIProfile(const GameState &state) const
{
	if (aiProfile < 0 || aiProfile >= static_cast<int>(state.vehicle_ai_profiles.size()))
	{
		// No profile: does nothing on its own
		static const VehicleAIProfile none;
		return none;
	}
	return state.vehicle_ai_profiles[aiProfile];
}

Vec3<int> Vehicle::getPreferredPosition(Vec3<int> position) const
{
	if (!type->isGround())
	{
		position.z = (int)altitude;
	}
	return position;
}

Vec3<int> Vehicle::getPreferredPosition(int x, int y, int z) const
{
	return {x, y, type->isGround() ? z : (int)altitude};
}

void Vehicle::equipDefaultEquipment(GameState &state)
{
	equipment.clear();
	loot.clear();
	LogInfo("Equipping \"{0}\" with default equipment", this->type->name);
	auto alien = owner == state.getAliens();
	for (auto &pair : this->type->initial_equipment_list)
	{
		auto &pos = pair.first;
		auto &etype = pair.second;

		if (alien && state.totalScore.craftShotDownUFO < etype->scoreRequirement)
		{
			continue;
		}
		loot.push_back(etype);
		auto eq = this->addEquipment(state, pos, etype);
		eq->ammo = eq->getMaxAmmo();
	}
	shield = getMaxShield();
	health = getMaxHealth();
}

void Vehicle::nextFrame(int ticks)
{
	animationDelay += ticks;
	if (animationDelay > 10)
	{
		animationDelay = 0;
		animationFrame++;
		if (animationFrame == type->animation_sprites.end())
		{
			animationFrame = type->animation_sprites.begin();
		}
	}
}

bool Vehicle::moduleInUse(sp<VEquipment> &e)
{
	if (e->type->passengers &&
	    this->getPassengers() > (this->getMaxPassengers() - e->type->passengers))
	{
		return true;
	}
	if (e->type->cargo_space && this->getCargo() > 0)
	{
		return true;
	}

	return false;
}

template <> sp<Vehicle> StateObject<Vehicle>::get(const GameState &state, const UString &id)
{
	auto it = state.vehicles.find(id);
	if (it == state.vehicles.end())
	{
		LogError("No vehicle matching ID \"{0}\"", id);
		return nullptr;
	}
	return it->second;
}

sp<Equipment> Vehicle::getEquipmentAt(const Vec2<int> &position) const
{
	Vec2<int> slotPosition = {0, 0};
	for (auto &slot : this->type->equipment_layout_slots)
	{
		if (slot.bounds.within(position))
		{
			slotPosition = slot.bounds.p0;
		}
	}
	for (auto &eq : this->equipment)
	{
		Rect<int> eqBounds{eq->equippedPosition, eq->equippedPosition + eq->type->equipscreen_size};
		if (eqBounds.within(slotPosition))
		{
			return eq;
		}
	}
	return nullptr;
}

const std::list<EquipmentLayoutSlot> &Vehicle::getSlots() const
{
	return this->type->equipment_layout_slots;
}

std::list<std::pair<Vec2<int>, sp<Equipment>>> Vehicle::getEquipment() const
{
	std::list<std::pair<Vec2<int>, sp<Equipment>>> equipmentList;

	for (auto &equipmentObject : this->equipment)
	{
		equipmentList.emplace_back(
		    std::make_pair(equipmentObject->equippedPosition, equipmentObject));
	}

	return equipmentList;
}

UString Vehicle::newName(GameState &state, const StateRef<VehicleType> &type,
                         const StateRef<Organisation> &owner)
{
	unsigned number = state.vehicleSerial;
	if (owner == state.getPlayer())
	{
		number = ++type->numCreated;
	}
	state.vehicleSerial++;
	UString base = type->name;
	if (owner == state.getAliens() && type->type == VehicleType::Type::UFO &&
	    type->ufopaedia_entry && !type->ufopaedia_entry->dependency.satisfied())
	{
		base = tr("UFO");
	}
	return format("{0} {1}", base, number);
}

const UString Vehicle::getFormattedVehicleNameForEventMessage(GameState &state) const
{
	if (config().getBool("OpenApoc.NewFeature.ShowNonXCOMVehiclesPrefix") &&
	    owner != state.getPlayer())
		return format("* {0}", name);

	return name;
}

const bool Vehicle::cargoContainsAlienLoot() const
{
	for (const auto &cargoItem : cargo)
	{
		if (cargoItem.type == Cargo::Type::Bio)
		{
			return true;
		}
	}

	return false;
}

bool Vehicle::cargoDeliverableAtCurrentBuilding(const Cargo &c) const
{
	return currentBuilding &&
	       (c.destination == currentBuilding ||
	        (!c.originalOwner && currentBuilding->base && currentBuilding->owner == owner));
}

Cargo::Cargo(GameState &state, StateRef<AEquipmentType> equipment, int count, int price,
             StateRef<Organisation> originalOwner, StateRef<Building> destination)
    : Cargo(state, equipment->bioStorage ? Type::Bio : Type::Agent, equipment.id, count,
            equipment->type == AEquipmentType::Type::Ammo ? equipment->max_ammo : 1,
            equipment->store_space, price, originalOwner, destination)
{
}

Cargo::Cargo(GameState &state, StateRef<VEquipmentType> equipment, int count, int price,
             StateRef<Organisation> originalOwner, StateRef<Building> destination)
    : Cargo(state, Type::VehicleEquipment, equipment.id, count, 1, equipment->store_space, price,
            originalOwner, destination)
{
}

Cargo::Cargo(GameState &state, StateRef<VAmmoType> equipment, int count, int price,
             StateRef<Organisation> originalOwner, StateRef<Building> destination)
    : Cargo(state, Type::VehicleAmmo, equipment.id, count, 1, equipment->store_space, price,
            originalOwner, destination)
{
}

Cargo::Cargo(GameState &state, Type type, UString id, int count, int divisor, int space, int cost,
             StateRef<Organisation> originalOwner, StateRef<Building> destination)
    : type(type), id(id), count(count), divisor(divisor), space(space), cost(cost),
      originalOwner(originalOwner), destination(destination)
{
	suppressEvents = count == 0;
	expirationDate = state.gameTime.getTicks() + TICKS_CARGO_TTL;
}

bool Cargo::checkExpiryDate(GameState &state, StateRef<Building> currentBuilding)
{
	if (expirationDate == 0)
	{
		return false;
	}
	if (expirationDate < state.gameTime.getTicks())
	{
		refund(state, currentBuilding);
		return false;
	}
	if (warned)
	{
		return false;
	}
	if (expirationDate - state.gameTime.getTicks() < TICKS_CARGO_WARNING)
	{
		warned = true;
		return true;
	}
	return false;
}

void Cargo::refund(GameState &state, StateRef<Building> currentBuilding)
{
	if (cost > 0)
	{
		destination->owner->balance += cost * count / divisor;
		if (!originalOwner)
		{
			LogError("Bought cargo from nobody!? WTF?");
			return;
		}
		originalOwner->balance -= cost * count / divisor;
		if (destination->owner == state.getPlayer())
		{
			fw().pushEvent(
			    new GameBaseEvent(GameEventType::CargoExpired, destination->base, originalOwner));
		}
		switch (type)
		{
			case Type::Bio:
				if (state.economy.find(id) != state.economy.end())
				{
					LogError("Economy found for bio item!? {0}", id);
				}
				break;
			case Type::Agent:
			case Type::VehicleAmmo:
			case Type::VehicleEquipment:
				if (state.economy.find(id) != state.economy.end())
				{
					auto &economy = state.economy[id];
					economy.currentStock += count / divisor;
				}
				break;
		}
	}
	else if (currentBuilding && originalOwner == destination->owner)
	{
		destination = currentBuilding;
		if (destination->base && destination->owner == state.getPlayer())
		{
			fw().pushEvent(
			    new GameBaseEvent(GameEventType::CargoExpired, destination->base, originalOwner));
		}
		arrive(state);
	}
	// If no currentBuilding means cargo expired since base destroyed
	else if (currentBuilding)
	{
		if (destination->base && destination->owner == state.getPlayer())
		{
			fw().pushEvent(new GameBaseEvent(GameEventType::CargoExpired, destination->base));
		}
	}
	clear();
}

void Cargo::arrive(GameState &state)
{
	bool cargoArrived;
	bool bioArrived;
	bool recoveryArrived;
	bool transferArrived;
	std::set<StateRef<Organisation>> suppliers;
	arrive(state, cargoArrived, bioArrived, recoveryArrived, transferArrived, suppliers);
}

void Cargo::arrive(GameState &state, bool &cargoArrived, bool &bioArrived, bool &recoveryArrived,
                   bool &transferArrived, std::set<StateRef<Organisation>> &suppliers)
{
	if (destination->base)
	{
		switch (type)
		{
			case Type::Bio:
				destination->base->inventoryBioEquipment[id] += count;
				break;
			case Type::Agent:
				destination->base->inventoryAgentEquipment[id] += count;
				break;
			case Type::VehicleAmmo:
				destination->base->inventoryVehicleAmmo[id] += count;
				break;
			case Type::VehicleEquipment:
				destination->base->inventoryVehicleEquipment[id] += count;
				break;
		}
		// Transfer
		if (originalOwner == state.getPlayer())
		{
			if (type == Type::Bio)
			{
				bioArrived = true;
			}
			else
			{
				transferArrived = true;
			}
		}
		// Loot
		else if (!originalOwner)
		{
			recoveryArrived = true;
		}
		// Purchase
		else
		{
			cargoArrived = true;
			suppliers.insert(originalOwner);
		}
	}
	destination.clear();
	count = 0;
}

void Cargo::seize(GameState &state, StateRef<Organisation> org [[maybe_unused]])
{
	switch (type)
	{
		case Type::Bio:
			if (state.economy.find(id) != state.economy.end())
			{
				LogError("Economy found for bio item!? {0}", id);
			}
			break;
		case Type::Agent:
		case Type::VehicleAmmo:
		case Type::VehicleEquipment:
			if (state.economy.find(id) != state.economy.end())
			{
				auto &economy = state.economy[id];
				if (cost == 0)
				{
					cost = economy.currentPrice;
				}
				economy.currentStock += count / divisor;
			}
			break;
	}
	int worth = cost * count / divisor;
	// FIXME: Adjust relationship accordingly to seized cargo's worth
	LogWarning("Adjust relationship accordingly to worth: {0}", worth);
	if (destination->owner == state.getPlayer())
	{
		fw().pushEvent(
		    new GameBaseEvent(GameEventType::CargoSeized, destination->base, originalOwner));
	}
	clear();
}

void Cargo::clear() { count = 0; }

}; // namespace OpenApoc
