// OpenApoc's city extras that the original does not have are options, off by default
// (doc/city-rules-spec.md 13)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/scenery.h"
#include "game/state/city/vehicle.h"
#include "game/state/city/vehiclemission.h"
#include "game/state/city/vequipment.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/scenerytiletype.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/rules/city/vequipmenttype.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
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

// The original never repairs the city
void checkRepair()
{
	auto state = prepare();
	check(!config().getBool("OpenApoc.NewFeature.NightlySceneryRepair"),
	      "nightly repair is off by default");
	sp<Scenery> tile;
	for (auto &s : state->current_city->scenery)
	{
		if (s->tileObject && s->building && s->type->damagedTile &&
		    s->type->tile_type == SceneryTileType::TileType::General && s->initialPosition.z > 1)
		{
			tile = s;
			break;
		}
	}
	check((bool)tile, "a tile with a damaged form");
	if (!tile)
	{
		return;
	}
	tile->die(*state, false);
	check(tile->damaged, "the tile is damaged");
	state->current_city->dailyLoop(*state);
	check(tile->damaged, "nothing repairs it overnight");
	config().set("OpenApoc.NewFeature.NightlySceneryRepair", true);
	tile->building->owner->balance = 1000000;
	state->current_city->dailyLoop(*state);
	check(!tile->damaged, "the option repairs it overnight");
	config().set("OpenApoc.NewFeature.NightlySceneryRepair", false);
}

// Rescue craft towing crashed craft home is an OpenApoc extra
void checkTowing()
{
	auto state = prepare();
	check(!config().getBool("OpenApoc.NewFeature.RescueWreckTowing"), "towing is off by default");
	auto base = state->current_base;
	auto pad =
	    Vec3<float>{*base->building->landingPadLocations.begin()} + Vec3<float>{0.5f, 0.5f, 2.5f};
	auto hawk = state->current_city->placeVehicle(
	    *state, {state.get(), "VEHICLETYPE_HAWK_AIR_WARRIOR"}, state->getPlayer(), pad, 0.0f);
	for (auto &a : state->agents)
	{
		if (a.second->owner == state->getPlayer() &&
		    a.second->type->role == AgentType::Role::Soldier)
		{
			hawk->currentAgents.insert({state.get(), a.first});
			break;
		}
	}
	auto police =
	    state->current_city->placeVehicle(*state, {state.get(), "VEHICLETYPE_POLICE_HOVERCAR"},
	                                      {state.get(), "ORG_MEGAPOL"}, pad, 0.0f);
	police->crashed = true;
	check(!VehicleMission::canRecoverVehicle(*state, *hawk, *police),
	      "no towing without the option");
	config().set("OpenApoc.NewFeature.RescueWreckTowing", true);
	check(VehicleMission::canRecoverVehicle(*state, *hawk, *police), "the option allows towing");
	config().set("OpenApoc.NewFeature.RescueWreckTowing", false);
}

// Switching a vehicle weapon off is an OpenApoc extra
void checkWeaponToggle()
{
	auto state = prepare();
	check(!config().getBool("OpenApoc.NewFeature.VehicleWeaponToggle"),
	      "the weapon toggle is off by default");
	auto hawk = state->current_city->placeVehicle(
	    *state, {state.get(), "VEHICLETYPE_HAWK_AIR_WARRIOR"}, state->getPlayer());
	sp<VEquipment> weapon;
	for (auto &e : hawk->equipment)
	{
		if (e->type->type == EquipmentSlotType::VehicleWeapon)
		{
			weapon = e;
			break;
		}
	}
	check((bool)weapon, "the Hawk has a weapon");
	if (!weapon)
	{
		return;
	}
	weapon->disabled = true;
	check(weapon->canFire(), "a weapon switched off still fires without the option");
	config().set("OpenApoc.NewFeature.VehicleWeaponToggle", true);
	check(!weapon->canFire(), "the option keeps it from firing");
	config().set("OpenApoc.NewFeature.VehicleWeaponToggle", false);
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

	checkRepair();
	checkTowing();
	checkWeaponToggle();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_city_extras passed");
	return EXIT_SUCCESS;
}
