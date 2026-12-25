// Revealing the map as the original does: rays to the line-of-sight blocks, a wall that stops a ray
// hides the tile behind it, and a look all round at the start (doc/battle-vision-spec.md 4)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battledoor.h"
#include "game/state/battle/battlemappart.h"
#include "game/state/battle/battleunit.h"
#include "game/state/gamestate.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/rules/battle/battlemapparttype.h"
#include "game/state/rules/battle/battlemapsector.h"
#include "game/state/shared/agent.h"
#include "game/state/tilemap/collision.h"
#include "game/state/tilemap/tilemap.h"
#include "game/state/tilemap/tileobject_battlemappart.h"
#include "game/state/tilemap/tileobject_battleunit.h"
#include <algorithm>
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

const std::set<TileObject::Type> mapPartSet = {TileObject::Type::Ground, TileObject::Type::LeftWall,
                                               TileObject::Type::RightWall,
                                               TileObject::Type::Feature};

sp<GameState> startBattle(const UString &mapId, unsigned long long seed)
{
	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		exit(EXIT_FAILURE);
	}
	config().set("OpenApoc.NewFeature.SeedRng", false);
	state->rng.seed(seed);
	state->startGame();
	state->initState();
	state->fillPlayerStartingProperty();
	state->fillOrgStartingProperty();
	state->current_city = {state.get(), "CITYMAP_HUMAN"};
	std::list<StateRef<Agent>> agents;
	for (auto &a : state->agents)
	{
		if (a.second->type->role == AgentType::Role::Soldier &&
		    a.second->owner == state->getPlayer())
		{
			agents.emplace_back(state.get(), a.first);
		}
	}
	Battle::beginArenaBattle(*state, {state.get(), mapId}, state->getAliens(), agents);
	if (!state->current_battle)
	{
		LogError("No battle on {0}", mapId);
		exit(EXIT_FAILURE);
	}
	Battle::enterBattle(*state);
	return state;
}

std::vector<sp<BattleUnit>> playerUnits(GameState &state)
{
	std::vector<sp<BattleUnit>> list;
	for (auto &u : state.current_battle->units)
	{
		if (u.second->owner == state.getPlayer() && u.second->isConscious())
		{
			list.push_back(u.second);
		}
	}
	return list;
}

bool clearRay(GameState &state, const sp<BattleUnit> &unit, Vec3<int> tile)
{
	auto eye = unit->getEyeLocation();
	for (auto off : {Vec3<float>{0.5f, 0.5f, 0.3f}, Vec3<float>{0.1f, 0.1f, 0.3f},
	                 Vec3<float>{0.9f, 0.1f, 0.3f}, Vec3<float>{0.1f, 0.9f, 0.3f},
	                 Vec3<float>{0.9f, 0.9f, 0.3f}, Vec3<float>{0.5f, 0.5f, 0.9f}})
	{
		if (!state.current_battle->map->findCollision(eye, Vec3<float>(tile) + off, mapPartSet,
		                                              unit->tileObject, true))
		{
			return true;
		}
	}
	return false;
}

// One soldier by each closed UFO door, on either side: on its level, no tile beyond the door's
// wall is revealed unless a ray reaches it or its block reaches the soldier's side
void checkClosedDoor(const UString &mapId)
{
	auto state = startBattle(mapId, 1);
	auto &b = *state->current_battle;
	auto player = state->getPlayer();
	auto mine = playerUnits(*state);
	if (mine.empty())
	{
		check(false, mapId + " has player units");
		return;
	}
	auto unit = mine.front();
	int doors = 0;
	for (auto &d : b.doors)
	{
		auto &door = *d.second;
		sp<BattleMapPart> part;
		for (auto &w : door.mapParts)
		{
			auto mp = w.lock();
			if (mp && mp->tileObject && (!part || mp->position.z < part->position.z))
			{
				part = mp;
			}
		}
		if (!part)
		{
			continue;
		}
		doors++;
		Vec3<int> t = part->tileObject->getOwningTile()->position;
		bool left = part->type->type == BattleMapPartType::Type::LeftWall;
		Vec2<int> step = left ? Vec2<int>{1, 0} : Vec2<int>{0, 1};
		for (int side : {0, 1})
		{
			// Side 0 stands before the wall's tile, side 1 in it
			Vec3<int> pos = side == 0 ? Vec3<int>{t.x - step.x, t.y - step.y, t.z} : t;
			Vec2<int> facing = side == 0 ? step : Vec2<int>{-step.x, -step.y};
			door.setDoorState(*state, false);
			int park = 0;
			for (auto &u : mine)
			{
				if (u == unit)
				{
					continue;
				}
				u->setPosition(*state, Vec3<float>{0.5f + park, 0.5f, (float)t.z});
				u->facing = {-1, 0};
				park++;
			}
			unit->setPosition(*state, Vec3<float>(pos) + Vec3<float>{0.5f, 0.5f, 0.0f});
			unit->facing = facing;
			unit->goalFacing = facing;
			std::fill(b.visibleTiles[player].begin(), b.visibleTiles[player].end(), false);
			std::fill(b.visibleBlocks[player].begin(), b.visibleBlocks[player].end(), false);
			b.queueVisionRefresh(pos);
			b.updateVision(*state);
			int wrong = 0;
			Vec3<int> example;
			for (int x = std::max(0, pos.x - 12); x < std::min(b.size.x, pos.x + 13); x++)
			{
				for (int y = std::max(0, pos.y - 12); y < std::min(b.size.y, pos.y + 13); y++)
				{
					int along = step.x ? x : y;
					int wall = step.x ? t.x : t.y;
					bool beyond = side == 0 ? along >= wall : along < wall;
					if (!beyond || !b.getVisible(player, x, y, pos.z) ||
					    !b.map->getTile(x, y, pos.z)->canStand)
					{
						continue;
					}
					// A block that also lies on the soldier's side is seen from there
					auto &l = *b.losBlocks.at(b.getLosBlockID(x, y, pos.z));
					int lo = step.x ? l.start.x : l.start.y;
					int hi = (step.x ? l.end.x : l.end.y) - 1;
					bool spans = side == 0 ? lo < wall : hi >= wall;
					if (spans || clearRay(*state, unit, {x, y, pos.z}))
					{
						continue;
					}
					if (wrong++ == 0)
					{
						example = {x, y, pos.z};
					}
				}
			}
			check(wrong == 0, format("{0}: a soldier at {1} by the closed door at {2} reveals {3} "
			                         "tiles behind it, e.g. {4}",
			                         mapId, pos, t, wrong, example));
		}
	}
	check(doors > 0, mapId + " has doors");
}

// At the start every unit looks all round: a block behind a soldier, with a clear ray to its
// target, is seen
void checkAllRound()
{
	int found = 0;
	for (unsigned long long seed = 1; seed <= 6 && found == 0; seed++)
	{
		auto state = startBattle("BATTLEMAP_07corphq", seed);
		auto &b = *state->current_battle;
		for (auto &unit : playerUnits(*state))
		{
			auto pos = (Vec3<int>)unit->position;
			for (int idx = 0; idx < (int)b.losBlocks.size(); idx++)
			{
				auto &l = *b.losBlocks.at(idx);
				auto target = l.getRevealTarget();
				// Blocks out of the soldier's view cone whose target it has a clear ray to
				Vec3<float> centre = Vec3<float>(target) + Vec3<float>{0.5f, 0.5f, 0.375f};
				if (l.contains(pos) ||
				    BattleUnit::isInViewCone(unit->facing, unit->position, centre) ||
				    target.z != pos.z || BattleUnit::getSightDistance(target - pos) >= 1000 ||
				    b.map->findCollision(unit->getEyeLocation(), centre, mapPartSet,
				                         unit->tileObject, true))
				{
					continue;
				}
				found++;
				check(b.visibleBlocks.at(state->getPlayer()).at(idx),
				      format("block {0} (target {1}), out of the view cone of the soldier at {2} "
				             "facing {3}, is seen at the start",
				             idx, target, pos, unit->facing));
			}
		}
	}
	LogWarning("all round: {0} blocks behind soldiers checked", found);
	check(found > 0, "a block behind a soldier at the start");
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

	for (auto mapId :
	     {"BATTLEMAP_51ufo1", "BATTLEMAP_52ufo2", "BATTLEMAP_53ufo3", "BATTLEMAP_54ufo4",
	      "BATTLEMAP_55ufo5", "BATTLEMAP_56ufo6", "BATTLEMAP_57ufo7", "BATTLEMAP_58ufo8"})
	{
		checkClosedDoor(mapId);
	}
	checkAllRound();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("All map reveal checks passed");
	return EXIT_SUCCESS;
}
