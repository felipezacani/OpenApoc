// Buying a building for a base: the original's price and refusals (doc/bases-spec.md, "Buying a
// base")
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/baselayout.h"
#include "game/state/rules/city/scenerytiletype.h"
#include "game/state/shared/organisation.h"
#include "library/strings_format.h"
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

	sp<Building> site;
	sp<Building> other;
	for (auto &b : state->current_city->buildings)
	{
		if (b->base_layout && b->owner == state->getGovernment() && !b->base)
		{
			// The price counts the columns of the 8x8 window that hold a basement tile
			const int price = Base::getPurchasePrice(*b);
			int x0 = std::max(b->bounds.p0.x, (b->bounds.p0.x + b->bounds.p1.x - 1) / 2 - 3);
			int y0 = std::max(b->bounds.p0.y, (b->bounds.p0.y + b->bounds.p1.y - 1) / 2 - 3);
			int columns = 0;
			for (int y = y0; y < std::min(b->bounds.p1.y, y0 + 8); y++)
			{
				for (int x = x0; x < std::min(b->bounds.p1.x, x0 + 8); x++)
				{
					bool basement = false;
					for (int z = 0; z < 10; z++)
					{
						auto it = b->city->initial_tiles.find({x, y, z});
						basement = basement ||
						           (it != b->city->initial_tiles.end() && it->second->basement);
					}
					columns += basement ? 1 : 0;
				}
			}
			LogInfo("{0}: {1} columns, price {2}", b->name, columns, price);
			check(price == columns * 2000, format("{0} price", b->name));
			check(price > 0 && price <= 64 * 2000, format("{0} price in range", b->name));
			if (!site)
			{
				site = b;
			}
		}
		else if (!b->base_layout && !other)
		{
			other = b;
		}
	}
	check(site != nullptr, "a building for sale");

	const int price = Base::getPurchasePrice(*site);
	state->getPlayer()->balance = price;
	check(Base::canPurchase(*state, *site) == Base::PurchaseError::NoMoney,
	      "a balance equal to the price is not enough");
	state->getPlayer()->balance = price + 1;
	check(Base::canPurchase(*state, *site) == Base::PurchaseError::NoError,
	      "a balance above the price buys it");
	check(Base::canPurchase(*state, *other) == Base::PurchaseError::NotForSale,
	      "a building not for sale is refused");

	// 16 bases already
	auto first = state->player_bases.begin()->second;
	for (int i = 0; state->player_bases.size() < Base::MAX_PLAYER_BASES; i++)
	{
		state->player_bases[format("BASE_EXTRA_{0}", i)] = first;
	}
	check(Base::canPurchase(*state, *site) == Base::PurchaseError::TooManyBases,
	      "a seventeenth base is refused");

	// A destroyed building is refused first
	site->originalStructure = site->currentStructure() * 10 + 1;
	check(Base::canPurchase(*state, *site) == Base::PurchaseError::Destroyed,
	      "a building below 10% intact is refused");

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_base_purchase passed");
	return EXIT_SUCCESS;
}
