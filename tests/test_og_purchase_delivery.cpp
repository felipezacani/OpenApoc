// Purchases leave from the seller's nearest factory (else its nearest building), in the seller's
// own Airtrans; a seller with no building takes no order and no money, as in the original
// (doc/bases-spec.md, "Deliveries")
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/aequipmenttype.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/shared/organisation.h"
#include "library/strings_format.h"
#include <iostream>
#include <limits>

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
	// The original's carriers: created at once
	config().set("OpenApoc.NewFeature.CallExistingFerry", false);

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

	auto base = state->player_bases.begin()->second;
	StateRef<Building> buyer = base->building;
	const auto centre = buyer->getOriginalCentre();

	// An item whose seller owns a factory
	StateRef<AEquipmentType> item;
	StateRef<Building> expected;
	for (auto &e : state->agent_equipment)
	{
		if (e.second->bioStorage || !e.second->manufacturer ||
		    e.second->manufacturer == state->getPlayer() || e.second->store_space <= 0)
		{
			continue;
		}
		StateRef<Building> nearest;
		int best = std::numeric_limits<int>::max();
		for (auto &b : e.second->manufacturer->buildings)
		{
			if (b->city != buyer->city || !b->isAlive() ||
			    b->function->name.find("Factory") == UString::npos ||
			    b->function.id == "BUILDINGFUNCTION_MAINTENANCE_FACTORY" ||
			    b->function.id == "BUILDINGFUNCTION_ORGANIC_FACTORY")
			{
				continue;
			}
			const auto d = b->getOriginalCentre() - centre;
			if (d.x * d.x + d.y * d.y < best)
			{
				best = d.x * d.x + d.y * d.y;
				nearest = b;
			}
		}
		if (nearest)
		{
			item = {state.get(), e.first};
			expected = nearest;
			break;
		}
	}
	check(!!item, "an item sold by an organisation with a factory");
	if (!item)
	{
		return EXIT_FAILURE;
	}
	auto seller = item->manufacturer;
	check(seller->getPurchaseBuilding(*state, buyer) == expected,
	      format("{0} delivers from its nearest factory {1}", seller->name, expected->name));

	// Buying puts the goods on the seller's own Airtrans at once
	const auto balance = state->getPlayer()->balance;
	check(seller->purchase(*state, buyer, item, 1), "the purchase goes ahead");
	expected->updateCargo(*state);
	bool carried = false;
	for (auto &v : state->vehicles)
	{
		if (v.second->currentBuilding == expected && !v.second->cargo.empty())
		{
			check(v.second->owner == seller, "the carrier belongs to the seller");
			check(v.second->type->provideFreightCargo, "the carrier is an Airtrans");
			carried = true;
		}
	}
	check(carried, "a carrier leaves with the goods");

	// A seller with no building takes no order
	state->getPlayer()->balance = balance;
	seller->buildings.clear();
	const auto stock = state->economy[item.id].currentStock;
	check(!seller->purchase(*state, buyer, item, 1), "no building, no purchase");
	check(state->getPlayer()->balance == balance, "nothing is paid");
	check(state->economy[item.id].currentStock == stock, "the market stock is kept");

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_purchase_delivery passed");
	return EXIT_SUCCESS;
}
