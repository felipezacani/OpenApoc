// A city tile is destroyed when the damage reaches its constitution, and constitution 255 never
// breaks; a road vehicle off the road is destroyed (doc/city-rules-spec.md 14)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/scenery.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/scenerytiletype.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/shared/organisation.h"
#include "game/state/tilemap/tilemap.h"
#include "game/state/tilemap/tileobject_vehicle.h"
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

// Tiles of a non-road, non-pad type with a damaged form, above ground
std::vector<sp<Scenery>> pickTiles(GameState &state, int count)
{
	std::vector<sp<Scenery>> tiles;
	for (auto &s : state.current_city->scenery)
	{
		if (s->tileObject && !s->type->isLandingPad &&
		    s->type->tile_type == SceneryTileType::TileType::General && s->initialPosition.z > 1 &&
		    !s->damaged)
		{
			tiles.push_back(s);
			if ((int)tiles.size() == count)
			{
				break;
			}
		}
	}
	return tiles;
}

void checkThreshold()
{
	auto state = prepare();
	// Power 1 does 0 or 1 damage: a tile of constitution 1 breaks only when the damage equals it
	auto tiles = pickTiles(*state, 40);
	check(tiles.size() == 40, "enough tiles");
	int destroyed = 0;
	for (auto &t : tiles)
	{
		t->type->constitution = 1;
		t->applyDamage(*state, 1, state->getAliens(), false);
		if (!t->tileObject || t->damaged || t->falling)
		{
			destroyed++;
		}
	}
	check(destroyed > 0, "damage equal to the constitution destroys the tile");
}

void checkUnbreakable()
{
	auto state = prepare();
	auto tiles = pickTiles(*state, 10);
	for (auto &t : tiles)
	{
		t->type->constitution = 255;
		t->applyDamage(*state, 10000, state->getAliens(), false);
		check(t->tileObject && !t->damaged && !t->falling, "constitution 255 never breaks");
	}
}

// Landing pads break like any tile (the human city's have constitution 30)
void checkLandingPads()
{
	auto state = prepare();
	sp<Scenery> pad;
	for (auto &s : state->current_city->scenery)
	{
		if (s->tileObject && s->type->isLandingPad && !s->damaged && s->building)
		{
			pad = s;
			break;
		}
	}
	check((bool)pad, "a landing pad");
	if (!pad)
	{
		return;
	}
	check(pad->type->constitution == 30, "a pad's constitution is 30");
	auto building = pad->building;
	pad->applyDamage(*state, 1000, state->getAliens(), false);
	check(!pad->tileObject || pad->damaged || pad->falling, "a landing pad can be destroyed");
	check(!building->hasIntactLandingPad() || building->landingPadLocations.size() > 1,
	      "a building whose only pad is gone has no landing pad");
}

// A road vehicle whose tile is not a road tile is destroyed (doc/city-rules-spec.md 14)
void checkOffRoad()
{
	auto state = prepare();
	state->fillOrgStartingProperty();
	// Let the traffic start
	for (int i = 0; i < 144 * 60 / 4; i++)
	{
		state->update(4);
	}
	std::vector<sp<Vehicle>> cars;
	for (auto &v : state->vehicles)
	{
		auto &veh = *v.second;
		if (veh.type->type == VehicleType::Type::Road && veh.tileObject && !veh.currentBuilding &&
		    !veh.crashed && !veh.falling && !veh.isDead())
		{
			cars.push_back(v.second);
		}
	}
	check(cars.size() >= 2, "two cars on the road");
	if (cars.size() < 2)
	{
		return;
	}
	StateRef<SceneryTileType> general;
	for (auto &s : state->current_city->scenery)
	{
		if (s->type->tile_type == SceneryTileType::TileType::General)
		{
			general = s->type;
			break;
		}
	}
	auto road = cars[0]->tileObject->getOwningTile()->presentScenery;
	check(road && road->type->tile_type == SceneryTileType::TileType::Road, "the car is on a road");
	road->type = general;
	cars[0]->update(*state, 1);
	check(cars[0]->isDead(), "a car on a tile that is not a road is destroyed");
	if (cars[1]->tileObject->getOwningTile()->presentScenery != road)
	{
		cars[1]->update(*state, 1);
		check(!cars[1]->isDead(), "a car on a road is not");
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
	commonName = config().getString("common");
	gamestateName = config().getString("gamestate");
	if (commonName.empty() || gamestateName.empty())
	{
		std::cerr << "Must provide common gamestate and gamestate\n";
		config().showHelp();
		return EXIT_FAILURE;
	}

	Framework fw("OpenApoc", false);

	checkThreshold();
	checkUnbreakable();
	checkOffRoad();
	checkLandingPads();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_tile_damage passed");
	return EXIT_SUCCESS;
}
