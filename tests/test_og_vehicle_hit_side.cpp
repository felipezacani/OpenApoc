// The armour side a hit on a vehicle meets is picked from the hit voxel in its model, as in the
// original, not from the projectile's direction (doc/extracted-data-spec.md section 8)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/shared/projectile.h"
#include "game/state/tilemap/collision.h"
#include "game/state/tilemap/tilemap.h"
#include "game/state/tilemap/tileobject_vehicle.h"
#include "library/strings_format.h"
#include "library/voxel.h"
#include <iostream>

using namespace OpenApoc;

namespace
{

bool failed = false;

void check(bool condition, const UString &what)
{
	if (!condition)
	{
		LogError("FAILED: {0}", what);
		failed = true;
	}
}

using D = VehicleType::ArmourDirection;

// The vehicle's voxel model, as the collision check sees it
class Model
{
  public:
	sp<Vehicle> v;
	Vec3<int> voxelSize;
	Vec3<int> origin; // the model's min point, in map voxels
	Vec3<int> size;   // in voxels

	Model(sp<Vehicle> vehicle) : v(vehicle)
	{
		voxelSize = v->tileObject->map.voxelMapSize;
		auto objPos = v->tileObject->getCenter() - v->tileObject->getVoxelOffset();
		objPos *= Vec3<float>{voxelSize};
		origin = Vec3<int>{objPos};
		size = v->type->size.at(v->type->getVoxelMapFacing(v->facing)) * voxelSize;
	}
	bool solid(Vec3<int> p) const
	{
		if (p.x < 0 || p.y < 0 || p.z < 0 || p.x >= size.x || p.y >= size.y || p.z >= size.z)
		{
			return false;
		}
		auto map = v->tileObject->getVoxelMap(p / voxelSize, false);
		return map && map->getBit(p % voxelSize);
	}
	Vec3<float> point(Vec3<int> p) const
	{
		return Vec3<float>{p + origin} / Vec3<float>{voxelSize};
	}
	// The first voxel of the model met going from `from` by `step`
	bool first(Vec3<int> from, Vec3<int> step, Vec3<int> &hit) const
	{
		for (auto p = from;
		     p.x >= -1 && p.y >= -1 && p.z >= -1 && p.x <= size.x && p.y <= size.y && p.z <= size.z;
		     p += step)
		{
			if (solid(p))
			{
				hit = p;
				return true;
			}
		}
		return false;
	}
};

const char *name(D side)
{
	switch (side)
	{
		case D::Front:
			return "front";
		case D::Rear:
			return "rear";
		case D::Left:
			return "left";
		case D::Right:
			return "right";
		case D::Top:
			return "top";
		case D::Bottom:
			return "bottom";
	}
	return "?";
}

void checkFaces(const Model &m, const std::map<UString, D> &expected, const UString &facing)
{
	// Middle of the model's height at its centre column
	const int cx = m.size.x / 2, cy = m.size.y / 2;
	int low = -1, high = -1;
	for (int z = 0; z < m.size.z; z++)
	{
		if (m.solid({cx, cy, z}))
		{
			low = low < 0 ? z : low;
			high = z;
		}
	}
	check(low >= 0, "the model has voxels at its centre");
	if (low < 0)
	{
		return;
	}
	const int cz = (low + high) / 2;
	const std::map<UString, std::pair<Vec3<int>, Vec3<int>>> rays = {
	    {"north", {{cx, -1, cz}, {0, 1, 0}}},        {"south", {{cx, m.size.y, cz}, {0, -1, 0}}},
	    {"east", {{m.size.x, cy, cz}, {-1, 0, 0}}},  {"west", {{-1, cy, cz}, {1, 0, 0}}},
	    {"above", {{cx, cy, m.size.z}, {0, 0, -1}}}, {"below", {{cx, cy, -1}, {0, 0, 1}}}};
	for (auto &[from, side] : expected)
	{
		auto &ray = rays.at(from);
		Vec3<int> hit;
		if (!m.first(ray.first, ray.second, hit))
		{
			check(false, format("facing {0}: a shot from {1} meets the model", facing, from));
			continue;
		}
		auto got = m.v->hitSide(m.point(hit));
		check(got == side, format("facing {0}: a hit from {1} meets the {2}, expected the {3}",
		                          facing, from, name(got), name(side)));
	}
}

} // namespace

int main(int argc, char **argv)
{
	config().addPositionalArgument("common", "Common gamestate to load");
	config().addPositionalArgument("gamestate", "Gamestate to load");
	if (config().parseOptions(argc, argv))
	{
		return EXIT_FAILURE;
	}
	const UString commonName = config().getString("common");
	const UString gamestateName = config().getString("gamestate");
	if (commonName.empty() || gamestateName.empty())
	{
		std::cerr << "Must provide common gamestate and gamestate\n";
		config().showHelp();
		return EXIT_FAILURE;
	}

	Framework fw("OpenApoc", false);

	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		return EXIT_FAILURE;
	}
	state->startGame();
	state->initState();
	state->current_city = {state.get(), "CITYMAP_HUMAN"};
	auto &city = state->current_city;

	// A Hawk (front 15, rear 5, sides and top 7, bottom 5), not the player's
	auto hawk = city->placeVehicle(*state, {state.get(), "VEHICLETYPE_HAWK_AIR_WARRIOR"},
	                               state->getAliens(), Vec3<float>{60.5f, 60.5f, 9.5f}, 0.0f);
	hawk->facing = 0.0f;
	checkFaces(Model(hawk),
	           {{"north", D::Front},
	            {"south", D::Rear},
	            {"east", D::Right},
	            {"west", D::Left},
	            {"above", D::Top},
	            {"below", D::Bottom}},
	           "north");
	hawk->facing = (float)M_PI / 2.0f;
	checkFaces(Model(hawk),
	           {{"north", D::Left},
	            {"south", D::Right},
	            {"east", D::Front},
	            {"west", D::Rear},
	            {"above", D::Top},
	            {"below", D::Bottom}},
	           "east");

	// A shot coming in at an angle (from the north-east) on the front of a craft facing north
	// meets the front armour: 15 stops every hit of a 10-damage weapon (5 to 15 after the
	// spread)
	hawk->facing = 0.0f;
	hawk->direction = VehicleType::Direction::N;
	Model m(hawk);
	Vec3<int> hit;
	if (!m.first({m.size.x / 2, -1, m.size.z / 2}, {0, 1, 0}, hit))
	{
		check(false, "a shot from the north meets the model");
	}
	else
	{
		const int health = hawk->health;
		for (int i = 0; i < 30; i++)
		{
			auto projectile = mksp<Projectile>();
			projectile->damage = 10;
			projectile->velocity = Vec3<float>{-1.0f, 1.0f, 0.0f};
			Collision c;
			c.obj = hawk->tileObject;
			c.projectile = projectile;
			c.position = m.point(hit);
			bool soundHandled = false;
			hawk->handleCollision(*state, c, soundHandled);
		}
		check(hawk->health == health,
		      format("hits at an angle on the front took {0} health", health - hawk->health));
	}

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_vehicle_hit_side passed");
	return EXIT_SUCCESS;
}
