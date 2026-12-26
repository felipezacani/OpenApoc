#include "game/state/city/vehicleai.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "framework/sound.h"
#include "game/state/city/agentmission.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/scenery.h"
#include "game/state/city/vehicle.h"
#include "game/state/city/vehiclemission.h"
#include "game/state/city/vequipment.h"
#include "game/state/gameevent.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/citycommonsamplelist.h"
#include "game/state/rules/city/scenerytiletype.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/rules/city/vequipmenttype.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/doodad.h"
#include "game/state/shared/organisation.h"
#include "game/state/shared/projectile.h"
#include "game/state/tilemap/tilemap.h"
#include "game/state/tilemap/tileobject_scenery.h"
#include "game/state/tilemap/tileobject_vehicle.h"
#include <cmath>
#include <glm/glm.hpp>
#include <limits>
#include <set>

namespace OpenApoc
{

namespace
{
// The original's city 0; give-up and legs only apply there
const UString HUMAN_CITY = "CITYMAP_HUMAN";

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

Vec3<int> tileOf(const Vehicle &v)
{
	return {static_cast<int>(std::floor(v.position.x)), static_cast<int>(std::floor(v.position.y)),
	        static_cast<int>(std::floor(v.position.z))};
}

// Transtellar taxis carrying X-COM agents are never targets, unless Transtellar is hostile
// (spec 4)
bool sparedTaxi(GameState &state, const Vehicle &v, const Vehicle &candidate)
{
	if (candidate.owner.id != "ORG_TRANSTELLAR" || VehicleAI::hostile(candidate.owner, v.owner))
	{
		return false;
	}
	for (const auto &a : candidate.currentAgents)
	{
		if (a->owner == state.getPlayer())
		{
			return true;
		}
	}
	return false;
}

// The original's tile distance between tiles: 2 x max + min of the horizontal steps
int tileSteps(Vec3<int> a, Vec3<int> b)
{
	const int dx = std::abs(a.x - b.x), dy = std::abs(a.y - b.y);
	return 2 * std::max(dx, dy) + std::min(dx, dy);
}

bool goingDown(const Vehicle &v) { return v.crashed || v.falling || v.sliding; }

// Compass direction 0-7 (0 north = -y, clockwise) of a horizontal offset, and of a facing
int compassOf(float dx, float dy)
{
	float angle = std::atan2(dx, -dy);
	if (angle < 0)
	{
		angle += 2.0f * static_cast<float>(M_PI);
	}
	return static_cast<int>(std::lround(angle / (static_cast<float>(M_PI) / 4.0f))) % 8;
}

int compassOfFacing(float facing)
{
	return static_cast<int>(std::lround(facing / (static_cast<float>(M_PI) / 4.0f))) % 8;
}

// The 8 compass offsets, in compass order
const Vec2<int> COMPASS[8] = {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}};

// Missions during which a flyer keeps its distance: the ones that move it through the air
bool keepsDistanceDuring(const VehicleMission &m)
{
	switch (m.type)
	{
		case VehicleMission::MissionType::GotoLocation:
		case VehicleMission::MissionType::FollowVehicle:
		case VehicleMission::MissionType::AttackVehicle:
		case VehicleMission::MissionType::AttackBuilding:
		case VehicleMission::MissionType::Patrol:
		case VehicleMission::MissionType::GotoPortal:
		case VehicleMission::MissionType::InfiltrateSubvert:
		case VehicleMission::MissionType::DepartToSpace:
			return true;
		default:
			return false;
	}
}

} // namespace

bool VehicleAI::threatNear(GameState &state, const Vehicle &v)
{
	const auto &profile = v.getAIProfile(state);
	if (!profile.looksForTargets)
	{
		// Only the target, within its keep distance
		if (!v.aiTarget || !v.aiTarget->tileObject || v.aiTarget->city != v.city ||
		    v.aiTarget->falling)
		{
			return false;
		}
		const int keep = profile.keepDistanceFrom(*v.aiTarget->type);
		return keep > 0 && boxDistance(v, *v.aiTarget) < keep;
	}
	for (auto &pair : state.vehicles)
	{
		const auto &o = *pair.second;
		if (&o == &v || !o.tileObject || o.city != v.city || goingDown(o) ||
		    !hostile(v.owner, o.owner))
		{
			continue;
		}
		const int keep = profile.keepDistanceFrom(*o.type);
		if (keep > 0 && fineBoxDistance(v, o) < keep * 32)
		{
			return true;
		}
	}
	return false;
}

bool VehicleAI::keepDistancePoint(GameState &state, const Vehicle &v, Vec3<int> goal,
                                  Vec3<int> &point)
{
	const auto own = tileOf(v);
	if (own == goal)
	{
		return false;
	}
	const auto &profile = v.getAIProfile(state);
	const auto ordered = orderedVehicle(v);
	const bool fleeing = damagedAlien(state, v);

	// The threats: (vehicle, tile, keep distance)
	struct Threat
	{
		const Vehicle *vehicle;
		Vec3<int> tile;
		int keep;
	};
	std::vector<Threat> threats;
	int nearest = std::numeric_limits<int>::max();
	if (!profile.looksForTargets)
	{
		// Only the target, closer than its keep distance + 2 in tile distance (15 when fleeing)
		const auto &t = v.aiTarget;
		if (t && t->tileObject && t->city == v.city && !t->falling)
		{
			const int keep = profile.keepDistanceFrom(*t->type);
			const int d = tileDistance(v, *t);
			if ((keep > 0 || fleeing) && (d < keep + 2 || (fleeing && d < 15)))
			{
				threats.push_back({&*t, tileOf(*t), keep});
				nearest = d;
			}
		}
	}
	else
	{
		// Armed hostiles within k + 2 tiles; one holding still only when its type fired at us
		for (auto &pair : state.vehicles)
		{
			const auto &o = *pair.second;
			if (&o == &v || !o.tileObject || o.city != v.city || goingDown(o) ||
			    !hostile(v.owner, o.owner) || !o.canDefend())
			{
				continue;
			}
			if (o.missions.empty() && !firedAtByType(v, o.type->aiTypeIndex))
			{
				continue;
			}
			const int keep = profile.keepDistanceFrom(*o.type);
			const int d = tileDistance(v, o);
			if ((keep > 0 || fleeing) && (d <= keep * 2 + 4 || (fleeing && d < 31)))
			{
				threats.push_back({&o, tileOf(o), keep});
				nearest = std::min(nearest, d);
			}
		}
	}
	if (threats.empty())
	{
		return false;
	}

	// The 8 compass points 4-5 tiles away, at the goal's height
	const int step = clamp(nearest, 4, 5);
	const int facing = compassOfFacing(v.facing);
	const auto size = v.city->size;
	bool found = false;
	int bestScore = 0;
	for (int dir = 0; dir < 8; dir++)
	{
		const Vec3<int> p = {own.x + COMPASS[dir].x * step, own.y + COMPASS[dir].y * step,
		                     clamp(goal.z, 0, size.z - 1)};
		if (p.x < 0 || p.y < 0 || p.x >= size.x || p.y >= size.y)
		{
			continue;
		}
		int score = 0;
		for (const auto &t : threats)
		{
			const int d = tileSteps(p, t.tile);
			if (ordered && t.vehicle == &*ordered)
			{
				// The ordered target is kept at 2k + 4; closer costs four times over
				const int want = t.keep * 2 + 4;
				score += d > want ? want : d - 4 * (want - d);
			}
			else
			{
				score += d;
			}
		}
		int turn = std::abs(facing - dir);
		if (turn > 4)
		{
			turn = 8 - turn;
		}
		score -= tileSteps(p, goal) + 2 * turn;
		if (!found || score > bestScore)
		{
			found = true;
			bestScore = score;
			point = p;
		}
	}
	return found;
}

bool VehicleAI::movementGoal(const Vehicle &v, Vec3<int> &goal)
{
	if (v.missions.empty())
	{
		return false;
	}
	const auto &m = v.missions.front();
	if ((m.type == VehicleMission::MissionType::AttackVehicle ||
	     m.type == VehicleMission::MissionType::FollowVehicle) &&
	    m.targetVehicle && m.targetVehicle->tileObject)
	{
		goal = tileOf(*m.targetVehicle);
		return true;
	}
	if (!m.currentPlannedPath.empty())
	{
		goal = m.currentPlannedPath.back();
		return true;
	}
	goal = m.targetLocation;
	return true;
}

bool VehicleAI::damagedAlien(GameState &state, const Vehicle &v)
{
	return v.owner == state.getAliens() && v.damageSinceDecision * 10 > v.health;
}

StateRef<Vehicle> VehicleAI::engagedVehicle(GameState &state, const Vehicle &v)
{
	auto outInCity = [&v](const StateRef<Vehicle> &o)
	{ return o && o->tileObject && o->city == v.city; };
	const auto ordered = orderedVehicle(v);
	if (outInCity(ordered))
	{
		return ordered;
	}
	const auto &profile = v.getAIProfile(state);
	if (profile.chases && outInCity(v.aiTarget) && profile.chasesType(*v.aiTarget->type))
	{
		return v.aiTarget;
	}
	return {};
}

bool VehicleAI::skipsKeepingDistance(GameState &state, const Vehicle &v)
{
	// Going down
	if (v.health < v.type->crash_health)
	{
		return true;
	}
	// X-COM heading for a building or a dimension gate
	if (v.owner == state.getPlayer())
	{
		for (const auto &m : v.missions)
		{
			if (m.type == VehicleMission::MissionType::GotoBuilding ||
			    m.type == VehicleMission::MissionType::GotoPortal)
			{
				return true;
			}
			if (m.type == VehicleMission::MissionType::GotoLocation)
			{
				for (const auto &p : v.city->portals)
				{
					const Vec3<int> gate = p->position;
					if (gate == m.targetLocation)
					{
						return true;
					}
				}
			}
		}
	}
	// Weapons that do not bear on the engaged vehicle: keep flying at it until one does (the
	// aliens' weapons always bear)
	if (v.owner == state.getAliens())
	{
		return false;
	}
	const auto engaged = engagedVehicle(state, v);
	if (!engaged)
	{
		return false;
	}
	bool armed = false;
	for (const auto &eq : v.equipment)
	{
		if (eq->type->type != EquipmentSlotType::VehicleWeapon ||
		    (eq->ammo <= 0 && eq->type->max_ammo > 0))
		{
			continue;
		}
		armed = true;
		if (v.inFiringArc(*eq->type, engaged->position))
		{
			return false;
		}
	}
	return armed;
}

namespace
{
// Plans the steps towards `point` (the original plans up to 7) from the vehicle's tile, the
// vehicle's own tile first; empty when it cannot move
std::list<Vec3<int>> planTowards(GameState &state, Vehicle &v, Vec3<int> point)
{
	const auto own = v.tileObject->getOwningTile()->position;
	std::list<Vec3<int>> path;
	if (v.type->isGround())
	{
		// Along the roads, to the road tile nearest the point
		auto result = VehicleTargetHelper::adjustTargetToClosest(
		    state, v, point, VehicleTargetHelper::VehicleAvoidance::Ignore, false);
		if (!result.foundSuitableTarget || point == own)
		{
			return {};
		}
		path = v.city->findShortestPath(own, point, GroundVehicleTileHelper{*v.city->map, v});
	}
	else
	{
		path =
		    v.city->map->findShortestPath(own, point, 50, FlyingVehicleTileHelper{*v.city->map, v});
	}
	if (path.size() < 2 || path.front() != own)
	{
		return {};
	}
	while (path.size() > 8)
	{
		path.pop_back();
	}
	return path;
}

// Takes the next step of the planned path into `destPos`; false when it is used up or blocked
bool stepAlong(Vehicle &v, Vec3<float> &destPos)
{
	auto &path = v.keepDistancePath;
	const auto own = v.tileObject->getOwningTile()->position;
	while (!path.empty() && path.front() == own)
	{
		path.pop_front();
	}
	if (path.empty())
	{
		return false;
	}
	const auto next = path.front();
	auto &map = *v.city->map;
	auto from = map.getTile(own);
	auto to = map.getTile(next);
	const bool adjacent = std::abs(own.x - next.x) <= 1 && std::abs(own.y - next.y) <= 1 &&
	                      std::abs(own.z - next.z) <= 1;
	const bool canEnter =
	    adjacent && (v.type->isGround() ? GroundVehicleTileHelper{map, v}.canEnterTile(from, to)
	                                    : FlyingVehicleTileHelper{map, v}.canEnterTile(from, to));
	if (!canEnter)
	{
		path.clear();
		return false;
	}
	destPos = v.type->isGround() ? to->getRestingPosition()
	                             : Vec3<float>{next} + Vec3<float>{0.5f, 0.5f, 0.5f};
	return true;
}
} // namespace

bool VehicleAI::keepDistanceStep(GameState &state, Vehicle &v, Vec3<float> &destPos)
{
	const bool ground = v.type->isGround();
	// A walker only walks to its spots (spec 11)
	if (!v.tileObject || goingDown(v) || v.missions.empty() ||
	    v.type->type == VehicleType::Type::Walker || !keepsDistanceDuring(v.missions.front()) ||
	    !v.getAIProfile(state).keepsDistance || (!ground && skipsKeepingDistance(state, v)))
	{
		v.keepDistancePath.clear();
		v.stepsSinceReplan = 0;
		return false;
	}
	// The original re-plans at the end of its planned steps, every 7 steps along a route and,
	// for a flyer, at once when a threat comes within its keep distance (spec 6)
	const bool threat = !ground && threatNear(state, v);
	if (!v.keepDistancePath.empty() && !threat && stepAlong(v, destPos))
	{
		return true;
	}
	const bool diverting = !v.keepDistancePath.empty();
	v.keepDistancePath.clear();
	if (!diverting && !threat && ++v.stepsSinceReplan < 7)
	{
		return false;
	}
	v.stepsSinceReplan = 0;
	Vec3<int> goal;
	Vec3<int> point;
	if (!movementGoal(v, goal) || !keepDistancePoint(state, v, goal, point))
	{
		return false;
	}
	v.keepDistancePath = planTowards(state, v, point);
	if (!stepAlong(v, destPos))
	{
		return false;
	}
	routeLeft(v);
	LogDebug("Vehicle AI: {0} keeps its distance, heading for {1}", v.name, point);
	return true;
}

void VehicleAI::routeLeft(Vehicle &v)
{
	// Missions that follow a planned route notice the next tile is not adjacent and plan again;
	// the ones chasing a vehicle step along without checking, so their route goes
	auto &m = v.missions.front();
	if (m.type == VehicleMission::MissionType::AttackVehicle ||
	    m.type == VehicleMission::MissionType::FollowVehicle)
	{
		m.currentPlannedPath.clear();
	}
}

bool VehicleAI::evading(GameState &state, const Vehicle &v)
{
	const auto &profile = v.getAIProfile(state);
	if (!profile.evades || !v.tileObject || v.health < v.type->crash_health || goingDown(v))
	{
		return false;
	}
	for (const auto &fired : v.firedAtByType)
	{
		if (fired.second > 0 && fired.first >= 0 &&
		    fired.first < static_cast<int>(profile.evadesFrom.size()) &&
		    profile.evadesFrom[fired.first])
		{
			return true;
		}
	}
	return false;
}

bool VehicleAI::evasiveStep(GameState &state, Vehicle &v, Vec3<int> goal, Vec3<float> &destPos)
{
	auto &map = *v.city->map;
	const auto own = v.tileObject->getOwningTile()->position;
	auto from = map.getTile(own);
	const bool ground = v.type->isGround();
	// The 26 neighbours the vehicle can enter, ranked by distance to the goal
	std::vector<std::pair<float, Vec3<int>>> candidates;
	for (int dx = -1; dx <= 1; dx++)
	{
		for (int dy = -1; dy <= 1; dy++)
		{
			for (int dz = -1; dz <= 1; dz++)
			{
				const Vec3<int> p = {own.x + dx, own.y + dy, own.z + dz};
				if (p == own || !map.tileIsValid(p))
				{
					continue;
				}
				auto to = map.getTile(p);
				const bool canEnter = ground
				                          ? GroundVehicleTileHelper{map, v}.canEnterTile(from, to)
				                          : FlyingVehicleTileHelper{map, v}.canEnterTile(from, to);
				if (!canEnter)
				{
					continue;
				}
				const float d = ground ? GroundVehicleTileHelper::getDistanceStatic(p, goal)
				                       : FlyingVehicleTileHelper::getDistanceStatic(p, goal);
				candidates.emplace_back(d, p);
			}
		}
	}
	std::stable_sort(candidates.begin(), candidates.end(),
	                 [](const auto &a, const auto &b) { return a.first < b.first; });
	// random(5): 0 or 1 the best, 2-5 the second to fifth; a slot with no candidate gives no step
	const int roll = randBoundsInclusive(state.rng, 0, 5);
	const size_t pick = roll <= 1 ? 0 : static_cast<size_t>(roll - 1);
	if (pick >= candidates.size())
	{
		return false;
	}
	const auto next = candidates[pick].second;
	destPos = ground ? map.getTile(next)->getRestingPosition()
	                 : Vec3<float>{next} + Vec3<float>{0.5f, 0.5f, 0.5f};
	// 2/3 of top speed + random(top speed / 3), at most top speed
	const int top = static_cast<int>(v.getSpeed());
	v.wantedSpeed =
	    std::max(1, std::min(top, top * 2 / 3 + randBoundsInclusive(state.rng, 0, top / 3)));
	routeLeft(v);
	return true;
}

bool VehicleAI::nextStep(GameState &state, Vehicle &v, Vec3<float> &destPos)
{
	bool stepped = keepDistanceStep(state, v, destPos);
	if (!v.tileObject || v.missions.empty() || !keepsDistanceDuring(v.missions.front()) ||
	    !evading(state, v))
	{
		return stepped;
	}
	// Evasion picks among the steps towards the goal (the keep-distance point if diverting)
	Vec3<int> goal;
	if (!v.keepDistancePath.empty())
	{
		goal = v.keepDistancePath.back();
	}
	else if (!movementGoal(v, goal))
	{
		return stepped;
	}
	if (goal == v.tileObject->getOwningTile()->position)
	{
		return stepped;
	}
	if (evasiveStep(state, v, goal, destPos))
	{
		LogDebug("Vehicle AI: {0} evades towards {1}", v.name, goal);
		return true;
	}
	return stepped;
}

namespace
{
StateRef<Building> buildingOfMission(const Vehicle &v)
{
	if (!v.missions.empty() &&
	    v.missions.front().type == VehicleMission::MissionType::AttackBuilding)
	{
		return v.missions.front().targetBuilding;
	}
	return {};
}
} // namespace

StateRef<Building> VehicleAI::alienTargetBuilding(GameState &state, const City &city)
{
	const auto &buildings = city.buildings;
	if (buildings.empty())
	{
		return {};
	}
	size_t index = randBoundsInclusive(state.rng, 0, (int)buildings.size() - 1);
	for (size_t i = 0; i < buildings.size(); i++, index = (index + 1) % buildings.size())
	{
		auto b = buildings[index];
		if (state.getAliens()->getRelationTo(b->owner) < 75.0f && !b->owner->takenOver &&
		    !b->checkDestroyed())
		{
			return b;
		}
	}
	return {};
}

void VehicleAI::noBuildingPartLeft(GameState &state, Vehicle &v)
{
	auto target = buildingOfMission(v);
	if (!target || v.owner != state.getAliens())
	{
		return;
	}
	if (!target->checkDestroyed() &&
	    (v.getAIProfile(state).missionType == 4 || randBoundsInclusive(state.rng, 0, 100) >= 25))
	{
		return;
	}
	auto next = alienTargetBuilding(state, *target->city);
	LogDebug("Vehicle AI: {0} leaves {1} for {2}", v.name, target.id, next ? next.id : "none");
	if (next)
	{
		v.missions.front().targetBuilding = next;
		return;
	}
	v.missions.front().cancelled = true;
	v.givingUp = true;
}

VehicleAI::Aim VehicleAI::weaponAim(GameState &state, const Vehicle &v, const VEquipment &weapon)
{
	const auto &target = v.aiTarget;
	const bool targetOut = target && target->tileObject && target->city == v.city;
	if (buildingOfMission(v) && (!targetOut || randBoundsInclusive(state.rng, 0, 100) < 50))
	{
		return weapon.type.id == STASIS_BOMB_LAUNCHER ? Aim::None : Aim::Building;
	}
	if (targetOut && (v.getAIProfile(state).firesAt(*target->type) ||
	                  target->type->aiTypeIndex == OVERSPAWN_TYPE_INDEX))
	{
		return Aim::Vehicle;
	}
	return Aim::None;
}

void VehicleAI::fire(GameState &state, Vehicle &v)
{
	auto weapons = v.equipment;
	for (auto &eq : weapons)
	{
		if (eq->type->type != EquipmentSlotType::VehicleWeapon || !eq->canFire())
		{
			continue;
		}
		bool fired = false;
		switch (eq->type->point_defence ? Aim::None : weaponAim(state, v, *eq))
		{
			case Aim::Building:
				fired = v.attackBuilding(state, buildingOfMission(v), eq);
				break;
			case Aim::Vehicle:
				fired = v.attackTarget(state, v.aiTarget->tileObject, eq);
				break;
			case Aim::None:
				fired = eq->type->point_defence && firePointDefence(state, v, eq);
				break;
		}
		if (fired && !hasAmmunition(*eq))
		{
			weaponRanDry(state, v);
		}
	}
}

void VehicleAI::choosePointDefenceTarget(GameState &state, Vehicle &v)
{
	v.pointDefenceTarget.reset();
	bool hasPointDefence = false;
	for (auto &eq : v.equipment)
	{
		hasPointDefence = hasPointDefence || (eq->type->type == EquipmentSlotType::VehicleWeapon &&
		                                      eq->type->point_defence);
	}
	if (!hasPointDefence || !v.tileObject)
	{
		return;
	}
	float nearest = std::numeric_limits<float>::max();
	for (auto &p : v.city->projectiles)
	{
		// Guided, its firer still there and hostile; OpenApoc can only hit one with a voxel map
		if (p->type != Projectile::Type::Missile || !p->voxelMapLof || !p->firerVehicle ||
		    p->firerVehicle->isDead() || p->firerVehicle == v.shared_from_this() ||
		    !hostile(v.owner, p->firerVehicle->owner))
		{
			continue;
		}
		const float d = glm::length(p->position - v.position);
		if (d < nearest)
		{
			nearest = d;
			v.pointDefenceTarget = p;
		}
	}
}

bool VehicleAI::firePointDefence(GameState &state, Vehicle &v, const sp<VEquipment> &weapon)
{
	auto missile = v.pointDefenceTarget.lock();
	if (!missile || !missile->tileObject || !v.tileObject)
	{
		return false;
	}
	// Half the flight time ahead along the missile's current motion, in scaled units per tick
	const Vec3<float> muzzle = v.getMuzzleLocation();
	Vec3<float> aim = missile->position;
	const float speed = glm::length(Projectile::cityVelocity((aim - muzzle) * VELOCITY_SCALE_CITY,
	                                                         weapon->type->speed)) /
	                    (float)TICK_SCALE;
	if (speed > 0.0f)
	{
		const float ticks = glm::length((aim - muzzle) * VELOCITY_SCALE_CITY) / speed;
		aim += missile->velocity / (float)TICK_SCALE / VELOCITY_SCALE_CITY * (ticks / 2.0f);
	}
	auto eq = v.getFirstFiringWeapon(state, aim, true, {0.0f, 0.0f, 0.0f}, nullptr, true, weapon);
	if (!eq)
	{
		return false;
	}
	LogDebug("Vehicle AI: {0} fires point defence at a missile of {1}", v.name,
	         missile->firerVehicle->name);
	// Point defence drops the cloak for half as long (spec 7)
	if (v.hasCloak())
	{
		v.cloakTicksAccumulated = CLOAK_TICKS_REQUIRED_VEHICLE - DECLOAK_TICKS_POINT_DEFENCE;
	}
	eq->fire(state, aim, aim);
	return true;
}

void VehicleAI::pointDefenceScatter(GameState &state, int spread, Vec3<float> from,
                                    Vec3<float> &target)
{
	const int dx = std::abs(static_cast<int>(target.x) - static_cast<int>(from.x));
	const int dy = std::abs(static_cast<int>(target.y) - static_cast<int>(from.y));
	const int dz = std::abs(static_cast<int>(target.z) - static_cast<int>(from.z));
	// The original's distance estimate, as it is: an x-dominant distance comes out about halved
	const int horizontal = dx / 2 > dy ? (dx + dy) / 2 : (dx / 2 + 2 * dy) / 2;
	const int distance = horizontal > dz ? (2 * horizontal + dz) / 2 : (horizontal + 2 * dz) / 2;
	const int r = randBoundsInclusive(state.rng, 0, 100);
	int k = r < spread ? std::max(0, r + 10 - spread) : r + 50 - spread;
	if (k == 0)
	{
		k = 1;
	}
	int e = k * distance / 200;
	if (e == 0)
	{
		e = 1;
	}
	// Up close the box along the main horizontal axis shrinks so the shot stays in front
	int ex = e, ey = e;
	if (dx > dy)
	{
		if (e / 2 >= dx)
		{
			ex = 2 * dx - 1;
		}
	}
	else if (e / 2 >= dy)
	{
		ey = 2 * dy - 1;
	}
	ex = std::max(0, ex);
	ey = std::max(0, ey);
	target.x += randBoundsInclusive(state.rng, 0, ex) - ex / 2;
	target.y += randBoundsInclusive(state.rng, 0, ey) - ey / 2;
	const int ez = std::max(1, e / 2);
	target.z += randBoundsInclusive(state.rng, 0, ez / 2) - ez / 4;
}

int VehicleAI::spread(const Vehicle &firer, const VEquipmentType &weapon, bool targetCloaked)
{
	// OpenApoc stores 100 - the data's accuracy field, which is a spread
	int s = 100 - weapon.accuracy;
	const float top = firer.getSpeed();
	const float speed = glm::length(firer.velocity);
	if (speed <= 0.0f)
	{
		s = s * 75 / 100;
	}
	else if (top > 0.0f && speed * 5.0f < top * 3.0f)
	{
		s = s * 85 / 100;
	}
	else if (top > 0.0f && speed * 3.0f > top * 2.0f)
	{
		s = s * 115 / 100;
	}
	if (targetCloaked)
	{
		s *= 7;
	}
	const int bonus = std::min(100, std::max(0, firer.getAccuracy()));
	return std::max(0, s * (100 - bonus) / 100);
}

bool VehicleAI::hasAmmunition(const VEquipment &weapon)
{
	return weapon.ammo > 0 || weapon.type->max_ammo <= 0;
}

namespace
{
bool isOrganisation(GameState &state, const Vehicle &v)
{
	return v.owner != state.getPlayer() && v.owner != state.getAliens();
}

bool anyAmmunition(const Vehicle &v)
{
	for (const auto &eq : v.equipment)
	{
		if (eq->type->type == EquipmentSlotType::VehicleWeapon && VehicleAI::hasAmmunition(*eq))
		{
			return true;
		}
	}
	return false;
}
} // namespace

void VehicleAI::checkUnarmedChaser(GameState &state, Vehicle &v)
{
	if (v.crashed || v.falling || v.sliding || v.health < v.type->crash_health ||
	    !isOrganisation(state, v))
	{
		return;
	}
	const auto &profile = v.getAIProfile(state);
	if (!profile.mayFire || !profile.chases || anyAmmunition(v))
	{
		return;
	}
	LogDebug("Vehicle AI: {0} has no weapon to chase with, turns Evasive", v.name);
	v.setAIProfile(state, VehicleAIProfile::EVASIVE);
}

void VehicleAI::weaponRanDry(GameState &state, Vehicle &v)
{
	if (!isOrganisation(state, v) || anyAmmunition(v))
	{
		return;
	}
	LogDebug("Vehicle AI: {0} ran dry", v.name);
	sendHome(state, v);
}

bool VehicleAI::sendHome(GameState &state, Vehicle &v)
{
	// A random building of its own (`0x92460`), if the vehicle can get into it
	std::vector<StateRef<Building>> own;
	bool hasAny = false;
	for (auto &b : v.city->buildings)
	{
		if (b->owner != v.owner)
		{
			continue;
		}
		hasAny = true;
		const bool canEnter =
		    v.type->isGround() ? b->carEntranceLocation.x != -1 : b->hasIntactLandingPad();
		if (canEnter)
		{
			own.push_back(b);
		}
	}
	if (!hasAny)
	{
		LogDebug("Vehicle AI: {0} has no building, drops its orders", v.name);
		v.clearMissions(state);
		return false;
	}
	if (own.empty())
	{
		return false;
	}
	auto home = pickRandom(state.rng, own);
	LogDebug("Vehicle AI: {0} goes home to {1}", v.name, home.id);
	v.setMission(state, VehicleMission::gotoBuilding(state, v, home));
	v.setAIProfile(state, VehicleAIProfile::EVASIVE);
	return true;
}

void VehicleAI::retreatCheck(GameState &state, Vehicle &v)
{
	if (v.health >= v.retreatThreshold || v.health < v.type->crash_health)
	{
		return;
	}
	if (!v.givingUp)
	{
		LogDebug("Vehicle AI: {0} gives up at health {1} (threshold {2})", v.name, v.health,
		         v.retreatThreshold);
	}
	v.givingUp = true;
	// X-COM, in the human city, out of buildings, with a home: ordered home every decision, with
	// the message when it was not already going there (`0x58731`-`0x587FA`)
	if (v.owner != state.getPlayer() || v.city.id != HUMAN_CITY || v.currentBuilding ||
	    !v.tileObject || !v.homeBuilding)
	{
		return;
	}
	bool goingHome = false;
	for (auto &m : v.missions)
	{
		goingHome = goingHome || (m.type == VehicleMission::MissionType::GotoBuilding &&
		                          m.targetBuilding == v.homeBuilding);
	}
	if (goingHome)
	{
		return;
	}
	fw().pushEvent(
	    new GameVehicleEvent(GameEventType::VehicleEscaping, {&state, v.shared_from_this()}));
	v.setMission(state, VehicleMission::gotoBuilding(state, v, v.homeBuilding));
}

void VehicleAI::dropAsTarget(GameState &state, const Vehicle &target)
{
	for (auto &pair : state.vehicles)
	{
		if (pair.second->aiTarget == &target)
		{
			pair.second->aiTarget.clear();
		}
	}
}

bool VehicleAI::aliensLeftInHumanCity(GameState &state)
{
	for (auto &pair : state.vehicles)
	{
		auto &o = *pair.second;
		if (o.owner == state.getAliens() && o.city.id == HUMAN_CITY && !o.isDead() &&
		    o.health >= o.type->crash_health)
		{
			return true;
		}
	}
	return false;
}

void VehicleAI::attackOrderEnded(GameState &state, Vehicle &v, Vec3<int> goal)
{
	if (v.owner != state.getPlayer() || v.isDead() || !v.tileObject || goingDown(v))
	{
		return;
	}
	if (v.city.id == HUMAN_CITY && v.homeBuilding && !aliensLeftInHumanCity(state))
	{
		LogDebug("Vehicle AI: {0}'s target is gone and no alien vehicle is left: going home",
		         v.name);
		v.setMission(state, VehicleMission::gotoBuilding(state, v, v.homeBuilding));
		return;
	}
	LogDebug("Vehicle AI: {0}'s target is gone: holding at {1}", v.name, goal);
	v.setMission(state, VehicleMission::gotoLocation(state, v, goal, false, true));
}

bool VehicleAI::giveUpGoal(GameState &state, Vehicle &v)
{
	if (isOrganisation(state, v) && v.legs == 0)
	{
		// The legs ran out on a raid (`0x3B06x`): home, or no orders when it owns no building
		v.legs = 255;
		LogDebug("Vehicle AI: {0} ran out of legs", v.name);
		sendHome(state, v);
		return false;
	}
	// A walker cannot reach a gate; what the original's planner does then was not traced, so the
	// Overspawn keeps walking (spec 11)
	if (v.owner != state.getAliens() || !v.givingUp || v.type->type == VehicleType::Type::Walker)
	{
		return false;
	}
	if (goingDown(v))
	{
		// An alien going down stops giving up (`0x58EFD`)
		v.givingUp = false;
		return false;
	}
	if (v.city.id != HUMAN_CITY || !v.tileObject)
	{
		return false;
	}
	bool toGate = false;
	for (auto &m : v.missions)
	{
		toGate = toGate || m.type == VehicleMission::MissionType::GotoPortal;
	}
	if (!toGate)
	{
		LogDebug("Vehicle AI: {0} gives up and heads for a gate", v.name);
		v.setMission(state, VehicleMission::gotoPortal(state, v));
	}
	return true;
}

void VehicleAI::arrived(GameState &state, Vehicle &v)
{
	arrived(state, v, v.getAIProfile(state).missionType);
}

void VehicleAI::arrived(GameState &state, Vehicle &v, int missionType)
{
	if (v.city.id != HUMAN_CITY)
	{
		return;
	}
	if (missionType == 2 || missionType == 3 || missionType == 5 ||
	    v.aiProfile == VehicleAIProfile::UFO_ESCORT || v.owner == state.getPlayer())
	{
		return;
	}
	const bool alien = v.owner == state.getAliens();
	// A byte in the original: counting down from 0 wraps to 255
	v.legs = (v.legs + 255) % 256;
	LogDebug("Vehicle AI: {0} arrived, {1} legs left", v.name, v.legs);
	if (v.legs == 0 && alien)
	{
		v.givingUp = true;
	}
}

Vec2<int> VehicleAI::defaultFlightPoint(GameState &state, const Vehicle &v)
{
	auto rnd = [&state](int n) { return randBoundsInclusive(state.rng, 0, n); };
	const int off = ORIGINAL_MAP_OFFSET_XY;
	if (v.city.id != HUMAN_CITY)
	{
		return {rnd(110) - 10 + off, rnd(110) - 10 + off};
	}
	// The original's map coordinates
	const int px = (int)v.position.x - off;
	const int py = (int)v.position.y - off;
	const int r = v.flightRadius;
	auto inside = [](int c, int lo, int hi) { return c >= lo && c <= hi; };
	auto accepted = [&](int x, int y)
	{
		switch (v.flightArea)
		{
			case 0: // The edge: inside the map, not both well inside it
				return inside(x, 0, 100) && inside(y, 0, 100) &&
				       !(inside(x, 11, 89) && inside(y, 11, 89));
			case 1: // A ring: inside 10..90, not both in the centre
				return inside(x, 10, 90) && inside(y, 10, 90) &&
				       !(inside(x, 26, 74) && inside(y, 26, 74));
			default: // The centre
				return inside(x, 25, 75) && inside(y, 25, 75);
		}
	};
	int x = 0;
	int y = 0;
	bool found = false;
	for (int attempt = 0; attempt < 10 && !found; attempt++)
	{
		x = px + rnd(2 * r) - r;
		y = py + rnd(2 * r) - r;
		found = accepted(x, y);
	}
	if (!found)
	{
		// A random point of the area
		const int n = rnd(20);
		switch (v.flightArea)
		{
			case 0:
				if (n <= 10)
				{
					x = rnd(100);
					y = n > 5 ? 100 - rnd(10) : rnd(10);
				}
				else
				{
					x = n > 15 ? rnd(10) : 100 - rnd(10);
					y = rnd(100);
				}
				break;
			case 1:
				if (n <= 10)
				{
					x = rnd(80) + 10;
					y = n > 5 ? 90 - rnd(15) : rnd(15) + 10;
				}
				else
				{
					x = n > 15 ? rnd(15) + 10 : 90 - rnd(15);
					y = rnd(80) + 10;
				}
				break;
			default:
				x = rnd(50) + 25;
				y = rnd(50) + 25;
				break;
		}
	}
	x = x < 0 ? 0 : (x > 100 ? 99 : x);
	y = y < 0 ? 0 : (y > 100 ? 99 : y);
	return {x + off, y + off};
}

bool VehicleAI::buildingWaypoint(GameState &state, const Building &building, Vec2<int> &point)
{
	const auto &b = building.bounds;
	const auto size = building.city->size;
	for (int attempt = 0; attempt < 10; attempt++)
	{
		// random(9): 0-4 below the low edge, 5-9 at or above the high edge (the footprint's last
		// tile is p1 - 1 in OpenApoc, x1 in the original)
		const int rx = randBoundsInclusive(state.rng, 0, 9);
		const int ry = randBoundsInclusive(state.rng, 0, 9);
		const int x = rx < 5 ? b.p0.x - rx : b.p1.x - 1 + rx - 5;
		const int y = ry < 5 ? b.p0.y - ry : b.p1.y - 1 + ry - 5;
		if (x >= 0 && x < size.x && y >= 0 && y < size.y)
		{
			point = {x, y};
			return true;
		}
	}
	return false;
}

bool VehicleAI::emergencyTeleport(GameState &state, Vehicle &v)
{
	if (v.damageSinceDecision <= 0 || v.damageSinceDecision <= v.health * 15 / 100 ||
	    v.health < v.type->crash_health || !v.hasTeleporter() || !v.tileObject || v.currentBuilding)
	{
		return false;
	}
	auto &map = *v.city->map;
	const auto size = v.type->size.at(v.type->getVoxelMapFacing(v.facing));
	const Vec3<int> from = v.position;
	for (int attempt = 0; attempt < 10; attempt++)
	{
		const Vec3<int> to = {from.x + randBoundsInclusive(state.rng, 0, 50) - 25,
		                      from.y + randBoundsInclusive(state.rng, 0, 50) - 25,
		                      randBoundsInclusive(state.rng, 0, 8) + 1};
		bool free = true;
		for (int x = to.x; free && x < to.x + size.x; x++)
		{
			for (int y = to.y; free && y < to.y + size.y; y++)
			{
				for (int z = to.z; free && z < to.z + size.z; z++)
				{
					if (!map.tileIsValid({x, y, z}))
					{
						free = false;
						break;
					}
					auto tile = map.getTile(x, y, z);
					for (auto &o : tile->ownedObjects)
					{
						if (o->getType() == TileObject::Type::Scenery ||
						    (o->getType() == TileObject::Type::Vehicle && o != v.tileObject))
						{
							free = false;
							break;
						}
					}
				}
			}
		}
		if (!free)
		{
			continue;
		}
		LogDebug("Vehicle AI: {0} lost {1} of {2} health and teleports from {3} to {4}", v.name,
		         v.damageSinceDecision, v.health, from, to);
		v.ticksToTurn = 0;
		v.angularVelocity = 0.0f;
		v.setPosition((Vec3<float>)to + Vec3<float>{0.5f, 0.5f, 0.5f});
		v.goalPosition = v.position;
		v.velocity = {0.0f, 0.0f, 0.0f};
		v.keepDistancePath.clear();
		for (auto &m : v.missions)
		{
			m.currentPlannedPath.clear();
		}
		v.updateSprite(state);
		if (state.city_common_sample_list->teleport)
		{
			fw().soundBackend->playSample(state.city_common_sample_list->teleport, v.getPosition());
		}
		return true;
	}
	return false;
}

bool VehicleAI::buildingAimPoint(GameState &state, const Building &building, Vec3<int> &part)
{
	const auto &parts = building.buildingParts;
	if (parts.empty())
	{
		return false;
	}
	const auto &b = building.bounds;
	const int height = building.city->size.z;
	for (int attempt = 0; attempt < 2; attempt++)
	{
		const int x = randBoundsExclusive(state.rng, b.p0.x, std::max(b.p0.x + 1, b.p1.x));
		const int y = randBoundsExclusive(state.rng, b.p0.y, std::max(b.p0.y + 1, b.p1.y));
		for (int z = 1; z < height; z++)
		{
			if (parts.find({x, y, z}) != parts.end())
			{
				part = {x, y, z};
				return true;
			}
		}
	}
	for (int x = b.p0.x; x < b.p1.x; x++)
	{
		for (int y = b.p0.y; y < b.p1.y; y++)
		{
			for (int z = height - 1; z >= 0; z--)
			{
				if (parts.find({x, y, z}) != parts.end())
				{
					part = {x, y, z};
					return true;
				}
			}
		}
	}
	return false;
}

// Parked armed flyers of the organisations take off when they pick a target, ordered back to the
// same building (spec 4)
namespace
{
// The original's `0x5C6A0`: an organisation keeps at most 10 vehicles out in the city, Megapol
// 20 (its 80 vehicle records, 20 of them kept for X-COM, have no OpenApoc counterpart). A parked
// vehicle with orders counts: it is on its way out.
bool mayLaunchMore(GameState &state, const StateRef<Organisation> &org, const StateRef<City> &city)
{
	int out = 0;
	for (auto &pair : state.vehicles)
	{
		const auto &o = *pair.second;
		if (o.owner == org && o.city == city && (o.tileObject || !o.missions.empty()))
		{
			out++;
		}
	}
	return out < (org.id == VehicleAI::SCRAMBLING_ORGANISATION ? 20 : 10);
}

// The owner's parked vehicles of each type in this city, the original's per-type stock, in the
// original's type order; those parked in `first` come first
std::map<int, std::vector<StateRef<Vehicle>>> parkedStock(const StateRef<Organisation> &org,
                                                          const StateRef<City> &city,
                                                          const StateRef<Building> &first)
{
	std::map<int, std::vector<StateRef<Vehicle>>> stock;
	auto add = [&](const StateRef<Building> &b)
	{
		for (auto &v : b->currentVehicles)
		{
			if (v->owner == org && v->missions.empty())
			{
				stock[v->type->aiTypeIndex].push_back(v);
			}
		}
	};
	if (first)
	{
		add(first);
	}
	for (auto &b : org->buildings)
	{
		if (b->city == city && b != first)
		{
			add(b);
		}
	}
	return stock;
}
} // namespace

void VehicleAI::defendBuilding(GameState &state, StateRef<Building> building,
                               StateRef<Organisation> attacker)
{
	auto owner = building->owner;
	if (!owner || !attacker || owner == state.getPlayer() || !hostile(owner, attacker))
	{
		return;
	}
	int buildings = 0;
	for (auto &b : owner->buildings)
	{
		if (b->city == building->city)
		{
			buildings++;
		}
	}
	if (buildings == 0)
	{
		return;
	}
	for (auto &entry : parkedStock(owner, building->city, building))
	{
		const int count = static_cast<int>(entry.second.size());
		const int launches = std::min(5, (count + buildings - 1) / buildings);
		for (int i = 0; i < launches; i++)
		{
			if (!mayLaunchMore(state, owner, building->city))
			{
				break;
			}
			auto &v = *entry.second[i];
			// Only flyers take off; the original removes a road vehicle it made here at once
			if (v.type->isGround() || v.getTopSpeed() <= 0)
			{
				continue;
			}
			Vec2<int> point;
			if (!buildingWaypoint(state, *building, point))
			{
				continue;
			}
			LogDebug("Vehicle AI: {0} launches to defend {1} against {2}", v.name, building.id,
			         attacker.id);
			v.setAIProfile(state, VehicleAIProfile::ORGANISATION_FIGHTER);
			v.setMission(state, VehicleMission::takeOff(v));
			v.addMission(
			    state,
			    VehicleMission::gotoLocation(state, v, v.getPreferredPosition(point.x, point.y)),
			    true);
			v.addMission(state, VehicleMission::gotoBuilding(state, v, building), true);
		}
	}
}

StateRef<Vehicle> VehicleAI::raidBuilding(GameState &state, StateRef<Organisation> org,
                                          StateRef<Building> target)
{
	StateRef<Vehicle> first;
	auto stock = parkedStock(org, target->city, {});
	for (int pass = 0; pass < 2; pass++)
	{
		for (auto &entry : stock)
		{
			auto &list = entry.second;
			// Armed flyers (aggressiveness non-zero) the organisation has more than one of
			if (list.size() <= 1 || list.front()->type->isGround() ||
			    list.front()->type->aggressiveness <= 0)
			{
				continue;
			}
			auto v = list.back();
			list.pop_back();
			LogDebug("Vehicle AI: {0} raids {1}", v->name, target.id);
			v->altitude = Vehicle::Altitude::High;
			v->setMission(state, VehicleMission::attackBuilding(state, *v, target));
			v->addMission(state, VehicleMission::gotoBuilding(state, *v, v->currentBuilding), true);
			v->legs = RAID_LEGS;
			if (!first)
			{
				first = v;
			}
			break;
		}
	}
	return first;
}

void VehicleAI::scramble(GameState &state, Vehicle &v)
{
	if (v.tileObject || !v.currentBuilding || v.owner == state.getPlayer() || !v.canDefend() ||
	    v.getTopSpeed() <= 0 || v.type->isGround() || !v.missions.empty())
	{
		return;
	}
	auto building = v.currentBuilding;
	LogDebug("Vehicle AI: {0} scrambles from {1}", v.name, building.id);
	v.setMission(state, VehicleMission::takeOff(v));
	v.addMission(state, VehicleMission::gotoBuilding(state, v, building), true);
}

bool VehicleAI::hostile(const StateRef<Organisation> &ours, const StateRef<Organisation> &theirs)
{
	return ours->getRelationTo(theirs) <= -50.0f;
}

bool VehicleAI::allied(const StateRef<Organisation> &ours, const StateRef<Organisation> &theirs)
{
	return ours->getRelationTo(theirs) >= 75.0f;
}

int VehicleAI::tileDistance(const Vehicle &a, const Vehicle &b)
{
	const auto pa = tileOf(a), pb = tileOf(b);
	const int dx = std::abs(pa.x - pb.x), dy = std::abs(pa.y - pb.y);
	return 2 * std::max(dx, dy) + std::min(dx, dy);
}

int VehicleAI::fineBoxDistance(const Vehicle &a, const Vehicle &b)
{
	const auto d = a.position - b.position;
	return static_cast<int>(
	    std::max({std::abs(d.x) * 32.0f, std::abs(d.y) * 32.0f, std::abs(d.z) * 16.0f}));
}

int VehicleAI::boxDistance(const Vehicle &a, const Vehicle &b)
{
	const auto d = tileOf(a) - tileOf(b);
	return std::max({std::abs(d.x), std::abs(d.y), std::abs(d.z)});
}

bool VehicleAI::canBeTargeted(const Vehicle &v)
{
	return v.tileObject && !v.isDead() && !v.crashed && !v.falling && !v.sliding &&
	       v.health >= v.type->crash_health;
}

StateRef<Vehicle> VehicleAI::orderedVehicle(const Vehicle &v)
{
	for (const auto &m : v.missions)
	{
		if (m.type == VehicleMission::MissionType::TakeOff ||
		    m.type == VehicleMission::MissionType::Land || m.aiChase)
		{
			continue;
		}
		if (m.type == VehicleMission::MissionType::AttackVehicle ||
		    m.type == VehicleMission::MissionType::FollowVehicle)
		{
			return m.targetVehicle;
		}
		break;
	}
	return {};
}

int VehicleAI::targetScore(const Vehicle &v, const Vehicle &candidate)
{
	int score = -fineBoxDistance(v, candidate);
	if (candidate.aiTarget == &v)
	{
		score += 200;
	}
	const int shield = v.getMaxShield();
	for (const auto &e : candidate.equipment)
	{
		if (e->type->type == EquipmentSlotType::VehicleWeapon)
		{
			score += 10 * (e->type->damage - shield);
		}
	}
	return score;
}

void VehicleAI::chooseTarget(GameState &state, Vehicle &v)
{
	const auto &profile = v.getAIProfile(state);
	const int range = 2 * profile.detectionRange;
	StateRef<Vehicle> target;

	// The standing order's vehicle: Evasive and Defensive only take it when hostile
	auto ordered = orderedVehicle(v);
	if (ordered && canBeTargeted(*ordered) && ordered->owner != v.owner &&
	    (hostile(v.owner, ordered->owner) || v.aiProfile == VehicleAIProfile::STANDARD ||
	     v.aiProfile == VehicleAIProfile::AGGRESSIVE))
	{
		target = ordered;
	}
	else if (profile.looksForTargets)
	{
		int bestScore = std::numeric_limits<int>::min();
		for (auto &pair : state.vehicles)
		{
			auto &c = *pair.second;
			if (&c == &v || c.city != v.city || !canBeTargeted(c) || !hostile(v.owner, c.owner) ||
			    tileDistance(v, c) > range || sparedTaxi(state, v, c))
			{
				continue;
			}
			const int score = targetScore(v, c);
			if (score > bestScore)
			{
				bestScore = score;
				target = {&state, pair.first};
			}
		}
	}
	else if (v.lastAttacker && canBeTargeted(*v.lastAttacker) &&
	         tileDistance(v, *v.lastAttacker) <= range)
	{
		// Only answers fire
		target = v.lastAttacker;
	}

	v.aiTarget = target;
	if (target)
	{
		scramble(state, v);
	}
}

bool VehicleAI::decides(const GameState &state [[maybe_unused]], const Vehicle &v)
{
	return v.tileObject || (v.currentBuilding && v.owner.id == SCRAMBLING_ORGANISATION);
}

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

bool VehicleAI::shouldChase(GameState &state, const Vehicle &v)
{
	const auto &profile = v.getAIProfile(state);
	if (!profile.chases || !v.aiTarget || !v.aiTarget->tileObject ||
	    !profile.chasesType(*v.aiTarget->type))
	{
		return false;
	}
	// Organisations and aliens only chase with a weapon
	return v.owner == state.getPlayer() || v.canDefend();
}

void VehicleAI::updateChase(GameState &state, Vehicle &v)
{
	if (!v.tileObject || !shouldChase(state, v))
	{
		// A chase that no longer applies finishes by itself (VehicleMission::isFinished)
		return;
	}
	for (auto &m : v.missions)
	{
		if (m.aiChase && !m.cancelled)
		{
			if (m.targetVehicle == v.aiTarget)
			{
				return;
			}
			m.cancelled = true;
		}
	}
	auto chase = VehicleMission::attackVehicle(state, v, v.aiTarget);
	chase.aiChase = true;
	v.addMission(state, chase);
}

void VehicleAI::updateSpeed(GameState &state, Vehicle &v)
{
	const int top = static_cast<int>(v.getSpeed());
	int speed = top * 2 / 3;
	const auto &profile = v.getAIProfile(state);
	const int keep = v.aiTarget ? profile.keepDistanceFrom(*v.aiTarget->type) : 0;
	if (v.aiTarget && keep > 0 && v.aiTarget->tileObject)
	{
		// Match the target's speed around the keep distance
		const auto &t = *v.aiTarget;
		const int d = boxDistance(v, t);
		const int margin = keep > 2 ? 2 : 1;
		const int targetSpeed = t.wantedSpeed > 0 ? t.wantedSpeed : static_cast<int>(t.getSpeed());
		if (d * 2 > keep * 3 || d < keep - margin)
		{
			speed = top;
		}
		else if (d > keep + margin)
		{
			speed = targetSpeed + 1;
		}
		else
		{
			speed = targetSpeed;
		}
	}
	else if (!v.aiTarget && v.tileObject)
	{
		// Top speed when chased by a vehicle we keep away from
		for (auto &pair : state.vehicles)
		{
			auto &o = *pair.second;
			if (&o == &v || !o.tileObject || o.aiTarget != &v || !o.getAIProfile(state).chases ||
			    !o.getAIProfile(state).chasesType(*v.type) ||
			    profile.keepDistanceFrom(*o.type) <= 0)
			{
				continue;
			}
			speed = top;
			break;
		}
	}
	// Giving up overrides the rest (`0x59A46`)
	if (v.givingUp)
	{
		speed = top;
	}
	v.wantedSpeed = std::max(1, std::min(top, speed));
}

void VehicleAI::decide(GameState &state, Vehicle &v)
{
	retreatCheck(state, v);
	chooseTarget(state, v);
	if (!giveUpGoal(state, v))
	{
		updateChase(state, v);
	}
	choosePointDefenceTarget(state, v);
	emergencyTeleport(state, v);
	v.damageSinceDecision = 0;
	updateSpeed(state, v);
	LogDebug("Vehicle AI: {0} profile {1} health {2} target {3} speed {4}/{5}", v.name, v.aiProfile,
	         v.health, v.aiTarget ? v.aiTarget->name : UString("none"), v.wantedSpeed,
	         v.getSpeed());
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
		if (v.aiTarget.id == vehicleId)
		{
			v.aiTarget.clear();
		}
	}
}

bool VehicleAI::walkerMayStand(TileMap &map, Vec3<int> position)
{
	if (!map.tileIsValid(position))
	{
		return false;
	}
	const int x = position.x - ORIGINAL_MAP_OFFSET_XY;
	const int y = position.y - ORIGINAL_MAP_OFFSET_XY;
	const int z = position.z - ORIGINAL_MAP_OFFSET_Z;
	if (x < 0 || y < 0 || x >= 100 || y >= 100)
	{
		return z == 1;
	}
	if (z < 0 || z >= 10)
	{
		return false;
	}
	auto scenery = map.getTile(position)->presentScenery;
	sp<Scenery> below;
	if (z > 0)
	{
		below = map.getTile(position - Vec3<int>{0, 0, 1})->presentScenery;
	}
	const bool belowOnto = below && below->type->walk_mode == SceneryTileType::WalkMode::Onto;
	if (!scenery)
	{
		return belowOnto;
	}
	if (scenery->type->walk_mode == SceneryTileType::WalkMode::Into)
	{
		return true;
	}
	if (scenery->type->walk_mode == SceneryTileType::WalkMode::None || scenery->type->value != 0)
	{
		return belowOnto && below->type->value == 0;
	}
	return false;
}

sp<Scenery> VehicleAI::walkerObstacle(TileMap &map, Vec3<int> from, Vec3<int> to)
{
	const auto low = glm::min(from, to);
	const auto high = glm::max(from, to) + Vec3<int>{0, 0, WALKER_HEIGHT - 1};
	for (int z = low.z; z <= high.z; z++)
	{
		for (int y = low.y; y <= high.y; y++)
		{
			for (int x = low.x; x <= high.x; x++)
			{
				if (!map.tileIsValid(Vec3<int>{x, y, z}))
				{
					continue;
				}
				auto scenery = map.getTile(x, y, z)->presentScenery;
				if (scenery && scenery->type->walk_mode == SceneryTileType::WalkMode::None)
				{
					return scenery;
				}
			}
		}
	}
	return nullptr;
}

void VehicleAI::walkerSmash(GameState &state, Vehicle &v, sp<Scenery> scenery)
{
	if (!scenery || !scenery->tileObject)
	{
		return;
	}
	const auto aliens = state.getAliens();
	const auto centre = scenery->tileObject->getCenter();
	if (scenery->building && !scenery->type->commonProperty)
	{
		// The original: the owner dislikes the Aliens by 25 (doc/organisations-spec.md 4)
		scenery->updateRelationWithAttacker(state, aliens, true, true);
		scenery->building->underAttack(state, aliens);
	}
	v.city->placeDoodad({&state, "DOODAD_3_EXPLOSION"}, centre);
	fw().soundBackend->playSample(state.city_common_sample_list->sceneryExplosion, centre);
	scenery->die(state, false);
}

bool VehicleAI::overspawnFreeSpot(TileMap &map, Vec3<int> position)
{
	if (!map.tileIsValid(position))
	{
		return false;
	}
	const int x = position.x - ORIGINAL_MAP_OFFSET_XY;
	const int y = position.y - ORIGINAL_MAP_OFFSET_XY;
	const int z = position.z - ORIGINAL_MAP_OFFSET_Z;
	if (x < 0 || y < 0 || x >= 100 || y >= 100)
	{
		return z == 1;
	}
	if (z < 0 || z >= 10)
	{
		return false;
	}
	auto isGeneral = [](const sp<Scenery> &s)
	{ return s->type->tile_type == SceneryTileType::TileType::General && s->type->value == 0; };
	auto scenery = map.getTile(position)->presentScenery;
	if (!scenery)
	{
		if (z == 0)
		{
			return false;
		}
		auto below = map.getTile(position - Vec3<int>{0, 0, 1})->presentScenery;
		return below && isGeneral(below) &&
		       below->type->walk_mode == SceneryTileType::WalkMode::Onto;
	}
	return isGeneral(scenery) && scenery->type->walk_mode == SceneryTileType::WalkMode::Into &&
	       !scenery->type->isHill;
}

namespace
{
int vehicleHeight(const Vehicle &v)
{
	return v.type->size.empty() ? 1 : v.type->size.begin()->second.z;
}
} // namespace

bool VehicleAI::overspawnLandingSpot(GameState &state, const Vehicle &ufo, Vec3<int> &goal)
{
	auto &map = *ufo.city->map;
	const int off = ORIGINAL_MAP_OFFSET_XY;
	const int cx = randBoundsInclusive(state.rng, 0, 99);
	const int cy = randBoundsInclusive(state.rng, 0, 99);
	auto column = [&](int x, int y)
	{
		if (x < 0 || y < 0 || x >= 100 || y >= 100)
		{
			return false;
		}
		for (int z = 9; z >= 0; z--)
		{
			const Vec3<int> position = {x + off, y + off, z + ORIGINAL_MAP_OFFSET_Z};
			if (overspawnFreeSpot(map, position))
			{
				goal = position;
				goal.z = std::min(map.size.z - 1, position.z + 3 + vehicleHeight(ufo));
				return true;
			}
			if (map.getTile(position)->presentScenery)
			{
				return false;
			}
		}
		return false;
	};
	// Rings of growing size around the random column (sides up to 200)
	for (int r = 0; r <= 100; r++)
	{
		for (int i = -r; i <= r; i++)
		{
			if (column(cx + i, cy - r) || (r > 0 && column(cx + i, cy + r)))
			{
				return true;
			}
		}
		for (int i = -r + 1; i <= r - 1; i++)
		{
			if (column(cx - r, cy + i) || column(cx + r, cy + i))
			{
				return true;
			}
		}
	}
	return false;
}

StateRef<Building> VehicleAI::overspawnBuilding(GameState &state, const Vehicle &v)
{
	std::vector<StateRef<Building>> buildings;
	for (auto &b : v.city->buildings)
	{
		buildings.push_back(b);
	}
	if (buildings.empty())
	{
		return {};
	}
	const auto aliens = state.getAliens();
	const int count = (int)buildings.size();
	const int first = randBoundsInclusive(state.rng, 0, count - 1);
	for (int i = 0; i < count; i++)
	{
		auto &b = buildings[(first + i) % count];
		if (b->owner && aliens->getRelationTo(b->owner) < 75 && !b->owner->takenOver &&
		    !b->checkDestroyed())
		{
			return b;
		}
	}
	return {};
}

bool VehicleAI::overspawnSpot(GameState &state, Vehicle &v, StateRef<Building> &building,
                              Vec3<int> &spot)
{
	auto &map = *v.city->map;
	// A building may be given up for another one; each at most once here
	std::set<UString> tried;
	while (true)
	{
		if (!building)
		{
			building = overspawnBuilding(state, v);
			if (!building)
			{
				return false;
			}
		}
		if (tried.count(building.id))
		{
			// Every building picked has failed this time: none for now, try again later
			building.clear();
			return true;
		}
		tried.insert(building.id);
		const auto &bounds = building->bounds;
		for (int i = 0; i < OVERSPAWN_SPOT_TRIES; i++)
		{
			const int x = randBoundsInclusive(state.rng, bounds.p0.x, bounds.p1.x - 1);
			const int y = randBoundsInclusive(state.rng, bounds.p0.y, bounds.p1.y - 1);
			const int bottom = ORIGINAL_MAP_OFFSET_Z;
			const int top = std::min(map.size.z - 1, 9 + ORIGINAL_MAP_OFFSET_Z);
			for (int z = bottom; z <= top; z++)
			{
				if (!walkerMayStand(map, {x, y, z}))
				{
					continue;
				}
				for (int above = z + 1; above <= top; above++)
				{
					auto scenery = map.getTile(x, y, above)->presentScenery;
					if (scenery && scenery->type->value != 0)
					{
						spot = {x, y, z};
						return true;
					}
				}
				break;
			}
		}
		LogDebug("Vehicle AI: {0} found no spot at {1}", v.name, building.id);
		building.clear();
	}
}

sp<Vehicle> VehicleAI::deployOverspawn(GameState &state, Vehicle &ufo)
{
	if (!ufo.tileObject || state.vehicle_types.find(OVERSPAWN_TYPE_ID) == state.vehicle_types.end())
	{
		return nullptr;
	}
	auto &map = *ufo.city->map;
	const auto own = ufo.tileObject->getOwningTile()->position;
	for (int z = own.z - 3 - vehicleHeight(ufo); z >= 1 + ORIGINAL_MAP_OFFSET_Z; z--)
	{
		const Vec3<int> position = {own.x, own.y, z};
		if (!overspawnFreeSpot(map, position))
		{
			continue;
		}
		auto walker = ufo.city->placeVehicle(state, {&state, OVERSPAWN_TYPE_ID}, state.getAliens(),
		                                     map.getTile(position)->getRestingPosition(), 0.0f);
		LogDebug("Vehicle AI: {0} deploys {1} at {2}", ufo.name, walker->name, position);
		// It starts with no legs: its first arrival wraps them to 255
		walker->legs = 0;
		auto building = overspawnBuilding(state, *walker);
		if (!building)
		{
			LogDebug("Vehicle AI: {0} has no building and is removed", walker->name);
			walker->die(state, true);
			return nullptr;
		}
		// Its first spot is picked when the walk starts
		walker->setMission(state, VehicleMission::overspawnWalk(state, *walker, building));
		return walker;
	}
	return nullptr;
}

} // namespace OpenApoc
