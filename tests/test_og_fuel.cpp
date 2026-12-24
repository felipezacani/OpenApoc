// Fuel as in the original (doc/city-rules-spec.md 1)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/city/vequipment.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/vammotype.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/rules/city/vequipmenttype.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
#include "library/strings_format.h"
#include <cstdio>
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

StateRef<Base> firstBase(GameState &state) { return {&state, state.player_bases.begin()->first}; }

// A Hawk with its standard fit, out in the city, its home the first base
sp<Vehicle> hawkOut(GameState &state)
{
	auto base = firstBase(state);
	auto v = state.current_city->placeVehicle(state, {&state, "VEHICLETYPE_HAWK_AIR_WARRIOR"},
	                                          state.getPlayer(), base->building);
	v->homeBuilding = base->building;
	auto pos = base->building->landingPadLocations.begin();
	v->leaveBuilding(state, Vec3<float>{*pos} + Vec3<float>{0.5f, 0.5f, 2.5f});
	v->missions.clear();
	return v;
}

void checkBurn()
{
	auto state = prepare();
	auto v = hawkOut(*state);
	auto engine = v->getEngine();
	check(engine != nullptr, "the Hawk has an engine");
	if (!engine)
	{
		return;
	}
	check(engine->ammo == engine->type->max_ammo * 1000,
	      "the tank holds 1000 x the engine's capacity");
	const int step = v->getWeight() / 50;
	check(v->getFuelStep() == step, "a step burns the weight / 50");
	LogInfo("Hawk weight {0}, tank {1}, step {2}", v->getWeight(), engine->ammo, step);

	// Burn until the craft turns home: about 12 hours for a Hawk
	int steps = 0;
	while (v->missions.empty() && steps < 1000)
	{
		v->burnFuel(*state);
		steps++;
	}
	check(engine->ammo <= step && engine->ammo > 0, "sent home with one step or less left");
	bool goingHome = false;
	for (auto &m : v->missions)
	{
		goingHome = goingHome || (m.type == VehicleMission::MissionType::GotoBuilding &&
		                          m.targetBuilding == v->homeBuilding);
	}
	check(goingHome, "low fuel sends the craft home");
	const int minutes = steps * 5;
	LogInfo("Hawk turned home after {0} minutes", minutes);
	check(minutes >= 11 * 60 && minutes <= 13 * 60, "a Hawk flies about 12 hours");

	// The launch is refused with one step or less left, and allowed with more
	v->enterBuilding(*state, v->homeBuilding);
	StateRef<Building> elsewhere;
	for (auto &b : state->current_city->buildings)
	{
		if (b != v->homeBuilding)
		{
			elsewhere = b;
			break;
		}
	}
	check(!v->setMission(*state, VehicleMission::gotoBuilding(*state, *v, elsewhere)),
	      "no launch with one step left");
	engine->ammo = step + 1;
	check(v->setMission(*state, VehicleMission::gotoBuilding(*state, *v, elsewhere)),
	      "launch with more than one step left");

	// Other owners never burn fuel
	auto police = state->current_city->placeVehicle(
	    *state, {state.get(), "VEHICLETYPE_POLICE_HOVERCAR"}, {state.get(), "ORG_MEGAPOL"},
	    firstBase(*state)->building);
	auto pos = firstBase(*state)->building->landingPadLocations.begin();
	police->leaveBuilding(*state, Vec3<float>{*pos} + Vec3<float>{0.5f, 0.5f, 2.5f});
	auto policeEngine = police->getEngine();
	if (policeEngine)
	{
		const int before = policeEngine->ammo;
		police->burnFuel(*state);
		check(policeEngine->ammo == before, "an organisation's craft burns no fuel");
	}
}

// Out of fuel: an explosion, the craft gone and everyone aboard killed
void checkOutOfFuel()
{
	auto state = prepare();
	auto v = hawkOut(*state);
	sp<Agent> agent;
	for (auto &a : state->agents)
	{
		if (a.second->owner == state->getPlayer() &&
		    a.second->type->role == AgentType::Role::Soldier)
		{
			agent = a.second;
			break;
		}
	}
	check((bool)agent, "a soldier");
	if (!agent)
	{
		return;
	}
	agent->enterVehicle(*state, {state.get(), v});
	v->getEngine()->ammo = 1;
	// The original's rule; falling or crashing instead is an OpenApoc extra
	config().set("OpenApoc.NewFeature.CrashingOutOfFuel", false);
	const auto doodads = state->current_city->doodads.size();
	v->burnFuel(*state);
	check(v->isDead(), "the craft is gone");
	check(agent->isDead(), "the agent aboard is killed");
	check(state->current_city->doodads.size() == doodads + 1, "an explosion");
}

void checkRefuel()
{
	auto state = prepare();
	auto base = firstBase(*state);
	auto v = state->current_city->placeVehicle(
	    *state, {state.get(), "VEHICLETYPE_HAWK_AIR_WARRIOR"}, state->getPlayer(), base->building);
	auto engine = v->getEngine();
	const auto fuelId = engine->type->ammo_type.id;
	engine->ammo = 500;
	base->inventoryVehicleAmmo[fuelId] = 3;
	engine->refuel(*state, base);
	check(engine->ammo == 1500, "a step adds one unit of stores, 1000 points");
	check(base->inventoryVehicleAmmo[fuelId] == 2, "a step takes one unit from the stores");
	engine->refuel(*state, base);
	engine->refuel(*state, base);
	check(engine->ammo == 3500 && base->inventoryVehicleAmmo[fuelId] == 0, "the stores run out");
	engine->refuel(*state, base);
	check(engine->ammo == 3500, "nothing to refuel from");
	check(v->fuelShortageReported, "the shortage is said once for the stay");

	// Full tank: the last step adds only what is missing
	base->inventoryVehicleAmmo[fuelId] = 5;
	engine->ammo = engine->getMaxAmmo() - 200;
	engine->refuel(*state, base);
	check(engine->ammo == engine->getMaxAmmo(), "the tank is filled to the top");
	check(base->inventoryVehicleAmmo[fuelId] == 4, "a part unit still takes a unit");

	// Units go back to the stores when the engine is taken out
	engine->ammo = 4999;
	check(engine->getAmmoStoreUnits() == 4, "4999 points make 4 units");
}

void checkOldSave()
{
	auto state = prepare();
	auto base = firstBase(*state);
	auto v = state->current_city->placeVehicle(
	    *state, {state.get(), "VEHICLETYPE_HAWK_AIR_WARRIOR"}, state->getPlayer(), base->building);
	auto engine = v->getEngine();
	state->fuelInPoints = false;
	engine->ammo = 7;
	const UString saveName = "test_og_fuel_old_save";
	check(state->saveGame(saveName), "saved");
	auto loaded = mksp<GameState>();
	check(loaded->loadGame(saveName), "loaded");
	std::remove(saveName.c_str());
	loaded->initState();
	auto loadedEngine = loaded->vehicles[v->getId(*state, v)]->getEngine();
	check(loaded->fuelInPoints, "the save is converted");
	check(loadedEngine->ammo == 7000, "old units become points");
}

// The player's starting craft leave with a full tank on the points scale
void checkStartingCraft()
{
	auto state = prepare();
	int craft = 0;
	for (auto &v : state->vehicles)
	{
		if (v.second->owner != state->getPlayer())
		{
			continue;
		}
		auto engine = v.second->getEngine();
		if (!engine || engine->type->max_ammo <= 0)
		{
			continue;
		}
		craft++;
		check(engine->ammo == engine->getMaxAmmo(), "a starting craft's tank is full");
		check(engine->ammo > v.second->getFuelStep(), "a starting craft can launch");
	}
	check(craft > 0, "the player starts with craft that use fuel");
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

	checkBurn();
	checkStartingCraft();
	checkOutOfFuel();
	checkRefuel();
	checkOldSave();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_fuel passed");
	return EXIT_SUCCESS;
}
