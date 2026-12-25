// Units are hit through the original's flat shapes from unitloft.dat, stood up over the height of
// the body in its stance (doc/extracted-data-spec.md, "Unit hit shapes")
#include "framework/configfile.h"
#include "framework/data.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/gamestate.h"
#include "game/state/rules/agenttype.h"
#include "library/strings_format.h"
#include "library/voxel.h"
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

sp<VoxelSlice> unitShape(int index)
{
	return fw().data->loadVoxelSlice(
	    format("LOFTEMPS:xcom3/tacdata/unitloft.dat:xcom3/tacdata/unitloft.tab:{0}", index));
}

int countBits(const VoxelSlice &slice)
{
	int n = 0;
	for (int y = 0; y < slice.getSize().y; y++)
	{
		for (int x = 0; x < slice.getSize().x; x++)
		{
			n += slice.getBit({x, y}) ? 1 : 0;
		}
	}
	return n;
}

// The body of a type in a stance and facing is the shape, centred on the footprint, in the
// slices from the feet up to the height (both included), and nothing above
void checkBody(GameState &state, const UString &bodyId, BodyState bodyState, Vec2<int> facing,
               int shapeIndex, int setVoxels, Vec3<int> footprint, int height)
{
	auto what = format("{0} state {1} facing {2}", bodyId, (int)bodyState, facing);
	auto it = state.agent_body_types.find(bodyId);
	if (it == state.agent_body_types.end())
	{
		check(false, "no body type " + what);
		return;
	}
	auto &body = *it->second;
	auto shape = unitShape(shapeIndex);
	if (!shape)
	{
		check(false, format("no unitloft shape {0}", shapeIndex));
		return;
	}
	check(countBits(*shape) == setVoxels,
	      format("unitloft shape {0} has {1} voxels", shapeIndex, setVoxels));
	auto size = body.size.at(bodyState).at(facing);
	check(size == footprint, format("{0}: footprint {1} (got {2})", what, footprint, size));
	if (size != footprint)
	{
		return;
	}
	auto &maps = body.voxelMaps.at(bodyState).at(facing);
	const int slices = height / 2 + 1;
	int perSlice = -1;
	for (int s = 0; s < size.z * 20; s++)
	{
		int n = 0;
		bool same = true;
		for (int cx = 0; cx < size.x; cx++)
		{
			for (int cy = 0; cy < size.y; cy++)
			{
				auto &map = maps.at((s / 20) * size.y * size.x + cy * size.x + cx);
				const Vec2<int> origin = {cx * 24 + (shape->getSize().x - size.x * 24) / 2,
				                          cy * 24 + (shape->getSize().y - size.y * 24) / 2};
				for (int y = 0; y < 24; y++)
				{
					for (int x = 0; x < 24; x++)
					{
						bool bit = map->getBit({x, y, s % 20});
						n += bit ? 1 : 0;
						if (s < slices && bit != shape->getBit(origin + Vec2<int>{x, y}))
						{
							same = false;
						}
					}
				}
			}
		}
		if (s < slices)
		{
			check(same, format("{0}: slice {1} is unitloft shape {2}", what, s, shapeIndex));
			perSlice = n;
		}
		else
		{
			check(n == 0, format("{0}: slice {1} above the height {2} is empty", what, s, height));
		}
	}
	check(perSlice == setVoxels,
	      format("{0}: {1} voxels a slice (got {2})", what, setVoxels, perSlice));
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
	auto commonName = config().getString("common");
	auto gamestateName = config().getString("gamestate");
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

	const UString human = "AGENTBODYTYPE_WALKING_HUMANOID";
	const Vec2<int> n = {0, -1}, ne = {1, -1}, e = {1, 0}, se = {1, 1}, s = {0, 1}, w = {-1, 0};
	// A soldier is a disc 13 wide, 32 high standing, 18 kneeling, 6 lying down
	for (auto facing : {n, e, se, w})
	{
		checkBody(*state, human, BodyState::Standing, facing, 5, 137, {1, 1, 1}, 32);
		checkBody(*state, human, BodyState::Kneeling, facing, 5, 137, {1, 1, 1}, 18);
	}
	// Lying down, the body lines up with its footprint: head north, north-east, east, south
	checkBody(*state, human, BodyState::Prone, n, 18, 350, {1, 2, 1}, 6);
	checkBody(*state, human, BodyState::Prone, ne, 11, 354, {2, 2, 1}, 6);
	checkBody(*state, human, BodyState::Prone, e, 12, 350, {2, 1, 1}, 6);
	checkBody(*state, human, BodyState::Prone, s, 14, 350, {1, 2, 1}, 6);
	checkBody(*state, "AGENTBODYTYPE_CIVILIAN", BodyState::Standing, s, 5, 137, {1, 1, 1}, 32);
	checkBody(*state, "AGENTBODYTYPE_GREY", BodyState::Standing, s, 5, 137, {1, 1, 1}, 24);
	checkBody(*state, "AGENTBODYTYPE_BRAINSUCKER", BodyState::Standing, e, 3, 61, {1, 1, 1}, 10);
	checkBody(*state, "AGENTBODYTYPE_POPPER", BodyState::Standing, e, 3, 61, {1, 1, 1}, 16);
	// A multiworm coiled is a disc, stretched it lies along its footprint
	checkBody(*state, "AGENTBODYTYPE_MULTIWORM", BodyState::Kneeling, e, 5, 137, {1, 1, 1}, 16);
	checkBody(*state, "AGENTBODYTYPE_MULTIWORM", BodyState::Prone, e, 12, 350, {2, 1, 1}, 16);
	// The large units are a solid disc over their four tiles, the same from every side
	for (auto facing : {n, ne, e, se, s, w})
	{
		checkBody(*state, "AGENTBODYTYPE_MEGASPAWN", BodyState::Standing, facing, 20, 1313,
		          {2, 2, 2}, 70);
		checkBody(*state, "AGENTBODYTYPE_PSIMORPH", BodyState::Flying, facing, 20, 1313, {2, 2, 2},
		          70);
	}
	checkBody(*state, "AGENTBODYTYPE_QUEENSPAWN", BodyState::Standing, s, 21, 1871, {2, 2, 2}, 70);

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("All unit shape checks passed");
	return EXIT_SUCCESS;
}
