// Transfers: goods and specimens are refused while the transport company is hostile, and a
// transferred craft is sent to its new home whatever it is doing, as in the original
// (doc/bases-spec.md, "Transfers")
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/city/vehiclemission.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/baselayout.h"
#include "game/state/shared/organisation.h"
#include <iostream>

using namespace OpenApoc;

int main(int argc, char **argv)
{
	config().addPositionalArgument("common", "Common gamestate to load");
	config().addPositionalArgument("gamestate", "Gamestate to load");
	if (config().parseOptions(argc, argv))
	{
		return EXIT_FAILURE;
	}
	auto commonName = config().getString("common");
	auto gamestateName = config().getString("gamestate");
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
	state->fillPlayerStartingProperty();

	bool failed = false;
	auto check = [&failed](bool condition, const UString &what)
	{
		if (!condition)
		{
			LogError("FAILED: {0}", what);
			failed = true;
		}
	};

	// Transport company hostile or not
	auto player = state->getPlayer();
	check(!Base::getHostileTransportCompany(*state), "Transtellar starts friendly");
	for (auto &o : state->organisations)
	{
		if (o.second->providesTransportationServices)
		{
			o.second->current_relations[player] = -100.0f;
		}
	}
	check(!!Base::getHostileTransportCompany(*state), "a hostile Transtellar refuses goods");
	for (auto &o : state->organisations)
	{
		if (o.second->providesTransportationServices)
		{
			o.second->current_relations[player] = 0.0f;
		}
	}

	// A second base
	auto firstBase = state->player_bases.begin()->second;
	sp<Building> site;
	sp<Building> elsewhere;
	for (auto &b : state->current_city->buildings)
	{
		if (!site && b->base_layout && !b->base && b->owner == state->getGovernment())
		{
			site = b;
		}
		else if (!elsewhere && !b->base_layout)
		{
			elsewhere = b;
		}
	}
	auto secondBase = mksp<Base>(*state, StateRef<Building>{state.get(), site});
	state->player_bases["BASE_TEST_SECOND"] = secondBase;
	site->base = {state.get(), secondBase};
	site->owner = player;

	// A craft of the first base that is away, parked in another building
	StateRef<Vehicle> craft;
	for (auto &v : state->vehicles)
	{
		if (v.second->owner == player && v.second->homeBuilding == firstBase->building)
		{
			craft = {state.get(), v.first};
			break;
		}
	}
	check(!!craft, "a craft at the first base");
	if (!craft)
	{
		return EXIT_FAILURE;
	}
	craft->currentBuilding = {state.get(), elsewhere};
	craft->missions.clear();
	secondBase->transferVehicle(*state, craft);
	check(craft->homeBuilding == secondBase->building, "the craft's home is the new base");
	bool sentHome = false;
	for (auto &m : craft->missions)
	{
		sentHome = sentHome || (m.type == VehicleMission::MissionType::GotoBuilding &&
		                        m.targetBuilding == secondBase->building);
	}
	check(sentHome, "a craft that is away is sent to its new home");

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_transfers passed");
	return EXIT_SUCCESS;
}
