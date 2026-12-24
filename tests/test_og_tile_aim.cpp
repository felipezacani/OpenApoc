// A shot at a tile aims at the map part's aim offset (doc/battle-rules-spec.md 5)
#include "framework/logger.h"
#include "game/state/battle/battleunit.h"
#include "game/state/rules/battle/battlemapparttype.h"
#include <cmath>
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

bool near(Vec3<float> a, Vec3<float> b)
{
	return std::abs(a.x - b.x) < 0.001f && std::abs(a.y - b.y) < 0.001f &&
	       std::abs(a.z - b.z) < 0.001f;
}

} // namespace

int main(int, char **)
{
	auto ground = mksp<BattleMapPartType>();
	ground->aimOffset = {11, 13, 1};
	auto feature = mksp<BattleMapPartType>();
	feature->aimOffset = {10, 11, 9};
	const Vec3<int> tile = {4, 5, 2};

	check(near(BattleUnit::getTileAimPosition(tile, ground, nullptr),
	           {4.0f + 11.0f / 24.0f, 5.0f + 13.0f / 24.0f, 2.0f + 1.0f / 40.0f}),
	      "a bare tile aims at its ground's offset");
	check(near(BattleUnit::getTileAimPosition(tile, ground, feature),
	           {4.0f + 10.0f / 24.0f, 5.0f + 11.0f / 24.0f, 2.0f + 9.0f / 40.0f}),
	      "a tile with a feature aims at the feature's offset");
	check(near(BattleUnit::getTileAimPosition(tile, nullptr, nullptr), {4.5f, 5.5f, 2.25f}),
	      "an empty tile aims at OpenApoc's ground point");
	return EXIT_SUCCESS;
}
