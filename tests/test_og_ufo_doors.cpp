// A door with no open part is out of the way while open, as in the original (the Bomber's and the
// Escort's doors; doc/battle-maps-spec.md 8)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battledoor.h"
#include "game/state/battle/battlehazard.h"
#include "game/state/battle/battlemappart.h"
#include "game/state/gamestate.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/rules/battle/battlemapparttype.h"
#include "game/state/shared/agent.h"
#include "game/state/tilemap/collision.h"
#include "game/state/tilemap/tilemap.h"
#include "game/state/tilemap/tileobject_battlemappart.h"
#include "library/voxel.h"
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

sp<GameState> startBattle(const UString &mapId)
{
	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		exit(EXIT_FAILURE);
	}
	config().set("OpenApoc.NewFeature.SeedRng", false);
	state->rng.seed(1);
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

bool solid(const sp<VoxelMap> &m)
{
	if (!m)
	{
		return false;
	}
	auto size = m->getSize();
	for (int x = 0; x < size.x; x++)
	{
		for (int y = 0; y < size.y; y++)
		{
			for (int z = 0; z < size.z; z++)
			{
				if (m->getBit({x, y, z}))
				{
					return true;
				}
			}
		}
	}
	return false;
}

// A sight line across the door's wall, at mid-height, from the middle of the tile on one side to
// the middle of the tile on the other
bool sightBlocked(GameState &state, const sp<BattleMapPart> &part)
{
	auto pos = part->tileObject->getOwningTile()->position;
	bool left = part->type->type == BattleMapPartType::Type::LeftWall;
	Vec3<float> across = left ? Vec3<float>{1.0f, 0.0f, 0.0f} : Vec3<float>{0.0f, 1.0f, 0.0f};
	Vec3<float> centre = Vec3<float>(pos) + Vec3<float>{0.5f, 0.5f, 0.5f};
	auto c = state.current_battle->map->findCollision(
	    centre - across, centre, {TileObject::Type::LeftWall, TileObject::Type::RightWall}, nullptr,
	    true);
	return (bool)c;
}

// Opens every door of the map; returns how many parts had no open part
int checkDoors(GameState &state, const UString &mapId)
{
	int withoutPart = 0;
	int doors = 0;
	for (auto &d : state.current_battle->doors)
	{
		auto &door = *d.second;
		for (auto &w : door.mapParts)
		{
			auto mp = w.lock();
			if (!mp || !mp->tileObject)
			{
				continue;
			}
			doors++;
			auto pos = mp->tileObject->getOwningTile()->position;
			int slot = mp->type->type == BattleMapPartType::Type::LeftWall ? 1 : 2;
			auto where = format("{0} door at {1}", mapId, pos);
			bool hasOpenPart = (bool)mp->type->alternative_map_part;
			check(sightBlocked(state, mp), "a closed door blocks sight: " + where);
			door.setDoorState(state, true);
			check(!sightBlocked(state, mp), "an open door does not block sight: " + where);
			check(!solid(mp->tileObject->getVoxelMap({0, 0, 0}, false)),
			      "an open door does not block fire: " + where);
			if (hasOpenPart)
			{
				check(!mp->isOpenDoorWithoutPart(), "a door with an open part shows it: " + where);
				check(BattleHazardMap::getPart(state, pos, slot) == mp,
				      "the open part is in the wall's slot: " + where);
			}
			else
			{
				withoutPart++;
				check(mp->isOpenDoorWithoutPart(), "a door with no open part is gone: " + where);
				check(!BattleHazardMap::getPart(state, pos, slot),
				      "nothing is in the wall's slot while it is open: " + where);
			}
			door.setDoorState(state, false);
			check(!mp->isOpenDoorWithoutPart(), "a closed door is back: " + where);
			check(sightBlocked(state, mp), "a closed door blocks sight again: " + where);
			check(BattleHazardMap::getPart(state, pos, slot) == mp,
			      "the closed door is in the wall's slot again: " + where);
			// A unit at the door: the open part goes in when the door starts to open and the
			// animation plays forwards over it; the closed part comes back after the closing
			// animation
			auto tile = mp->tileObject->getOwningTile();
			const int animation = door.animationFrameCount * TICKS_PER_FRAME_MAP_PART;
			tile->doorOpeningUnitPresent = true;
			door.update(state, 1);
			check(door.open && !sightBlocked(state, mp) && door.getAnimationFrame() == 0,
			      "a door is open from the start of its animation: " + where);
			door.update(state, animation);
			check(door.open && door.getAnimationFrame() == -1 &&
			          door.openTicksRemaining == (int)TICKS_TO_STAY_OPEN,
			      "it stays open for its time after the animation: " + where);
			tile->doorOpeningUnitPresent = false;
			door.update(state, TICKS_TO_STAY_OPEN);
			check(door.open && door.getAnimationFrame() == door.animationFrameCount - 1,
			      "it starts to close, still open: " + where);
			door.update(state, animation);
			check(!door.open && sightBlocked(state, mp),
			      "it is closed at the end of the closing animation: " + where);
			break;
		}
	}
	check(doors > 0, mapId + " has doors");
	LogWarning("{0}: {1} doors, {2} without an open part", mapId, doors, withoutPart);
	return withoutPart;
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

	for (auto mapId : {"BATTLEMAP_55ufo5", "BATTLEMAP_56ufo6"})
	{
		auto state = startBattle(mapId);
		check(checkDoors(*state, mapId) > 0, UString(mapId) + " doors have no open part");
	}
	{
		auto state = startBattle("BATTLEMAP_51ufo1");
		check(checkDoors(*state, "BATTLEMAP_51ufo1") == 0, "the Assault Ship's doors open");
	}

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("All UFO door checks passed");
	return EXIT_SUCCESS;
}
