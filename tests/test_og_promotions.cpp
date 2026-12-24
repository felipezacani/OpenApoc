// Promotions after a battle, as in the original (doc/battle-end-spec.md section 9)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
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

// Ranks: 0 rookie .. 6 commander
std::vector<size_t> pick(const std::vector<std::pair<int, int>> &candidates,
                         std::vector<int> counts)
{
	return Battle::pickPromotions(candidates, counts);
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
	Framework fw("OpenApoc", false);

	// A rookie needs a score above 8
	check(pick({{8, 0}}, {10, 0, 0, 0, 0, 0, 0}).empty(), "a rookie with 8 stays");
	check(pick({{9, 0}}, {10, 0, 0, 0, 0, 0, 0}).size() == 1, "a rookie with 9 is promoted");

	// Squaddie: squaddies / (leaders + 1) + rookies > 4, with the original's integer division
	// 3 squaddies, 0 leaders, 2 rookies: 3 + 2 = 5 > 4
	check(pick({{6, 1}}, {2, 3, 0, 0, 0, 0, 0}).size() == 1, "squaddie promoted at 3/1 + 2");
	// 3 squaddies, 1 leader, 3 rookies: 3 / 2 + 3 = 4, not more than 4
	check(pick({{6, 1}}, {3, 3, 1, 0, 0, 0, 0}).empty(), "squaddie stays at 3/2 + 3");
	// 5 squaddies, 1 leader, 4 rookies: 5 / 2 + 4 = 6 promotes; (4 + 5) / 2 = 4 would not
	check(pick({{6, 1}}, {4, 5, 1, 0, 0, 0, 0}).size() == 1, "squaddie promoted at 5/2 + 4");

	// Squad leader -> sergeant needs leaders / (sergeants + 1) > 3
	check(pick({{6, 2}}, {0, 0, 3, 0, 0, 0, 0}).empty(), "leader stays at 3 / 1");
	check(pick({{6, 2}}, {0, 0, 4, 0, 0, 0, 0}).size() == 1, "leader promoted at 4 / 1");
	// Below a score of 5 nobody is promoted
	check(pick({{4, 2}}, {0, 0, 9, 0, 0, 0, 0}).empty(), "no promotion below a score of 5");
	// Colonel -> commander only while there is none, and the first one closes the door
	check(pick({{6, 5}, {6, 5}}, {0, 0, 0, 0, 0, 2, 0}).size() == 1, "only one new commander");

	// At most 7, best score first, then in order; the new rank's count rises
	std::vector<std::pair<int, int>> rookies;
	for (int i = 0; i < 10; i++)
	{
		rookies.push_back({9 + (i % 3), 0});
	}
	auto promoted = pick(rookies, {10, 0, 0, 0, 0, 0, 0});
	check(promoted.size() == 7, format("at most 7 promotions ({0})", promoted.size()));
	check(promoted.size() >= 4 && promoted[0] == 2 && promoted[1] == 5 && promoted[2] == 8 &&
	          promoted[3] == 1,
	      "the best scores go first, then the order of the units");
	// Each promotion to sergeant raises the sergeants' count: 8 leaders, 1 sergeant: 8 / 2 = 4
	// promotes the first; then 8 / 3 = 2 stops the second
	check(pick({{6, 2}, {6, 2}}, {0, 0, 8, 1, 0, 0, 0}).size() == 1,
	      "the count of the new rank rises with each promotion");

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_promotions success");
	return EXIT_SUCCESS;
}
