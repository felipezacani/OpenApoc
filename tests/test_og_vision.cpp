// The original's sight distance (doc/battle-vision-spec.md)
#include "game/state/battle/battleunit.h"
#include "library/vec.h"
#include <cstdio>
#include <cstdlib>

using namespace OpenApoc;

namespace
{
int failures = 0;

void check(bool ok, const char *what)
{
	if (!ok)
	{
		std::fprintf(stderr, "FAIL: %s\n", what);
		failures++;
	}
}

void checkDistance()
{
	check(BattleUnit::getSightDistance({1, 0, 0}) == 48, "a tile across costs 48");
	check(BattleUnit::getSightDistance({0, -1, 0}) == 48, "in either direction");
	check(BattleUnit::getSightDistance({1, 1, 0}) == 72, "a diagonal tile costs 72");
	check(BattleUnit::getSightDistance({0, 0, 1}) == 80, "a level costs 80");
	check(BattleUnit::getSightDistance({2, 1, 0}) == 120, "two across and one aside");
	check(BattleUnit::getSightDistance({10, 0, 3}) == 600, "levels add half the smaller part");
	check(BattleUnit::getSightDistance({24, 0, 0}) < SIGHT_BUDGET, "24 tiles along an axis");
	check(BattleUnit::getSightDistance({25, 0, 0}) >= SIGHT_BUDGET, "but not 25");
	check(BattleUnit::getSightDistance({16, 16, 0}) < SIGHT_BUDGET, "16 tiles diagonally");
	check(BattleUnit::getSightDistance({17, 17, 0}) >= SIGHT_BUDGET, "but not 17");
	check(BattleUnit::getSightDistance({0, 0, 14}) < SIGHT_BUDGET, "14 levels up");
	check(BattleUnit::getSightDistance({0, 0, 15}) >= SIGHT_BUDGET, "but not 15");
}
} // namespace

int main(int, char **)
{
	checkDistance();
	if (failures)
	{
		std::fprintf(stderr, "%d failure(s)\n", failures);
		return EXIT_FAILURE;
	}
	std::printf("test_og_vision: all passed\n");
	return EXIT_SUCCESS;
}
