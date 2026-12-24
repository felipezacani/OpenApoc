// Two deliberate differences from the original (doc/city-rules-spec.md 12): a hit that breaks a
// vehicle's shield passes only its excess, and a Dimension Shifter lets any craft through gates
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/city/vequipment.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/rules/city/vequipmenttype.h"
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

void checkShield()
{
	auto state = prepare();
	auto v = state->current_city->placeVehicle(*state, {state.get(), "VEHICLETYPE_POLICE_HOVERCAR"},
	                                           {state.get(), "ORG_MEGAPOL"});
	const int health = v->health;
	v->shield = 10;
	v->applyDamage(*state, 15, 0.0f);
	check(v->shield == 0, "the shield is used up");
	// The original would pass all 15
	check(v->health == health - 5, "only the excess reaches the health");
}

void checkShifter()
{
	auto state = prepare();
	auto valkyrie = state->current_city->placeVehicle(
	    *state, {state.get(), "VEHICLETYPE_VALKYRIE_INTERCEPTOR"}, state->getPlayer());
	check(!valkyrie->type->canEnterDimensionGate, "the Valkyrie type cannot pass gates");
	check(!valkyrie->hasDimensionShifter(), "a Valkyrie without a Shifter cannot pass");
	for (auto it = valkyrie->equipment.begin(); it != valkyrie->equipment.end();)
	{
		if ((*it)->type->type == EquipmentSlotType::VehicleGeneral)
		{
			it = valkyrie->equipment.erase(it);
		}
		else
		{
			++it;
		}
	}
	auto shifter = mksp<VEquipment>();
	shifter->type = {state.get(), "VEQUIPMENTTYPE_DIMENSION_SHIFTER"};
	valkyrie->equipment.push_back(shifter);
	check(valkyrie->hasDimensionShifter(), "a Valkyrie with a Shifter can pass");
	auto annihilator = state->current_city->placeVehicle(
	    *state, {state.get(), "VEHICLETYPE_ANNIHILATOR"}, state->getPlayer());
	check(annihilator->hasDimensionShifter(), "the Annihilator type passes on its own");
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

	checkShield();
	checkShifter();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_shield_shifter passed");
	return EXIT_SUCCESS;
}
