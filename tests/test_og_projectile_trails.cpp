// Projectile trails: each sprite row starts with the trail length, the sprites follow
// (doc/extracted-data-spec.md section 3)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/image.h"
#include "framework/logger.h"
#include "game/state/gamestate.h"
#include "game/state/rules/aequipmenttype.h"
#include "game/state/rules/city/vequipmenttype.h"
#include <iostream>
#include <vector>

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

// Sprite numbers expected along the trail, -1 for a gap
void checkTrail(const UString &id, const std::list<sp<Image>> &sprites, int tailSize,
                const UString &folder, const std::vector<int> &expected)
{
	check(tailSize == (int)expected.size(),
	      format("{0}: trail length {1}, expected {2}", id, tailSize, expected.size()));
	check(sprites.size() == expected.size(),
	      format("{0}: {1} trail sprites, expected {2}", id, sprites.size(), expected.size()));
	int i = 0;
	for (auto &sprite : sprites)
	{
		if (i >= (int)expected.size())
		{
			break;
		}
		const UString want =
		    expected[i] < 0 ? "" : format("bulletsprites/{0}/{1:02}.png", folder, expected[i]);
		const UString got = sprite ? sprite->path : "";
		check(got == want,
		      format("{0}: sprite {1} is \"{2}\", expected \"{3}\"", id, i, got, want));
		i++;
	}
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
	const UString commonName = config().getString("common");
	const UString gamestateName = config().getString("gamestate");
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

	// Battle row 0: length 15
	{
		auto &e = state->agent_equipment["AEQUIPMENTTYPE_ALIEN_GAS_GRENADE"];
		checkTrail("AEQUIPMENTTYPE_ALIEN_GAS_GRENADE", e->projectile_sprites, e->tail_size,
		           "battle", {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, -1, 9, -1, -1, 9});
	}
	// Battle row 9: length 33, with two more sprites in the row that the original never draws
	{
		auto &e = state->agent_equipment["AEQUIPMENTTYPE_ENTROPY_POD"];
		checkTrail("AEQUIPMENTTYPE_ENTROPY_POD", e->projectile_sprites, e->tail_size, "battle",
		           {41, 41, 41, 46, 46, 46, 46, 46, 46, 46, 12, 13, 1,  2,  3,  4, 5,
		            6,  14, 7,  15, 8,  16, 9,  17, -1, 18, -1, 19, -1, 20, -1, 21});
	}
	// City row 2, with the weapon's length of 7
	{
		auto &e = state->vehicle_equipment["VEQUIPMENTTYPE_40MM_AUTO_CANNON"];
		checkTrail("VEQUIPMENTTYPE_40MM_AUTO_CANNON", e->projectile_sprites, e->tail_size, "city",
		           {9, 2, 3, 4, 5, -1, 6});
	}

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_projectile_trails passed");
	return EXIT_SUCCESS;
}
