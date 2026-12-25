// The starting facilities placed as the original places them (doc/bases-spec.md 8)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/facility.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/facilitytype.h"
#include "library/strings_format.h"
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

sp<GameState> loadState()
{
	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		exit(EXIT_FAILURE);
	}
	state->startGame();
	state->initState();
	return state;
}

int countStartingFacilities(const GameState &state)
{
	int count = 0;
	for (auto &f : state.initial_facilities)
	{
		count += f.second;
	}
	return count;
}

// New games: every starting facility is placed, the Vehicle Repair Bay first, and no
// placement is undone and tried again
void checkNewGames()
{
	for (uint64_t seed = 1; seed <= 20; seed++)
	{
		auto state = loadState();
		state->rng.seed(seed);
		state->fillPlayerStartingProperty();
		auto &base = *state->player_bases.begin()->second;
		check((int)base.facilities.size() == 1 + countStartingFacilities(*state),
		      format("seed {0}: the lift and {1} starting facilities ({2})", seed,
		             countStartingFacilities(*state), base.facilities.size()));
		check(base.facilities.size() > 1 &&
		          base.facilities[1]->type.id == "FACILITYTYPE_VEHICLE_REPAIR_BAY",
		      format("seed {0}: the Vehicle Repair Bay is placed first", seed));
	}
}

// A bare base on the first base's building with only the given corridor tiles
sp<Base> bareBase(GameState &state, const std::vector<Vec2<int>> &tiles)
{
	auto base = mksp<Base>(state, state.player_bases.begin()->second->building);
	base->facilities.clear();
	base->corridors =
	    std::vector<std::vector<bool>>(Base::SIZE, std::vector<bool>(Base::SIZE, false));
	for (auto &t : tiles)
	{
		base->corridors[t.x][t.y] = true;
	}
	return base;
}

// The tile: the first free corridor tile right of a random column, from a random row down. With
// free tiles only at the two ends of the last row, the right one is taken 7 times in 8 (a
// uniform choice among free tiles would take each half the time)
void checkScan()
{
	auto state = loadState();
	state->fillPlayerStartingProperty();
	state->initial_facilities = {{"FACILITYTYPE_LIVING_QUARTERS", 1}};
	int right = 0;
	const int runs = 800;
	for (int i = 0; i < runs; i++)
	{
		auto base = bareBase(*state, {{0, 7}, {7, 7}});
		base->startingBase(*state);
		check(base->facilities.size() == 1, "one facility placed");
		if (base->facilities.size() == 1 && base->facilities[0]->pos == Vec2<int>{7, 7})
		{
			right++;
		}
	}
	check(right > runs * 80 / 100 && right < runs * 95 / 100,
	      format("the right end taken 7 times in 8 ({0} of {1})", right, runs));
}

// No room for the large facility: it is left out and the others are still placed
void checkNoRoom()
{
	auto state = loadState();
	state->fillPlayerStartingProperty();
	// A comb of one-tile corridors: no 2x2 space anywhere
	std::vector<Vec2<int>> tiles;
	for (int x = 0; x < Base::SIZE; x++)
	{
		tiles.push_back({x, 0});
		if (x % 2 == 0)
		{
			for (int y = 1; y < Base::SIZE; y++)
			{
				tiles.push_back({x, y});
			}
		}
	}
	auto base = bareBase(*state, tiles);
	base->startingBase(*state);
	bool repairBay = false;
	for (auto &f : base->facilities)
	{
		repairBay = repairBay || f->type.id == "FACILITYTYPE_VEHICLE_REPAIR_BAY";
	}
	check(!repairBay, "no room for the Vehicle Repair Bay: it is left out");
	check((int)base->facilities.size() == countStartingFacilities(*state) - 1,
	      format("the other starting facilities are placed ({0})", base->facilities.size()));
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

	checkNewGames();
	checkScan();
	// OpenApoc's old placement tried again for ever when the large facility had no room
	if (!failed)
	{
		checkNoRoom();
	}

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_starting_base passed");
	return EXIT_SUCCESS;
}
