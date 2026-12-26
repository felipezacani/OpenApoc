#define _USE_MATH_DEFINES
#include "game/state/shared/projectile.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battleunit.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/tilemap/collision.h"
#include "game/state/tilemap/tilemap.h"
#include "game/state/tilemap/tileobject_battleunit.h"
#include "game/state/tilemap/tileobject_projectile.h"
#include "game/state/tilemap/tileobject_vehicle.h"
#include <glm/glm.hpp>
#include <glm/gtx/vector_angle.hpp>

namespace OpenApoc
{

Projectile::Projectile(Type type, StateRef<Vehicle> firer, StateRef<Vehicle> target,
                       Vec3<float> targetPosition, Vec3<float> position, Vec3<float> velocity,
                       int turnRate, float lifetime, int damage, unsigned int delay,
                       int depletionRate, unsigned int tail_length,
                       std::list<sp<Image>> projectile_sprites, sp<Sample> impactSfx,
                       StateRef<DoodadType> doodadType, sp<VoxelMap> voxelMap, int stunTicks,
                       std::list<StateRef<VEquipmentType>> splitIntoTypes, bool manualFire)
    : type(type), position(position), velocity(velocity), turnRate(turnRate), age(0),
      lifetime(lifetime), damage(damage), delay_ticks_remaining(delay),
      depletionRate(depletionRate), firerVehicle(firer), firerPosition(firer->position),
      trackedVehicle(target), targetPosition(targetPosition), previousPosition(position),
      spritePositions({position}), tail_length(tail_length), projectile_sprites(projectile_sprites),
      sprite_distance(1.0f / TILE_Y_CITY), voxelMapLof(turnRate > 0 ? voxelMap : nullptr),
      voxelMapLos(voxelMap), manualFire(manualFire), impactSfx(impactSfx), doodadType(doodadType),
      velocityScale(VELOCITY_SCALE_CITY), stunTicks(stunTicks), splitIntoTypesCity(splitIntoTypes)
{
	// enough ticks to pass 1 tile diagonally and some more since vehicles can move quite quickly
	ownerInvulnerableTicks =
	    (int)ceilf(1.33f * 1.5f * (float)TICK_SCALE / glm::length(velocity / velocityScale)) + 1;
	if (target)
		trackedObject = target->tileObject;
}
Projectile::Projectile(Type type, StateRef<BattleUnit> firer, StateRef<BattleUnit> target,
                       Vec3<float> targetPosition, Vec3<float> position, Vec3<float> velocity,
                       int turnRate, float lifetime, int damage, unsigned int delay,
                       int depletionRate, unsigned int tail_length,
                       std::list<sp<Image>> projectile_sprites, sp<Sample> impactSfx,
                       StateRef<DoodadType> doodadType, StateRef<DamageType> damageType,
                       sp<VoxelMap> voxelMap, int stunTicks,
                       std::list<StateRef<AEquipmentType>> splitIntoTypes, bool manualFire)
    : type(type), position(position), velocity(velocity), turnRate(turnRate), age(0),
      lifetime(lifetime), damage(damage), delay_ticks_remaining(delay),
      depletionRate(depletionRate), firerUnit(firer),
      firerPosition(firer ? firer->position : position), trackedUnit(target),
      targetPosition(targetPosition), previousPosition(position), spritePositions({position}),
      tail_length(tail_length), projectile_sprites(projectile_sprites),
      sprite_distance(1.0f / TILE_Y_BATTLE), voxelMapLof(turnRate > 0 ? voxelMap : nullptr),
      voxelMapLos(voxelMap), manualFire(manualFire), impactSfx(impactSfx), doodadType(doodadType),
      damageType(damageType), velocityScale(VELOCITY_SCALE_BATTLE), stunTicks(stunTicks),
      splitIntoTypesBattle(splitIntoTypes)
{
	// enough ticks to pass 1 tile diagonally
	ownerInvulnerableTicks =
	    (int)ceilf(1.5f * (float)TICK_SCALE / glm::length(velocity / velocityScale)) + 1;
	if (target)
		trackedObject = target->tileObject;
}

Projectile::Projectile()
    : type(Type::Beam), position(0, 0, 0), velocity(0, 0, 0), previousPosition(0, 0, 0),
      velocityScale(1, 1, 1)
{
}

namespace
{
float longestAxis(const Vec3<float> &v)
{
	return std::max({std::abs(v.x), std::abs(v.y), std::abs(v.z)});
}
} // namespace

Vec3<float> Projectile::cityVelocity(Vec3<float> fineDirection, float speed)
{
	const float longest = longestAxis(fineDirection);
	if (longest <= 0.0f)
	{
		return {0.0f, 0.0f, 0.0f};
	}
	return fineDirection / longest * speed * CITY_PROJECTILE_VELOCITY_MULTIPLIER;
}

float Projectile::cityAge(Vec3<float> velocity, unsigned int ticks)
{
	// One sub-step a fine unit along the longest axis; each costs 2, 3 when diagonal, and 3 more
	// when it also changes height (doc/city-rules-spec.md 8)
	const float a = std::abs(velocity.x);
	const float b = std::abs(velocity.y);
	const float c = std::abs(velocity.z);
	const float high = std::max(a, b);
	const float low = std::min(a, b);
	const float longest = std::max(high, c);
	if (longest <= 0.0f)
	{
		return 0.0f;
	}
	const float subSteps = longest * (float)ticks / (float)TICK_SCALE;
	const float cost =
	    high > c ? 2.0f + low / high + 3.0f * c / high : 2.0f + (3.0f * high + low) / c;
	return subSteps * cost;
}

void Projectile::update(GameState &state, unsigned int ticks)
{
	// Delay the projectile accordingly
	if (delay_ticks_remaining > ticks)
	{
		delay_ticks_remaining -= ticks;
		return;
	}
	else
	{
		ticks -= delay_ticks_remaining;
		delay_ticks_remaining = 0;
		if (ticks == 0)
		{
			return;
		}
	}

	if (ownerInvulnerableTicks > ticks)
	{
		ownerInvulnerableTicks -= ticks;
	}
	else
	{
		ownerInvulnerableTicks = 0;
	}
	this->previousPosition = this->position;

	// Tracking
	if (turnRate > 0)
	{
		if (trackedObject)
		{
			targetPosition = trackedObject->getVoxelCentrePosition();
		}
		else
		{
			// Stop tracking if arrived
			if ((Vec3<int>)position == (Vec3<int>)targetPosition)
			{
				turnRate = 0;
			}
		}
		auto targetVector = targetPosition - position;
		const float longestBefore = longestAxis(velocity);
		auto cross = glm::cross(velocity, targetVector);
		// Cross product is 0 if we are moving straight on target
		if (cross.x != 0.0f || cross.y != 0.0f || cross.z != 0.0f)
		{
			// Homing on a cloaked vehicle, the turn is rate - random(rate x 7 / 4): from turning
			// away by 3/4 of the rate to the full rate (vehicle-ai-spec.md section 7, `0x566B0`)
			int rate = turnRate;
			if (trackedVehicle && trackedVehicle->isCloaked())
			{
				rate -= randBoundsInclusive(state.rng, 0, turnRate * 7 / 4);
			}
			const float turnPerTick = velocityScale == VELOCITY_SCALE_CITY
			                              ? CITY_PROJECTILE_TURN_PER_TICK
			                              : PROJECTILE_TURN_PER_TICK;
			float maxAngleToTurn = (float)ticks * std::abs(rate) * turnPerTick;
			// angle is always > 0, turning direction determined by cross product
			float angleToTarget =
			    rate < 0 ? -maxAngleToTurn
			             : clamp(glm::angle(glm::normalize(velocity), glm::normalize(targetVector)),
			                     0.0f, maxAngleToTurn);
			glm::mat4 rotationMat(1);
			rotationMat = glm::rotate(rotationMat, angleToTarget, cross);
			velocity = glm::vec3(rotationMat * glm::vec4(velocity, 1.0));
			// A city projectile keeps its speed along its longest axis
			if (velocityScale == VELOCITY_SCALE_CITY && longestAxis(velocity) > 0.0f)
			{
				velocity *= longestBefore / longestAxis(velocity);
			}
		}
	}

	// Apply velocity
	auto newPosition = this->position +
	                   ((static_cast<float>(ticks) / TICK_SCALE) * this->velocity) / velocityScale;

	// Increase travelled distance by the original's step costs; a battle level is 20 voxels here
	// and 40 height units in the original (doc/combat-experience-spec.md, projectile range)
	const bool city = velocityScale == VELOCITY_SCALE_CITY;
	this->age +=
	    city ? cityAge(this->velocity, ticks)
	         : cityAge({this->velocity.x, this->velocity.y, this->velocity.z * 2.0f}, ticks);

	// Remove projectile if it's ran out of life or fell off the end of the world
	auto mapSize = this->tileObject->map.size;
	if (newPosition.x < 0 || newPosition.x >= mapSize.x || newPosition.y < 0 ||
	    newPosition.y >= mapSize.y || newPosition.z < 0 || newPosition.z >= mapSize.z ||
	    (city ? this->age > this->lifetime : this->age >= this->lifetime))
	{
		die(state, true, true, true);
		return;
	}

	// Move projectile to new position
	this->position = newPosition;
	this->tileObject->setPosition(newPosition);

	// Spawn projectile sprite points
	while (glm::length(spritePositions.front() - position) > sprite_distance)
	{
		spritePositions.push_front(spritePositions.front() +
		                           glm::normalize(position - spritePositions.front()) *
		                               sprite_distance);
		if (spritePositions.size() > tail_length)
		{
			spritePositions.pop_back();
		}
	}
}

void Projectile::die(GameState &state, bool displayDoodad, bool playSound, bool expired)
{
	auto this_shared = shared_from_this();
	if (firerVehicle)
	{
		state.current_city->handleProjectileHit(state, this_shared, displayDoodad, playSound,
		                                        expired);
	}
	else // firerUnit or stray battle projectile
	{
		state.current_battle->handleProjectileHit(state, this_shared, displayDoodad, playSound,
		                                          expired);
	}
	if (this->tileObject)
	{
		this->tileObject->removeFromMap();
		this->tileObject.reset();
	}
}

Collision Projectile::checkProjectileCollision(TileMap &map)
{
	if (!this->tileObject)
	{
		// It's possible the projectile reached the end of it's lifetime this frame
		// so ignore stuff without a tile
		return {};
	}

	sp<TileObject> ignoredObject;
	StateRef<Organisation> firer;
	if (ownerInvulnerableTicks > 0)
	{
		if (firerVehicle)
		{
			ignoredObject = firerVehicle->tileObject;
		}
		else if (firerUnit)
		{
			ignoredObject = firerUnit->tileObject;
		}
	}
	if (firerVehicle)
	{
		firer = firerVehicle->owner;
	}
	else if (firerUnit)
	{
		firer = firerUnit->owner;
	}
#ifdef DEBUG_ALLOW_PROJECTILE_ON_PROJECTILE_FRIENDLY_FIRE
	// Missiles should not shoot down non-missiles even when friendly firing
	// otherwise they kill themselves immediately
	if (type == Type::Beam)
	{
		firer = nullptr;
	}
#endif // DEBUG_ALLOW_PROJECTILE_ON_PROJECTILE_FRIENDLY_FIRE

	Collision c = map.findCollision(this->previousPosition, this->position, {}, ignoredObject,
	                                false, false, 0, false, firer);
	if (!c)
		return {};

	c.projectile = shared_from_this();
	return c;
}

Projectile::~Projectile()
{
	if (this->tileObject)
	{
		this->tileObject->removeFromMap();
	}
}

}; // namespace OpenApoc
