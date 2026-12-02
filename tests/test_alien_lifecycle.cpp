// Checks OpenApoc's alien life cycle against doc/first-infestation-spec.md (behaviour of the
// original game, CD v1.0).

#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/city/vehiclemission.h"
#include "game/state/gamestate.h"
#include <iostream>

using namespace OpenApoc;

// Spec section 1: a new game starts with no aliens in any city building.
static bool test_no_aliens_at_game_start(sp<GameState> state)
{
	StateRef<City> city{state.get(), UString("CITYMAP_HUMAN")};
	for (auto &b : city->buildings)
	{
		if (b->hasAliens())
		{
			LogError("Building {0} has aliens at game start", b.id);
			return false;
		}
	}
	return true;
}

// Before any damage every building is fully intact.
static bool test_initial_part_count(sp<GameState> state)
{
	StateRef<City> city{state.get(), UString("CITYMAP_HUMAN")};
	for (auto &b : city->buildings)
	{
		if (b->initialPartCount != b->countActiveTiles())
		{
			LogError("Building {0}: {1} original parts but {2} standing in a new game", b.id,
			         b->initialPartCount, b->countActiveTiles());
			return false;
		}
		if (!b->isAtLeastTenPercentIntact())
		{
			LogError("Building {0} not intact in a new game", b.id);
			return false;
		}
	}
	return true;
}

// Spec section 4: any intact building whose centre is at 2 * max + min < 61 from the UFO.
static bool test_infiltration_target(sp<GameState> state)
{
	StateRef<City> city{state.get(), UString("CITYMAP_HUMAN")};
	auto ufo = mksp<Vehicle>();
	ufo->city = city;
	ufo->position = {50.5f, 70.5f, 9.0f};
	auto metric = [&](const StateRef<Building> &b)
	{
		const auto centre = (b->bounds.p0 + b->bounds.p1) / 2;
		const int dx = std::abs(centre.x - 50);
		const int dy = std::abs(centre.y - 70);
		return 2 * std::max(dx, dy) + std::min(dx, dy);
	};
	std::set<UString> candidates;
	for (auto &b : city->buildings)
	{
		if (metric(b) < 61)
		{
			candidates.insert(b.id);
		}
	}
	if (candidates.size() < 2)
	{
		LogError("Test position has too few candidate buildings ({0})", candidates.size());
		return false;
	}
	std::set<UString> picked;
	for (int i = 0; i < 2000; i++)
	{
		auto b = VehicleMission::pickInfiltrationTarget(*state, *ufo);
		if (!b)
		{
			LogError("No target picked although candidates exist");
			return false;
		}
		if (!candidates.count(b.id))
		{
			LogError("Picked {0} at distance {1}, outside the range", b.id, metric(b));
			return false;
		}
		picked.insert(b.id);
	}
	if (picked.size() != candidates.size())
	{
		LogError("Only {0} of {1} candidates were ever picked", picked.size(), candidates.size());
		return false;
	}
	return true;
}

int main(int argc, char **argv)
{
	config().addPositionalArgument("common", "Common gamestate to load");
	config().addPositionalArgument("gamestate", "Gamestate to load");
	if (config().parseOptions(argc, argv))
	{
		return EXIT_FAILURE;
	}
	auto gamestate_name = config().getString("gamestate");
	auto common_name = config().getString("common");
	if (common_name.empty() || gamestate_name.empty())
	{
		std::cerr << "Must provide common and gamestate\n";
		config().showHelp();
		return EXIT_FAILURE;
	}

	Framework fw("OpenApoc", false);

	auto state = mksp<GameState>();
	if (!state->loadGame(common_name) || !state->loadGame(gamestate_name))
	{
		LogError("Failed to load gamestate");
		return EXIT_FAILURE;
	}
	state->startGame();
	state->initState();

	struct NamedTest
	{
		const char *name;
		bool (*fn)(sp<GameState>);
	};
	const NamedTest tests[] = {
	    {"no aliens at game start", test_no_aliens_at_game_start},
	    {"initial part count", test_initial_part_count},
	    {"infiltration target", test_infiltration_target},
	};
	bool ok = true;
	for (auto &t : tests)
	{
		LogInfo("Testing {0}...", t.name);
		if (!t.fn(state))
		{
			LogError("FAILED: {0}", t.name);
			ok = false;
		}
	}
	if (!ok)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_alien_lifecycle success - all tests passed");
	return EXIT_SUCCESS;
}
