// The base minimap marks only the cells of a base's building that hold a basement tile, as the
// original does (doc/extracted-data-spec.md section 10)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/image.h"
#include "framework/logger.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/gamestate.h"
#include "game/state/rules/city/baselayout.h"
#include "game/state/rules/city/scenerytiletype.h"
#include "game/ui/components/basegraphics.h"
#include <iostream>
#include <set>

using namespace OpenApoc;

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

	auto city = state->cities["CITYMAP_HUMAN"];
	std::set<Vec2<int>> basementCells;
	for (auto &pair : city->initial_tiles)
	{
		if (pair.second->basement)
			basementCells.insert({pair.first.x, pair.first.y});
	}

	bool failed = false;
	int buildingsChecked = 0, cellsWithout = 0;
	for (auto &building : city->buildings)
	{
		if (!building->base_layout)
			continue;
		buildingsChecked++;
		auto minimap = BaseGraphics::drawMinimap(state, *building);
		RGBImageLock l(minimap, ImageLockUse::Read);
		for (int y = building->bounds.p0.y; y < building->bounds.p1.y; y++)
		{
			for (int x = building->bounds.p0.x; x < building->bounds.p1.x; x++)
			{
				const bool basement = basementCells.find({x, y}) != basementCells.end();
				if (!basement)
					cellsWithout++;
				auto c = l.get({(unsigned)(x - 20), (unsigned)(y - 20)});
				const bool red = c.r == 255 && c.g == 0 && c.b == 0;
				if (red != basement)
				{
					LogError("FAILED: {0} cell {1},{2}: basement {3}, marked {4}", building.id, x,
					         y, basement, red);
					failed = true;
				}
			}
		}
	}
	if (buildingsChecked == 0 || cellsWithout == 0)
	{
		LogError("FAILED: no base building with cells outside its basement ({0} buildings)",
		         buildingsChecked);
		failed = true;
	}

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_base_minimap passed");
	return EXIT_SUCCESS;
}
