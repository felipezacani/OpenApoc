// Straight up and down only in a lift column, whatever floors the lift tiles have
// (doc/battle-maps-spec.md 9)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battlemappart.h"
#include "game/state/battle/battleunit.h"
#include "game/state/battle/battleunitmission.h"
#include "game/state/gamestate.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/rules/battle/battlemapparttype.h"
#include "game/state/shared/agent.h"
#include "game/state/tilemap/tilemap.h"
#include "game/state/tilemap/tileobject_battlemappart.h"
#include <functional>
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

// A ground part that is a plain floor (no lift) in the tile
bool hasPlainFloor(Tile *t)
{
	for (auto &o : t->ownedObjects)
	{
		if (o->getType() != TileObject::Type::Ground)
		{
			continue;
		}
		auto mp = std::static_pointer_cast<TileObjectBattleMapPart>(o)->getOwner();
		if (mp->isAlive() && mp->type->floor && !mp->type->gravlift)
		{
			return true;
		}
	}
	return false;
}

// Each pair of tiles straight above each other on the map, until the callback returns true
void forEachColumnPair(GameState &state, const std::function<bool(Tile *, Tile *)> &f)
{
	auto &b = *state.current_battle;
	auto &map = *b.map;
	for (int x = 0; x < b.size.x; x++)
	{
		for (int y = 0; y < b.size.y; y++)
		{
			for (int z = 0; z + 1 < b.size.z; z++)
			{
				if (f(map.getTile(x, y, z), map.getTile(x, y, z + 1)))
				{
					return;
				}
			}
		}
	}
}

// An arena battle on the map; false when it did not start
bool startBattle(GameState &state, const UString &mapId, unsigned long long seed)
{
	state.rng.seed(seed);
	std::list<StateRef<Agent>> agents;
	for (auto &a : state.agents)
	{
		if (a.second->type->role == AgentType::Role::Soldier &&
		    a.second->owner == state.getPlayer())
		{
			agents.emplace_back(&state, a.first);
		}
	}
	Battle::beginArenaBattle(state, {&state, mapId}, state.getAliens(), agents);
	if (!state.current_battle)
	{
		return false;
	}
	Battle::enterBattle(state);
	return true;
}

sp<GameState> prepare()
{
	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		exit(EXIT_FAILURE);
	}
	config().set("OpenApoc.NewFeature.SeedRng", false);
	state->startGame();
	state->initState();
	state->fillPlayerStartingProperty();
	state->fillOrgStartingProperty();
	state->current_city = {state.get(), "CITYMAP_HUMAN"};
	return state;
}

// Luxury apartments: a lift tile that also has a plain floor is still a lift tile
void checkFloorInLift()
{
	int found = 0;
	for (unsigned long long seed = 1; seed <= 12 && found == 0; seed++)
	{
		auto state = prepare();
		if (!startBattle(*state, "BATTLEMAP_15acposh", seed))
		{
			continue;
		}
		BattleUnitTileHelper walker(*state->current_battle->map, BattleUnitType::SmallWalker);
		BattleUnitTileHelper flyer(*state->current_battle->map, BattleUnitType::SmallFlyer);
		forEachColumnPair(*state,
		                  [&](Tile *lo, Tile *hi)
		                  {
			                  if (!lo->hasLift || !hi->hasLift ||
			                      !(hasPlainFloor(lo) || hasPlainFloor(hi)) ||
			                      lo->movementCostIn == 255 || hi->movementCostIn == 255)
			                  {
				                  return false;
			                  }
			                  found++;
			                  auto where = format("{0} to {1}", lo->position, hi->position);
			                  check(walker.canEnterTile(lo, hi, true, true, true),
			                        "a walker goes up a lift column with a floor: " + where);
			                  check(walker.canEnterTile(hi, lo, true, true, true),
			                        "a walker goes down a lift column with a floor: " + where);
			                  check(flyer.canEnterTile(lo, hi, true, true, true),
			                        "a flyer goes up a lift column with a floor: " + where);
			                  check(flyer.canEnterTile(hi, lo, true, true, true),
			                        "a flyer goes down a lift column with a floor: " + where);
			                  return false;
		                  });
	}
	LogWarning("floor in lift: {0} tile pairs checked", found);
	check(found > 0, "a lift tile with a plain floor on the Luxury Apartments map");
}

// Senate: a lift pad over a tile without a lift is the bottom of its column
void checkLiftBottom()
{
	int found = 0;
	for (unsigned long long seed = 1; seed <= 12 && found == 0; seed++)
	{
		auto state = prepare();
		if (!startBattle(*state, "BATTLEMAP_01senate", seed))
		{
			continue;
		}
		BattleUnitTileHelper walker(*state->current_battle->map, BattleUnitType::SmallWalker);
		BattleUnitTileHelper flyer(*state->current_battle->map, BattleUnitType::SmallFlyer);
		forEachColumnPair(
		    *state,
		    [&](Tile *lo, Tile *hi)
		    {
			    if (lo->hasLift || !hi->hasLift || !lo->canStand || lo->movementCostIn == 255)
			    {
				    return false;
			    }
			    found++;
			    auto where = format("{0} to {1}", hi->position, lo->position);
			    check(!walker.canEnterTile(hi, lo, true, true, true),
			          "a walker does not leave a lift straight down into a tile without one: " +
			              where);
			    check(!flyer.canEnterTile(hi, lo, true, true, true),
			          "nor does a flyer through the lift's floor: " + where);
			    return false;
		    });
	}
	LogWarning("lift bottom: {0} tile pairs checked", found);
	check(found > 0, "a lift tile over a tile without a lift on the Senate map");
}

// Office: a lift tile shared with an impassable feature stays impassable
void checkBlockedLift()
{
	int found = 0;
	for (unsigned long long seed = 1; seed <= 12 && found == 0; seed++)
	{
		auto state = prepare();
		if (!startBattle(*state, "BATTLEMAP_06office", seed))
		{
			continue;
		}
		BattleUnitTileHelper walker(*state->current_battle->map, BattleUnitType::SmallWalker);
		forEachColumnPair(
		    *state,
		    [&](Tile *lo, Tile *hi)
		    {
			    if (!lo->hasLift || !hi->hasLift || hi->movementCostIn != 255)
			    {
				    return false;
			    }
			    found++;
			    check(!walker.canEnterTile(lo, hi, true, true, true),
			          format("an impassable feature in a lift tile blocks it: {0}", hi->position));
			    return false;
		    });
	}
	LogWarning("blocked lift: {0} tile pairs checked", found);
	check(found > 0, "a lift tile with an impassable feature on the Office map");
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

	checkFloorInLift();
	checkLiftBottom();
	checkBlockedLift();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("All lift column checks passed");
	return EXIT_SUCCESS;
}
