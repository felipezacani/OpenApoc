#pragma once

#include "game/state/gametime.h"
#include "library/sp.h"
#include "library/strings.h"
#include "library/vec.h"

namespace OpenApoc
{

class GameState;
class Vehicle;
class Organisation;
class VEquipment;
class VEquipmentType;
class Building;
class City;
class TileMap;
class Scenery;
template <typename T> class StateRef;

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
	// Every tick, for a vehicle that decides (below) and is not under stasis: the decision when
	// its turn comes
	static void update(GameState &state, Vehicle &v, unsigned ticks);
	// Vehicles out in the city decide; so do the parked vehicles of Megapol, the original's
	// organisation 3 (spec 3), which is how its fighters scramble
	static bool decides(const GameState &state, const Vehicle &v);
	static constexpr const char *SCRAMBLING_ORGANISATION = "ORG_MEGAPOL";
	// The half-second decision step (spec 3)
	static void decide(GameState &state, Vehicle &v);
	// True when this update's ticks reach the vehicle's turn to decide
	static bool decisionDue(const GameState &state, const Vehicle &v, unsigned ticks);

	// Target choice (spec 4): the ordered vehicle, the best-scored hostile in range or the last
	// attacker; parked organisation fighters that pick one take off
	static void chooseTarget(GameState &state, Vehicle &v);
	// The score target choice gives `candidate` (spec 4)
	static int targetScore(const Vehicle &v, const Vehicle &candidate);
	// The vehicle of a standing "vehicle" order (attack or follow), if any
	static StateRef<Vehicle> orderedVehicle(const Vehicle &v);

	// The original's relation tests (spec 7): hostile <= -50, allied >= 75, of `ours` towards
	// `theirs`
	static bool hostile(const StateRef<Organisation> &ours, const StateRef<Organisation> &theirs);
	static bool allied(const StateRef<Organisation> &ours, const StateRef<Organisation> &theirs);
	// The original's distances in tiles (spec "Source"): tile distance 2 x max + min of the
	// horizontal steps, so n tiles straight is 2n
	static int tileDistance(const Vehicle &a, const Vehicle &b);
	// Box distance on the fine positions: 1/32 tile horizontally, 1/16 vertically
	static int fineBoxDistance(const Vehicle &a, const Vehicle &b);
	// Out in the city, not going down
	static bool canBeTargeted(const Vehicle &v);

	// Movement goal (spec 5): profiles that chase pursue their target on top of the standing order
	static bool shouldChase(GameState &state, const Vehicle &v);
	static void updateChase(GameState &state, Vehicle &v);
	// Speed control (spec 5): match the target's speed around the keep distance, top speed when
	// chased, 2/3 cruise without a target
	static void updateSpeed(GameState &state, Vehicle &v);
	// Box distance on tiles: max(|dx|, |dy|, |dz|)
	static int boxDistance(const Vehicle &a, const Vehicle &b);

	// Keeping distance (spec 6), at each tile step: at the original's re-plan moments (end of the
	// up to 7 planned steps, every 7 steps of a route, a threat within the keep distance of a
	// flyer) the vehicle heads for the best of 8 points 4-5 tiles away (the threats far off, an
	// ordered target at its keep distance, the movement goal near, little turning), by air or
	// along the roads. True when it set `destPos`; the mission re-plans its route afterwards.
	static bool keepDistanceStep(GameState &state, Vehicle &v, Vec3<float> &destPos);
	// Threat check (spec 6, `0x39680`): a vehicle to keep away from is within its keep distance
	static bool threatNear(GameState &state, const Vehicle &v);
	// The 8-point re-plan (spec 6, `0x38E10`): the point to head for, or false without threats
	static bool keepDistancePoint(GameState &state, const Vehicle &v, Vec3<int> goal,
	                              Vec3<int> &point);
	// Evasion under fire (spec 6): fired at within 35 ticks by a type the profile evades
	static bool evading(GameState &state, const Vehicle &v);
	// The next step among the 5 best towards `goal` (random(5): 0-1 the best, 2-5 the second to
	// fifth) and a speed between 2/3 and full; false when the roll finds no step
	static bool evasiveStep(GameState &state, Vehicle &v, Vec3<int> goal, Vec3<float> &destPos);
	// At each tile step: keeping distance, then evasion; true when it set `destPos`
	static bool nextStep(GameState &state, Vehicle &v, Vec3<float> &destPos);
	// After the AI took a step off the mission's route
	static void routeLeft(Vehicle &v);
	// The flying planner's conditions for skipping the re-plan (spec 6): going down, X-COM heading
	// for a building or a dimension gate, weapons that do not bear on the engaged vehicle
	static bool skipsKeepingDistance(GameState &state, const Vehicle &v);
	// The ordered vehicle, else the target when the profile chases it (`0x59AA0`)
	static StateRef<Vehicle> engagedVehicle(GameState &state, const Vehicle &v);
	// An alien vehicle that took more than 10% of its health since its last decision flees from
	// every hostile (spec 6)
	static bool damagedAlien(GameState &state, const Vehicle &v);
	// Where the vehicle's current mission is taking it
	static bool movementGoal(const Vehicle &v, Vec3<int> &goal);

	// Firing (spec 7), each weapon that can fire: on a building mission, at the building when
	// there is no target vehicle or in 51 of 101 cases (never the Stasis Bomb Launcher);
	// otherwise at the target if the profile fires at its type (always at the Overspawn)
	static void fire(GameState &state, Vehicle &v);
	enum class Aim
	{
		None,
		Building,
		Vehicle
	};
	// What one weapon fires at this time (the roll included)
	static Aim weaponAim(GameState &state, const Vehicle &v, const VEquipment &weapon);
	// A random solid part of the building (spec 7): a random column scanned upwards from height
	// 1, twice, then every column from the top
	static bool buildingAimPoint(GameState &state, const Building &building, Vec3<int> &part);
	// An alien's target building (`0x70AD0`, spec 11): from a random building of the city on, the
	// first whose owner the aliens are not allied with and do not control and which is not
	// destroyed; none if there is no such building
	static StateRef<Building> alienTargetBuilding(GameState &state, const City &city);
	// The target building has no solid part left (`0x5A86A`, spec 7): an alien takes a new target
	// when the building is destroyed and otherwise, unless on mission type 4, 25 times in 101;
	// with none left it gives up
	static void noBuildingPartLeft(GameState &state, Vehicle &v);
	static constexpr int OVERSPAWN_TYPE_INDEX = 33;
	// Accuracy (spec 7): the weapon's spread (the data's accuracy field), x 75 / 85 / 115 % for a
	// stopped / slow / fast firer, x 7 at a cloaked target, then x (100 - b) / 100 for the
	// targeting modules' bonus b (decision 2: the way the equipment screen shows, not the
	// original's inverted factor)
	static int spread(const Vehicle &firer, const VEquipmentType &weapon, bool targetCloaked);
	// Stasis lasts 36 original ticks; a new hit starts it again (spec 7)
	static constexpr unsigned STASIS_TICKS = fromOriginalTicks(36);
	// Cloak: off for 18 original ticks after firing, 9 after point defence (spec 7)
	static constexpr unsigned DECLOAK_TICKS = fromOriginalTicks(18);
	static constexpr unsigned DECLOAK_TICKS_POINT_DEFENCE = fromOriginalTicks(9);
	// Point defence (spec 7, `0x59530`), at each decision out in the city: the nearest guided
	// missile in flight whose firer still exists and is hostile (decision 2: the original's test
	// picks allied firers, so its point defence never fires at an enemy)
	static void choosePointDefenceTarget(GameState &state, Vehicle &v);
	// A point-defence weapon fires at that missile (`0x5B2C0`): aim half the flight time ahead
	// along the missile's motion; range, line of fire and arc as for other weapons
	static bool firePointDefence(GameState &state, Vehicle &v, const sp<VEquipment> &weapon);
	// The coarse scatter of point defence (`0x58400`), on scaled city positions (the original's
	// fine units: 1/32 tile horizontally, 1/16 vertically)
	static void pointDefenceScatter(GameState &state, int spread, Vec3<float> from,
	                                Vec3<float> &target);
	// Ammunition (spec 7): a weapon with rounds left, or one that uses none
	static bool hasAmmunition(const VEquipment &weapon);
	// At each fire step: an organisation vehicle (not X-COM's or the aliens') whose profile chases
	// and that has no weapon with ammunition switches to Evasive
	static void checkUnarmedChaser(GameState &state, Vehicle &v);
	// A shot emptied a weapon: an organisation vehicle with every weapon dry goes to a random
	// building of its own with Evasive, or drops its orders when it has none
	static void weaponRanDry(GameState &state, Vehicle &v);
	static constexpr const char *STASIS_BOMB_LAUNCHER = "VEQUIPMENTTYPE_STASIS_BOMB_LAUNCHER";

	// Retreat (spec 8): below the retreat threshold and above the crash threshold the vehicle gives
	// up; X-COM craft in the human city are ordered home with a "returning to base" message
	static void retreatCheck(GameState &state, Vehicle &v);
	// An X-COM craft's attack order ended because its target went down, was destroyed or left
	// the city (`0x582C0`, `0x581D0`, doc/vehicle-ai-spec.md section 12): in the human city with
	// no alien vehicle there at or above its crash threshold it goes home, otherwise the order
	// becomes a location order on its goal, the tile where the target last was
	static void attackOrderEnded(GameState &state, Vehicle &v, Vec3<int> goal);
	// A vehicle going down: every vehicle that has it as current target drops it (`0x582C0`)
	static void dropAsTarget(GameState &state, const Vehicle &target);
	// Any alien vehicle in the human city at or above its crash threshold (`0x58390`)
	static bool aliensLeftInHumanCity(GameState &state);
	// The give-up goal (spec 5 rule 1, spec 8): aliens giving up head for the nearest gate (true:
	// that is the movement goal); organisations whose legs ran out go home (Evasive)
	static bool giveUpGoal(GameState &state, Vehicle &v);
	// A flyer on a building mission (OpenApoc's AttackBuilding, the original's mission type 1)
	// reached the end of its route (`0x3AC90`): counts a leg for aliens and organisation raiders,
	// not for X-COM, escorts or profiles of mission type 2, 3, 5; an alien gives up at zero
	static void arrived(GameState &state, Vehicle &v);
	// The same with the original's mission type given (the default flight is mission type 0)
	static void arrived(GameState &state, Vehicle &v, int missionType);
	// The default flight's next point (`0x3BA20`, spec 8): the position +- the wave slot's radius,
	// up to 10 tries, kept to its area (edge, ring or centre), else a random point of that area; in
	// the alien city any point from -10 to 100. In OpenApoc's map coordinates.
	static Vec2<int> defaultFlightPoint(GameState &state, const Vehicle &v);
	// OpenApoc's city map is the original's 100 x 100 x 10 map at this offset (x, y and z)
	static constexpr int ORIGINAL_MAP_OFFSET_XY = 20;
	static constexpr int ORIGINAL_MAP_OFFSET_Z = 1;
	// The next point of a building attack (`0x3B670`): 0-4 tiles outside the building's footprint
	// on each axis, inside the map
	static bool buildingWaypoint(GameState &state, const Building &building, Vec2<int> &point);
	// Emergency teleport (spec 8): more than 15% of the health lost since the last decision, above
	// the crash threshold, with a teleporter: up to 10 tries of a free spot +-25 tiles away at
	// height 1-9
	static bool emergencyTeleport(GameState &state, Vehicle &v);
	// An organisation vehicle goes to a random building of its own it can enter, with profile 0
	// (`0x92460`); with no building at all it drops its orders. False when it found none to enter.
	static bool sendHome(GameState &state, Vehicle &v);

	// Building defence (spec 10, `0x5C520`): a building hit by a hostile launches, for each
	// vehicle type its owner has parked, (count + buildings - 1) / buildings flyers, at most 5,
	// with profile 6, out to a point around the building and back into it. Never for X-COM. An
	// organisation keeps at most 10 vehicles out (Megapol 20).
	static void defendBuilding(GameState &state, StateRef<Building> building,
	                           StateRef<Organisation> attacker);
	// An organisation's vehicle raid on a building (raid kind 6, `0x92EF5`): up to 2 armed flyers,
	// of the first type it has more than one of parked, each with 10 legs. Returns the first sent.
	static StateRef<Vehicle> raidBuilding(GameState &state, StateRef<Organisation> org,
	                                      StateRef<Building> target);
	static constexpr int RAID_LEGS = 10;

	// A parked armed flyer of an organisation that picked a target takes off, ordered back to the
	// same building (spec 4)
	static void scramble(GameState &state, Vehicle &v);

	// A weapon of `attacker` was fired at `target`: the target remembers it (spec 7)
	static void recordShot(GameState &state, Vehicle &target, Vehicle &attacker);
	// Damage to the health, for the emergency teleport (spec 8)
	static void recordDamage(Vehicle &v, int damage);
	// `v` was fired at by a vehicle of the type with this AI index within the memory
	static bool firedAtByType(const Vehicle &v, int aiTypeIndex);
	// A vehicle is gone: forget it wherever it is remembered
	static void forget(GameState &state, const UString &vehicleId);

	// Walkers (the Overspawn, spec 11). Where one may stand (`0x41DC0`): an empty tile above a
	// tile walkable onto, a tile walkable into, or a solid tile (walk none or a value) above a
	// value-0 tile walkable onto (a building's ground floor); outside the original's map only at
	// its level 1. In OpenApoc's map coordinates.
	static bool walkerMayStand(TileMap &map, Vec3<int> position);
	// The first solid scenery (walk none; lowest z, then y, then x) in the box between two tiles,
	// the walker's height (3 tiles) included (`0x41580`); null when the way is clear
	static sp<Scenery> walkerObstacle(TileMap &map, Vec3<int> from, Vec3<int> to);
	// The walker's smash lands on `scenery` (`0x41580`): destroyed as a hit destroys scenery, an
	// alien attack on its building, an explosion at the tile
	static void walkerSmash(GameState &state, Vehicle &v, sp<Scenery> scenery);
	static constexpr int WALKER_HEIGHT = 3;
	// Original ticks a walker holds still when it starts smashing; frames of a smash
	static constexpr int WALKER_SMASH_HOLD = 12;
	static constexpr int WALKER_SMASH_FRAMES = 6;

	// Overspawn waves (spec 11). A free spot for the Overspawn (`0x711A0`): an empty tile above a
	// general, value-0 tile walkable onto, or a general, value-0 tile walkable into that is not a
	// hill; outside the original's map only at its level 1
	static bool overspawnFreeSpot(TileMap &map, Vec3<int> position);
	// The wave UFO's goal (`0x70F00`): from a random column a square spiral outwards, each column
	// from the original's level 9 down to the first free spot, unless something is in the way
	// first; the goal is 3 + the UFO's height above that spot. False when none was found.
	static bool overspawnLandingSpot(GameState &state, const Vehicle &ufo, Vec3<int> &goal);
	// The UFO deploys the Overspawn (`0x70D50`) on the first free spot below it, from 3 + its
	// height down; it walks to a building's spots. Null when there was no spot, or no building
	// for it (then it is removed at once).
	static sp<Vehicle> deployOverspawn(GameState &state, Vehicle &ufo);
	// The Overspawn's building (`0x70AD0`): from a random building on, the first one whose owner
	// the aliens are not allied with and have not taken over, and that is not destroyed
	static StateRef<Building> overspawnBuilding(GameState &state, const Vehicle &v);
	// The Overspawn's next spot (`0x3B7C0`): up to 15 random columns of its building, each at the
	// lowest tile where it may stand, while part of the building stands above it; after 15
	// failures a new building. False when no building is left (it is then removed); true with no
	// building when every building picked this time failed.
	static bool overspawnSpot(GameState &state, Vehicle &v, StateRef<Building> &building,
	                          Vec3<int> &spot);
	static constexpr int OVERSPAWN_SPOT_TRIES = 15;
	// Original ticks the wave's UFO holds over its spot before deploying
	static constexpr int OVERSPAWN_DROP_HOLD = 36;
	static constexpr const char *OVERSPAWN_TYPE_ID = "VEHICLETYPE_OVERSPAWN";
};

} // namespace OpenApoc
