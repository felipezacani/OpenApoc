// City craft move at the original's speed: a tile step takes 1536 / (3 x speed) OpenApoc ticks
// (doc/city-rules-spec.md 8)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/city/vehiclemission.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/rules/city/vequipmenttype.h"
#include "game/state/shared/projectile.h"
#include "game/state/tilemap/tilemap.h"
#include "library/strings_format.h"
#include <cmath>
#include <glm/glm.hpp>
#include <glm/gtx/vector_angle.hpp>
#include <iostream>

using namespace OpenApoc;

namespace
{

UString commonName;
UString gamestateName;
bool failed = false;

void check(bool condition, const UString &what)
{
	if (!condition)
	{
		LogError("FAILED: {0}", what);
		failed = true;
	}
}

sp<GameState> prepare()
{
	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		exit(EXIT_FAILURE);
	}
	state->startGame();
	state->initState();
	state->fillPlayerStartingProperty();
	state->current_city = {state.get(), "CITYMAP_HUMAN"};
	return state;
}

// Tiles flown in one game second (144 ticks) towards a point 20 tiles away along `step`
float tilesInOneSecond(GameState &state, Vec3<int> start, Vec3<int> step)
{
	auto v = state.current_city->placeVehicle(state, {&state, "VEHICLETYPE_HAWK_AIR_WARRIOR"},
	                                          state.getPlayer(),
	                                          Vec3<float>{start} + Vec3<float>{0.5f, 0.5f, 0.5f});
	v->missions.clear();
	v->altitude = Vehicle::Altitude::Highest;
	v->setMission(state, VehicleMission::gotoLocation(state, *v, start + step * 25));
	// At top speed already (the ramp is its own test)
	v->currentSpeed = (int)v->getSpeed();
	v->wantedSpeed = 0;
	// Past its first step (the route is planned there)
	for (int i = 0; i < (int)TICKS_PER_SECOND; i++)
	{
		v->update(state, 1);
	}
	const auto from = v->position;
	for (int i = 0; i < (int)TICKS_PER_SECOND; i++)
	{
		v->update(state, 1);
	}
	const auto moved = v->position - from;
	LogInfo("Hawk speed {0}: moved {1}", v->getSpeed(), moved);
	return glm::length(Vec3<float>{moved.x, moved.y, 0.0f});
}

void checkSpeed()
{
	auto state = prepare();
	auto probe =
	    state->current_city->placeVehicle(*state, {state.get(), "VEHICLETYPE_HAWK_AIR_WARRIOR"},
	                                      state->getPlayer(), Vec3<float>{20.5f, 20.5f, 12.5f});
	const float top = probe->getSpeed();
	// Straight: speed / 128 tiles a game tick, 36 game ticks a second
	const float straight = tilesInOneSecond(*state, {30, 60, 12}, {1, 0, 0});
	const float expected = top * 36.0f / 128.0f;
	check(std::abs(straight - expected) < 0.2f,
	      format("straight: {0} tiles a second, the original {1}", straight, expected));
	// Diagonal: a step of 1.41 tiles takes 1536 / (2 x speed) ticks
	const float diagonal = tilesInOneSecond(*state, {30, 30, 12}, {1, 1, 0});
	const float expectedDiagonal = std::sqrt(2.0f) * top * 2.0f * 144.0f / 1536.0f;
	check(std::abs(diagonal - expectedDiagonal) < 0.2f,
	      format("diagonal: {0} tiles a second, the original {1}", diagonal, expectedDiagonal));
}

// A city projectile of speed S moves S / 2 fine units a game tick along its longest axis and lasts
// until its age passes its lifetime, a straight shot reaching lifetime / 2 fine units
void checkProjectile()
{
	auto state = prepare();
	StateRef<VEquipmentType> weapon;
	for (auto &t : state->vehicle_equipment)
	{
		if (t.second->type == EquipmentSlotType::VehicleWeapon && !t.second->guided &&
		    t.second->speed == 38 && t.second->ttl == 1600)
		{
			weapon = {state.get(), t.first};
			break;
		}
	}
	check((bool)weapon, "a weapon of speed 38 and lifetime 1600");
	if (!weapon)
	{
		return;
	}
	auto firer =
	    state->current_city->placeVehicle(*state, {state.get(), "VEHICLETYPE_HAWK_AIR_WARRIOR"},
	                                      state->getPlayer(), Vec3<float>{20.5f, 20.5f, 12.5f});
	auto shoot = [&](Vec3<float> from, Vec3<float> direction)
	{
		auto velocity = Projectile::cityVelocity(direction * VELOCITY_SCALE_CITY, weapon->speed);
		auto p = mksp<Projectile>(Projectile::Type::Beam, StateRef<Vehicle>{state.get(), firer},
		                          StateRef<Vehicle>{}, from + direction * 40.0f, from, velocity, 0,
		                          (float)weapon->ttl, weapon->damage, 0, 0, weapon->tail_size,
		                          weapon->projectile_sprites, weapon->impact_sfx,
		                          weapon->explosion_graphic);
		state->current_city->map->addObjectToMap(p);
		state->current_city->projectiles.insert(p);
		return p;
	};
	const Vec3<float> from = {50.5f, 50.5f, 12.5f};

	// Straight: 19 fine units a game tick (4 OpenApoc ticks)
	auto straight = shoot(from, {1.0f, 0.0f, 0.0f});
	for (int i = 0; i < 4; i++)
	{
		straight->update(*state, 1);
	}
	const float fine = (straight->position.x - from.x) * VELOCITY_SCALE_CITY.x;
	check(std::abs(fine - 19.0f) < 0.1f, format("straight: {0} fine units a game tick", fine));

	// Diagonal: 19 on each axis
	auto diagonal = shoot(from, {1.0f, 1.0f, 0.0f});
	for (int i = 0; i < 4; i++)
	{
		diagonal->update(*state, 1);
	}
	const auto moved = (diagonal->position - from) * VELOCITY_SCALE_CITY;
	check(std::abs(moved.x - 19.0f) < 0.1f && std::abs(moved.y - 19.0f) < 0.1f,
	      format("diagonal: {0} fine units a game tick", moved));

	// Reach: lifetime / 2 = 800 fine units (25 tiles) in about 4 x lifetime / S ticks
	auto shot = shoot(from, {-1.0f, 0.0f, 0.0f});
	int ticks = 0;
	auto last = shot->position;
	while (shot->tileObject && ticks < 2000)
	{
		last = shot->position;
		shot->update(*state, 1);
		ticks++;
	}
	const float reach = (from.x - last.x) * VELOCITY_SCALE_CITY.x;
	check(std::abs(reach - 800.0f) < 20.0f, format("reach {0} fine units", reach));
	check(std::abs(ticks - 168) <= 2, format("expires after {0} ticks", ticks));
}

// A guided city projectile turns about 8.1 x its turn rate degrees a game second
void checkTurn()
{
	auto state = prepare();
	auto firer =
	    state->current_city->placeVehicle(*state, {state.get(), "VEHICLETYPE_HAWK_AIR_WARRIOR"},
	                                      state->getPlayer(), Vec3<float>{20.5f, 20.5f, 12.5f});
	const Vec3<float> from = {50.5f, 30.5f, 12.5f};
	const Vec3<float> target = {50.5f, 135.5f, 12.5f};
	const Vec3<float> start = Projectile::cityVelocity({1.0f, 0.0f, 0.0f}, 16.0f);
	const int rate = 5;
	auto p = mksp<Projectile>(Projectile::Type::Missile, StateRef<Vehicle>{state.get(), firer},
	                          StateRef<Vehicle>{}, target, from, start, rate, 100000.0f, 1, 0, 0, 1,
	                          std::list<sp<Image>>{}, sp<Sample>{}, StateRef<DoodadType>{});
	state->current_city->map->addObjectToMap(p);
	state->current_city->projectiles.insert(p);
	for (int i = 0; i < (int)TICKS_PER_SECOND; i++)
	{
		p->update(*state, 1);
	}
	const float degrees =
	    glm::degrees(glm::angle(glm::normalize(start), glm::normalize(p->velocity)));
	check(std::abs(degrees - 8.1f * rate) < 1.0f,
	      format("turned {0} degrees in a game second at rate {1}", degrees, rate));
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
	commonName = config().getString("common");
	gamestateName = config().getString("gamestate");
	if (commonName.empty() || gamestateName.empty())
	{
		std::cerr << "Must provide common gamestate and gamestate\n";
		config().showHelp();
		return EXIT_FAILURE;
	}

	Framework fw("OpenApoc", false);

	checkSpeed();
	checkProjectile();
	checkTurn();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_vehicle_speed passed");
	return EXIT_SUCCESS;
}
