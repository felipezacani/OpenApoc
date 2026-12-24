// Fall damage, as in the original (doc/battle-rules-spec.md 8)
#include "framework/logger.h"
#include "game/state/battle/battleunit.h"
#include <cstdlib>

using namespace OpenApoc;

namespace
{

void check(bool condition, const char *what)
{
	if (!condition)
	{
		LogError("FAILED: {0}", what);
		exit(EXIT_FAILURE);
	}
	LogInfo("ok: {0}", what);
}

} // namespace

int main(int, char **)
{
	check(BattleUnit::getFallDamage(0.5f) == 0, "half a level does nothing");
	check(BattleUnit::getFallDamage(1.0f) == 0, "a one-level fall does nothing");
	check(BattleUnit::getFallDamage(42.0f / 40.0f) == 1, "just over a level does at least 1");
	check(BattleUnit::getFallDamage(2.0f) == 20, "two levels do 20");
	check(BattleUnit::getFallDamage(3.0f) == 40, "three levels do 40");
	check(BattleUnit::getFallDamage(-1.0f) == 0, "landing higher does nothing");
	return EXIT_SUCCESS;
}
