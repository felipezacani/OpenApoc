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
void checkCone()
{
	check(BattleUnit::getDirectionSector(0, -10) == 0, "straight to -y is sector 0");
	check(BattleUnit::getDirectionSector(10, -10) == 2, "diagonal +x -y is 2");
	check(BattleUnit::getDirectionSector(10, 0) == 4, "+x is 4");
	check(BattleUnit::getDirectionSector(10, 10) == 6, "+x +y is 6");
	check(BattleUnit::getDirectionSector(0, 10) == 8, "+y is 8");
	check(BattleUnit::getDirectionSector(-10, 0) == 12, "-x is 12");
	check(BattleUnit::getDirectionSector(10, -5) == 3, "between +x and the diagonal is 3");
	const Vec3<float> at = {10.5f, 10.5f, 1.0f};
	// Facing +x: sectors 1..7 are seen
	check(BattleUnit::isInViewCone({1, 0}, at, {20.5f, 10.5f, 1.0f}), "straight ahead");
	check(BattleUnit::isInViewCone({1, 0}, at, {20.5f, 20.5f, 1.0f}), "45 degrees aside");
	check(BattleUnit::isInViewCone({1, 0}, at, {14.5f, 20.5f, 1.0f}), "sector 7 is in");
	check(!BattleUnit::isInViewCone({1, 0}, at, {10.5f, 20.5f, 1.0f}), "90 degrees aside is out");
	check(!BattleUnit::isInViewCone({1, 0}, at, {0.5f, 10.5f, 1.0f}), "behind is out");
	check(BattleUnit::isInViewCone({1, 0}, at, {11.5f, 10.5f, 9.0f}), "any elevation");
}

void checkEyes()
{
	check(BattleUnit::getEyeHeight(32, BodyState::Standing) == 25, "standing eye 4/5 of 32");
	check(BattleUnit::getEyeHeight(32, BodyState::Kneeling) == 14, "kneeling height 18/32");
	check(BattleUnit::getEyeHeight(32, BodyState::Prone) == 4, "prone height 6/32");
	check(BattleUnit::getSightDistanceFine({20, 10, 0}) == 50, "fine distance 2a + b");
}

} // namespace

int main(int, char **)
{
	checkDistance();
	checkCone();
	checkEyes();
	if (failures)
	{
		std::fprintf(stderr, "%d failure(s)\n", failures);
		return EXIT_FAILURE;
	}
	std::printf("test_og_vision: all passed\n");
	return EXIT_SUCCESS;
}
