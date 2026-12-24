// The original's sector placement (doc/battle-maps-spec.md section 5): mandatory sectors largest
// first, a random origin first, then optional sectors at random; chunks may stay empty
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/gamestate.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/rules/battle/battlemapsector.h"
#include <cmath>
#include <iostream>

using namespace OpenApoc;

namespace
{

bool failed = false;

void check(bool condition, const UString &what)
{
	if (!condition)
	{
		LogError("FAILED: {0}", what);
		failed = true;
	}
}

void addSector(BattleMap &map, const UString &id, Vec3<int> size, int min, int max)
{
	auto s = mksp<BattleMapSector>();
	s->size = size;
	s->occurrence_min = min;
	s->occurrence_max = max;
	map.sectors[id] = s;
}

struct Layout
{
	std::map<UString, int> copies;
	std::map<UString, Vec3<int>> origin;
	int empty = 0;
};

Layout generate(const BattleMap &map, Vec3<int> size, GameState &state)
{
	std::vector<sp<BattleMapSector>> sec_map;
	map.generateOriginalMap(sec_map, size, state);
	Layout l;
	std::vector<bool> covered(size.x * size.y * size.z, false);
	for (int x = 0; x < size.x; x++)
		for (int y = 0; y < size.y; y++)
			for (int z = 0; z < size.z; z++)
			{
				auto s = sec_map[x + y * size.x + z * size.x * size.y];
				if (!s)
					continue;
				for (auto &e : map.sectors)
				{
					if (e.second == s)
					{
						l.copies[e.first]++;
						l.origin[e.first] = {x, y, z};
					}
				}
				for (int i = x; i < x + s->size.x; i++)
					for (int j = y; j < y + s->size.y; j++)
						for (int k = z; k < z + s->size.z; k++)
							covered[i + j * size.x + k * size.x * size.y] = true;
			}
	for (bool c : covered)
		l.empty += c ? 0 : 1;
	return l;
}

// The alien buildings' layout: one 2x2 and two 1x1 rooms, all mandatory, on a 3x3 map
void checkMandatoryAndGaps(GameState &state)
{
	BattleMap map;
	addSector(map, "SEC01", {2, 2, 1}, 1, 1);
	addSector(map, "SEC02", {1, 1, 1}, 1, 1);
	addSector(map, "SEC03", {1, 1, 1}, 1, 1);
	std::map<Vec3<int>, int> bigOrigins;
	const int tries = 2000;
	for (int i = 0; i < tries; i++)
	{
		auto l = generate(map, {3, 3, 1}, state);
		check(l.copies["SEC01"] == 1 && l.copies["SEC02"] == 1 && l.copies["SEC03"] == 1,
		      "every mandatory sector is placed once");
		check(l.empty == 3, format("three chunks stay empty, got {0}", l.empty));
		bigOrigins[l.origin["SEC01"]]++;
	}
	// The 2x2 room goes first, at a random origin: each of the four is as likely
	check(bigOrigins.size() == 4, "the 2x2 room can be in any corner");
	for (auto &o : bigOrigins)
	{
		check(std::abs(o.second - tries / 4) < tries / 20,
		      format("2x2 room at {0} in {1} of {2} maps", o.first, o.second, tries));
	}
}

// Largest first: with room for only one of them, the 2x2 room is the one placed
void checkLargestFirst(GameState &state)
{
	BattleMap map;
	addSector(map, "SEC01", {1, 1, 1}, 1, 1);
	addSector(map, "SEC02", {2, 2, 1}, 1, 1);
	for (int i = 0; i < 200; i++)
	{
		auto l = generate(map, {2, 2, 1}, state);
		check(l.copies["SEC02"] == 1 && l.copies["SEC01"] == 0,
		      "the 2x2 room is placed before the 1x1 one");
	}
	// A mandatory sector larger than the map is left out
	BattleMap tall;
	addSector(tall, "SEC01", {1, 1, 2}, 1, 1);
	addSector(tall, "SEC02", {1, 1, 1}, 1, 1);
	auto l = generate(tall, {2, 1, 1}, state);
	check(l.copies["SEC01"] == 0 && l.copies["SEC02"] == 1 && l.empty == 1,
	      "a mandatory sector too high for the map is skipped");
}

// Among equally large mandatory sectors each is as likely to come first
void checkEvenPick(GameState &state)
{
	BattleMap map;
	addSector(map, "SEC01", {1, 1, 1}, 1, 1);
	addSector(map, "SEC02", {1, 1, 1}, 1, 1);
	addSector(map, "SEC03", {1, 1, 1}, 1, 1);
	std::map<UString, int> first;
	const int tries = 3000;
	for (int i = 0; i < tries; i++)
	{
		auto l = generate(map, {1, 1, 1}, state);
		for (auto &c : l.copies)
			first[c.first] += c.second;
	}
	for (auto &f : first)
	{
		check(std::abs(f.second - tries / 3) < tries / 20,
		      format("{0} placed in {1} of {2} one-chunk maps", f.first, f.second, tries));
	}
}

// Optional sectors fill the map up to their copies, at random
void checkOptional(GameState &state)
{
	BattleMap map;
	addSector(map, "SEC01", {1, 1, 1}, 1, 1);
	addSector(map, "SEC02", {1, 1, 1}, 0, 2);
	addSector(map, "SEC03", {1, 2, 1}, 0, 1);
	for (int i = 0; i < 500; i++)
	{
		auto l = generate(map, {2, 2, 1}, state);
		check(l.copies["SEC01"] == 1, "the mandatory sector is placed");
		check(l.copies["SEC02"] <= 2 && l.copies["SEC03"] <= 1, "no more than the copies allowed");
		check(l.empty == 0 || (l.copies["SEC03"] == 0 && l.copies["SEC02"] == 2) ||
		          l.copies["SEC03"] == 1,
		      "optional sectors are placed while they fit");
	}
}

} // namespace

int main(int argc, char **argv)
{
	// The game state is not needed
	config().addPositionalArgument("common", "Common gamestate (unused)");
	config().addPositionalArgument("gamestate", "Gamestate (unused)");
	if (config().parseOptions(argc, argv))
	{
		return EXIT_FAILURE;
	}
	Framework fw("OpenApoc", false);
	GameState state;
	state.rng.seed(12345);

	checkMandatoryAndGaps(state);
	checkLargestFirst(state);
	checkEvenPick(state);
	checkOptional(state);

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_map_generator passed");
	return EXIT_SUCCESS;
}
