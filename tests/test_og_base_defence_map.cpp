// The original's base defence map: the bounding box of the base cells in use, with at most 36
// of them filled, and construction sites for facilities still being built
// (doc/battle-maps-spec.md section 7)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/facility.h"
#include "game/state/gamestate.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/rules/battle/battlemapsector.h"
#include "game/state/rules/city/facilitytype.h"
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

// Empties the base, then lays the given corridor cells and facilities
void layOut(GameState &state, StateRef<Base> base, const std::list<Vec2<int>> &corridors,
            const std::list<std::tuple<UString, Vec2<int>, int>> &facilities)
{
	for (int x = 0; x < Base::SIZE; x++)
		for (int y = 0; y < Base::SIZE; y++)
			base->corridors[x][y] = false;
	for (auto &c : corridors)
		base->corridors[c.x][c.y] = true;
	base->facilities.clear();
	for (auto &[type, pos, buildTime] : facilities)
	{
		auto f = mksp<Facility>(StateRef<FacilityType>{&state, type});
		f->pos = pos;
		f->buildTime = buildTime;
		base->facilities.push_back(f);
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
	state->startGame();
	state->initState();
	state->fillPlayerStartingProperty();

	StateRef<Base> base = {state.get(), state->player_bases.begin()->first};
	auto map = state->battle_maps["BATTLEMAP_37base"];
	auto sector = [&](const UString &id) { return map->sectors[id]; };
	std::vector<sp<BattleMapSector>> sec_map;
	Vec3<int> size;

	// A row of corridor x 1..6 at y 2 and a living quarters being built at (3, 3): a 6x2 map
	layOut(*state, base, {{1, 2}, {2, 2}, {3, 2}, {4, 2}, {5, 2}, {6, 2}},
	       {{"FACILITYTYPE_LIVING_QUARTERS", {3, 3}, 5}});
	map->generateBase(sec_map, size, *state, base->building);
	check(size == Vec3<int>{6, 2, 1}, format("corridor and one site: map {0}, expected 6x2", size));
	if (size == Vec3<int>{6, 2, 1})
	{
		check(sec_map[2 + 1 * 6] == sector("SEC49"),
		      "the facility being built is the 1x1 construction site");
		check(sec_map[0] && sec_map[5], "the corridor ends are filled");
	}

	// Every cell in use: the map stays 8x8, but only the first 6x6 cells are filled
	std::list<Vec2<int>> all;
	for (int x = 0; x < Base::SIZE; x++)
		for (int y = 0; y < Base::SIZE; y++)
			all.emplace_back(x, y);
	layOut(*state, base, all, {});
	map->generateBase(sec_map, size, *state, base->building);
	check(size == Vec3<int>{8, 8, 1}, format("full base: map {0}, expected 8x8", size));
	if (size == Vec3<int>{8, 8, 1})
	{
		int filled = 0;
		bool outside = false;
		for (int x = 0; x < 8; x++)
			for (int y = 0; y < 8; y++)
				if (sec_map[x + y * 8])
				{
					filled++;
					outside = outside || x >= 6 || y >= 6;
				}
		check(filled == 36 && !outside,
		      format("full base: {0} cells filled, expected the 6x6 nearest the origin", filled));
	}

	// A 2x2 facility being built is the 2x2 site
	layOut(*state, base, {{0, 0}, {1, 0}},
	       {{"FACILITYTYPE_ADVANCED_ALIEN_CONTAINMENT", {0, 1}, 3}});
	map->generateBase(sec_map, size, *state, base->building);
	check(size == Vec3<int>{2, 3, 1}, format("2x2 site: map {0}, expected 2x3", size));
	if (size == Vec3<int>{2, 3, 1})
	{
		check(sec_map[0 + 1 * 2] == sector("SEC50"), "a 2x2 facility being built is the 2x2 site");
	}

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_base_defence_map passed");
	return EXIT_SUCCESS;
}
