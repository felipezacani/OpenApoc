// Explosions and terrain damage as in the original (doc/explosions-and-hazards-spec.md 2 and 6)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battledoor.h"
#include "game/state/battle/battleexplosion.h"
#include "game/state/battle/battlehazard.h"
#include "game/state/battle/battlemappart.h"
#include "game/state/battle/battlescanner.h"
#include "game/state/battle/battleunit.h"
#include "game/state/gamestate.h"
#include "game/state/rules/battle/battlemapparttype.h"
#include "game/state/rules/battle/damage.h"
#include "game/state/tilemap/tilemap.h"
#include <iostream>

using namespace OpenApoc;

namespace
{

UString commonName;
UString gamestateName;
bool failed = false;

void check(bool condition, const UString &what)
{
	if (!condition)
	{
		LogError("FAILED: {0}", what);
		failed = true;
	}
}

void checkEqual(int value, int expected, const UString &what)
{
	check(value == expected, format("{0}: {1}, expected {2}", what, value, expected));
}

// The battle must go before the rest of the state
struct BattleState : public sp<GameState>
{
	BattleState(sp<GameState> s) : sp<GameState>(s) {}
	~BattleState()
	{
		if (*this)
		{
			(*this)->current_battle.reset();
		}
	}
};

BattleState prepare()
{
	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		exit(EXIT_FAILURE);
	}
	return state;
}

// A part type made up for the test
StateRef<BattleMapPartType> partType(GameState &state, const UString &name,
                                     BattleMapPartType::Type type, int constitution, int physical,
                                     int gas, int fire)
{
	auto t = mksp<BattleMapPartType>();
	t->type = type;
	t->constitution = constitution;
	t->block[DamageType::BlockType::Physical] = physical;
	t->block[DamageType::BlockType::Gas] = gas;
	t->block[DamageType::BlockType::Fire] = fire;
	t->block[DamageType::BlockType::Psionic] = 0;
	t->fire_resist = 255;
	t->fire_burn_time = 255;
	t->damageModifier = {&state, "DAMAGEMODIFIER_TERRAIN_1_"};
	UString id = format("{0}TEST_{1}", BattleMapPartType::getPrefix(), name);
	state.battleMapTiles[id] = t;
	return {&state, id};
}

// An empty battle of the given size with no map parts
void newBattle(GameState &state, Vec3<int> size)
{
	state.current_battle = mksp<Battle>();
	state.current_battle->size = size;
	state.current_battle->hazardModel = 1;
	state.current_battle->tileToLosBlock.assign(size.x * size.y * size.z, 0);
	state.current_battle->blockNeedsUpdate.assign(1, false);
	state.current_battle->initMap();
	BattleHazardMap::init(state);
}

sp<BattleMapPart> addPart(GameState &state, StateRef<BattleMapPartType> type, Vec3<int> tile)
{
	auto &b = *state.current_battle;
	auto mp = mksp<BattleMapPart>();
	mp->type = type;
	mp->position = Vec3<float>{tile.x + 0.5f, tile.y + 0.5f, (float)tile.z};
	b.map_parts.push_back(mp);
	b.map->addObjectToMap(mp);
	return mp;
}

const int HE = 4;

// Spec 2.3, 2.4: values in open space
void checkOpenSpace()
{
	auto state = prepare();
	newBattle(*state, {30, 30, 9});
	Vec3<int> c = {15, 15, 4};
	auto grid = BattleExplosionGrid::compute(*state, c, 100, 10, HE);
	checkEqual(grid.get(c), 100, "centre");
	checkEqual(grid.get(c + Vec3<int>{1, 0, 0}), 90, "straight step loses 16 x 10 / 16");
	checkEqual(grid.get(c + Vec3<int>{-2, 0, 0}), 80, "two straight steps");
	checkEqual(grid.get(c + Vec3<int>{1, 1, 0}), 87, "diagonal step loses 22 x 10 / 16");
	checkEqual(grid.get(c + Vec3<int>{0, 0, 1}), 84, "step up loses 26 x 10 / 16");
	checkEqual(grid.get(c + Vec3<int>{1, 0, 1}), 82, "up and straight in one move, 30 x 10 / 16");
	checkEqual(grid.get(c + Vec3<int>{9, 0, 0}), 10, "nine straight steps");
	checkEqual(grid.get(c + Vec3<int>{-10, 0, 0}), 0, "nothing left after ten");

	// Spec 2.1: depletion is raised to power / 10 + 1
	auto strong = BattleExplosionGrid::compute(*state, c, 200, 5, HE);
	checkEqual(strong.get(c + Vec3<int>{1, 0, 0}), 179, "depletion raised to 21");
	auto capped = BattleExplosionGrid::compute(*state, c, 300, 30, HE);
	checkEqual(capped.get(c), 255, "power capped at 255");

	// Spec 2.1: delay
	checkEqual(BattleExplosion::delayTicks(HE, 100, 10), (10 + 11) * TICKS_MULTIPLIER,
	           "explosive delay");
	checkEqual(BattleExplosion::delayTicks(HE, 90, 20), (4 + 11) * TICKS_MULTIPLIER,
	           "delay rounds down to an even number");
	checkEqual(BattleExplosion::delayTicks(1, 100, 10), TICKS_MULTIPLIER, "gas goes off at once");
}

// Spec 2.4: walls and features
void checkBlocks()
{
	auto state = prepare();
	newBattle(*state, {30, 30, 9});
	Vec3<int> c = {15, 15, 4};
	auto wall = partType(*state, "WALL", BattleMapPartType::Type::LeftWall, 255, 30, 40, 0);
	// At the map's edge only the ray to the tile behind the wall passes it
	Vec3<int> edge = {28, 15, 4};
	addPart(*state, wall, edge + Vec3<int>{1, 0, 0});
	auto grid = BattleExplosionGrid::compute(*state, edge, 100, 10, HE);
	checkEqual(grid.get(edge + Vec3<int>{1, 0, 0}), 60, "the wall takes 30");
	checkEqual(grid.get(edge + Vec3<int>{-1, 0, 0}), 90, "the other side is open");
	auto smoke = BattleExplosionGrid::compute(*state, edge, 100, 10, 0);
	checkEqual(smoke.get(edge + Vec3<int>{1, 0, 0}), 50, "smoke uses the wall's gas block of 40");

	// Every ray through a blocked tile takes the block again (spec 8.1): 60, 30, 0, then the
	// tile counts as not reached and starts over
	addPart(*state, wall, c + Vec3<int>{1, 0, 0});
	auto open = BattleExplosionGrid::compute(*state, c, 100, 10, HE);
	int v = open.get(c + Vec3<int>{1, 0, 0});
	check(v == 60 || v == 30 || v == 0, format("behind the wall 60, 30 or 0: {0}", v));

	// Explosive: a feature takes the full blast but shields what is behind it
	auto state2 = prepare();
	newBattle(*state2, {30, 30, 9});
	auto crate = partType(*state2, "CRATE", BattleMapPartType::Type::Feature, 255, 50, 50, 50);
	addPart(*state2, crate, c + Vec3<int>{0, 3, 0});
	auto he = BattleExplosionGrid::compute(*state2, c, 100, 10, HE);
	checkEqual(he.get(c + Vec3<int>{0, 3, 0}), 70, "the feature tile gets the full value");
	checkEqual(he.get(c + Vec3<int>{0, 4, 0}), 10, "behind it 50 less");
	auto inc = BattleExplosionGrid::compute(*state2, c, 100, 10, 2);
	checkEqual(inc.get(c + Vec3<int>{0, 3, 0}), 0,
	           "other kinds lose the feature on every ray through its tile (spec 8.1)");
	// At the map's edge no other ray passes the feature tile
	Vec3<int> yEdge = {15, 28, 4};
	addPart(*state2, crate, yEdge + Vec3<int>{0, 1, 0});
	auto incEdge = BattleExplosionGrid::compute(*state2, yEdge, 100, 10, 2);
	checkEqual(incEdge.get(yEdge + Vec3<int>{0, 1, 0}), 40,
	           "other kinds lose the feature in its own tile");

	// A feature of block 255 stops the ray
	auto bunker = partType(*state2, "BUNKER", BattleMapPartType::Type::Feature, 255, 255, 255, 255);
	addPart(*state2, bunker, c + Vec3<int>{-3, 0, 0});
	auto stopped = BattleExplosionGrid::compute(*state2, c, 100, 10, HE);
	checkEqual(stopped.get(c + Vec3<int>{-3, 0, 0}), 0, "block 255 stops the blast");
}

// Spec 2.4: a diagonal step costs the stronger wall of each side path, at most half each, and
// the +x +y case reads the left wall (spec 7.1)
void checkDiagonal()
{
	auto state = prepare();
	newBattle(*state, {30, 30, 9});
	// In the map's corner no other ray passes the diagonal tile
	Vec3<int> c = {28, 28, 4};
	auto left = partType(*state, "LEFT", BattleMapPartType::Type::LeftWall, 255, 20, 0, 0);
	auto right = partType(*state, "RIGHT", BattleMapPartType::Type::RightWall, 255, 30, 0, 0);
	// The left wall of the diagonal tile: the path through (x, y + 1) crosses it
	addPart(*state, left, c + Vec3<int>{1, 1, 0});
	auto grid = BattleExplosionGrid::compute(*state, c, 100, 10, HE);
	checkEqual(grid.get(c + Vec3<int>{1, 1, 0}), 67, "diagonal: 13 for the move, 20 for the wall");
	// A wall on each path: the sum of the two
	addPart(*state, right, c + Vec3<int>{1, 1, 0});
	auto both = BattleExplosionGrid::compute(*state, c, 100, 10, HE);
	checkEqual(both.get(c + Vec3<int>{1, 1, 0}), 37, "30 on one path and 20 on the other");
	// Each path takes at most half the power
	auto strongWall =
	    partType(*state, "STRONG_LEFT", BattleMapPartType::Type::LeftWall, 255, 200, 0, 0);
	addPart(*state, strongWall, c + Vec3<int>{1, 0, 0});
	auto capped = BattleExplosionGrid::compute(*state, c, 100, 10, HE);
	checkEqual(capped.get(c + Vec3<int>{1, 1, 0}), 24,
	           "the blocked path takes half of 87 (43), the other path its 20");
}

// Spec 2.5 and 6.1: explosive damage to map parts
void checkTerrainDamage()
{
	auto state = prepare();
	newBattle(*state, {30, 30, 9});
	Vec3<int> c = {15, 15, 4};
	auto floor = partType(*state, "FLOOR", BattleMapPartType::Type::Ground, 255, 0, 0, 0);
	auto weak = partType(*state, "WEAK", BattleMapPartType::Type::Feature, 60, 0, 0, 0);
	auto strong = partType(*state, "STRONG", BattleMapPartType::Type::Feature, 255, 0, 0, 0);
	auto stage2 = partType(*state, "STAGE2", BattleMapPartType::Type::Feature, 20, 0, 0, 0);
	auto stage1 = partType(*state, "STAGE1", BattleMapPartType::Type::Feature, 70, 0, 0, 0);
	stage1->damaged_map_part = stage2;
	for (int x = 10; x < 21; x++)
	{
		for (int y = 10; y < 21; y++)
		{
			addPart(*state, floor, {x, y, c.z});
		}
	}
	auto f1 = addPart(*state, weak, c + Vec3<int>{3, 0, 0});
	auto f2 = addPart(*state, strong, c + Vec3<int>{0, 1, 0});
	auto f3 = addPart(*state, stage1, c + Vec3<int>{-1, 0, 0});

	check(!f1->applyDamageDirect(*state, 59, true) && f1->isAlive(), "59 does not break 60");
	check(f1->applyDamageDirect(*state, 60, true) && !f1->isAlive(), "60 breaks 60");
	check(!f2->applyDamageDirect(*state, 300, true) && f2->isAlive(),
	      "constitution 255 is never damaged");
	check(f3->applyDamageDirect(*state, 89, true) && f3->isAlive() && f3->type == stage2,
	      "19 left over does not break the damaged stage of 20");
	auto f4 = addPart(*state, stage1, c + Vec3<int>{-2, 2, 0});
	check(f4->applyDamageDirect(*state, 90, true) && !f4->isAlive(),
	      "20 left over breaks the damaged stage of 20 in the same hit");

	// A blast breaks parts and leaves smoke where one broke
	auto f5 = addPart(*state, weak, c + Vec3<int>{0, -1, 0});
	auto explosion = mksp<BattleExplosion>(
	    c, StateRef<DamageType>(state.get(), "DAMAGETYPE_EXPLOSIVE"), 100, 10, true, nullptr);
	explosion->applyEffect(*state);
	check(!f5->isAlive(), "a blast of 90 breaks a part of 60");
	uint8_t h = BattleHazardMap::get(*state, c + Vec3<int>{0, -1, 0});
	check(BattleHazardMap::kind(h) == BattleHazard::KIND_SMOKE &&
	          BattleHazardMap::strength(h) == 15,
	      "smoke of 15 where the part broke");
	check(f2->isAlive(), "the 255 part is still there");
}

// Spec 2.5: gas blasts leave hazards above 24
void checkGasBlast()
{
	auto state = prepare();
	newBattle(*state, {30, 30, 9});
	Vec3<int> c = {15, 15, 4};
	auto explosion = mksp<BattleExplosion>(
	    c, StateRef<DamageType>(state.get(), "DAMAGETYPE_STUN_GAS"), 60, 10, true, nullptr);
	explosion->applyEffect(*state);
	auto h = BattleHazardMap::get(*state, c);
	check(BattleHazardMap::kind(h) == BattleHazard::KIND_STUN_GAS &&
	          BattleHazardMap::strength(h) == 60,
	      "stun gas of 60 at the centre");
	// 60 - 10 x 3 = 30 at three tiles, 20 at four
	checkEqual(BattleHazardMap::strength(BattleHazardMap::get(*state, c + Vec3<int>{3, 0, 0})), 30,
	           "30 three tiles away");
	checkEqual(BattleHazardMap::get(*state, c + Vec3<int>{4, 0, 0}), 0,
	           "nothing at 20, which is not above 24");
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
	commonName = config().getString("common");
	gamestateName = config().getString("gamestate");
	if (commonName.empty() || gamestateName.empty())
	{
		std::cerr << "Must provide common gamestate and gamestate\n";
		config().showHelp();
		return EXIT_FAILURE;
	}

	Framework fw("OpenApoc", false);

	checkOpenSpace();
	checkBlocks();
	checkDiagonal();
	checkTerrainDamage();
	checkGasBlast();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_explosions passed");
	return EXIT_SUCCESS;
}
