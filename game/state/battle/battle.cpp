#include "game/state/battle/battle.h"
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/sound.h"
#include "game/state/battle/ai/aitype.h"
#include "game/state/battle/ai/battleaioriginal.h"
#include "game/state/battle/battledoor.h"
#include "game/state/battle/battleexplosion.h"
#include "game/state/battle/battlehazard.h"
#include "game/state/battle/battleitem.h"
#include "game/state/battle/battlemappart.h"
#include "game/state/battle/battlescanner.h"
#include "game/state/battle/battleunit.h"
#include "game/state/city/agentmission.h"
#include "game/state/city/base.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/city/vehiclemission.h"
#include "game/state/gameevent.h"
#include "game/state/gamestate.h"
#include "game/state/message.h"
#include "game/state/rules/aequipmenttype.h"
#include "game/state/rules/battle/battlecommonimagelist.h"
#include "game/state/rules/battle/battlecommonsamplelist.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/rules/battle/battlemapparttype.h"
#include "game/state/rules/battle/battleunitanimationpack.h"
#include "game/state/rules/battle/battleunitimagepack.h"
#include "game/state/rules/battle/damage.h"
#include "game/state/rules/doodadtype.h"
#include "game/state/shared/aequipment.h"
#include "game/state/shared/doodad.h"
#include "game/state/shared/projectile.h"
#include "game/state/tilemap/collision.h"
#include "game/state/tilemap/tilemap.h"
#include "game/state/tilemap/tileobject_battlehazard.h"
#include "game/state/tilemap/tileobject_battleitem.h"
#include "game/state/tilemap/tileobject_battlemappart.h"
#include "game/state/tilemap/tileobject_battleunit.h"
#include "game/state/tilemap/tileobject_projectile.h"
#include "game/state/tilemap/tileobject_shadow.h"
#include "library/strings_format.h"
#include "library/xorshift.h"
#include <algorithm>
#include <glm/glm.hpp>
#include <limits>

namespace OpenApoc
{
// An ordered list of the types drawn in each layer
// Within the same layer these are ordered by a calculated z based on the 'center' position
static std::vector<std::set<TileObject::Type>> layerMap = {
    // Draw ground first, then put stuff on top of that
    // In order for selectionBracket to be drawn properly, first layer must contain all mapparts and
    // the unit type
    {TileObject::Type::Ground, TileObject::Type::LeftWall, TileObject::Type::RightWall,
     TileObject::Type::Feature, TileObject::Type::Doodad, TileObject::Type::Projectile,
     TileObject::Type::Unit, TileObject::Type::Shadow, TileObject::Type::Item,
     TileObject::Type::Hazard},
};

Battle::~Battle()
{
	// Note due to backrefs to Tile*s etc. we need to destroy all tile objects
	// before the TileMap
	if (map)
	{
		map->ceaseUpdates = true;
	}
	for (auto &p : this->projectiles)
	{
		if (p->tileObject)
			p->tileObject->removeFromMap();
		p->tileObject = nullptr;
	}
	this->projectiles.clear();
	for (auto &s : this->map_parts)
	{
		if (s->tileObject)
		{
			s->tileObject->removeFromMap();
		}
		s->tileObject = nullptr;
	}
	this->map_parts.clear();
	for (auto &u : this->visibleUnits)
	{
		u.second.clear();
	}
	for (auto &u : this->units)
	{
		u.second->destroy();
	}
	for (auto &i : this->items)
	{
		if (i->tileObject)
			i->tileObject->removeFromMap();
		if (i->shadowObject)
			i->shadowObject->removeFromMap();
		i->tileObject = nullptr;
		i->item->ownerUnit.clear();
	}
	this->items.clear();
	this->doors.clear();
}

void Battle::initBattle(GameState &state, bool first)
{
	common_image_list = state.battle_common_image_list;
	common_sample_list = state.battle_common_sample_list;
	loadResources(state);
	saveMessages(state);
	auto stt = shared_from_this();
	for (auto &s : this->map_parts)
	{
		if (s->door)
		{
			s->door->mapParts.push_back(s);
			s->door->position = s->getPosition();
		}
	}
	for (auto &o : this->items)
	{
		o->item->ownerItem = o->shared_from_this();
		o->strategySprite = state.battle_common_image_list->strategyImages->at(480);
	}
	for (auto &o : this->units)
	{
		o.second->strategyImages = state.battle_common_image_list->strategyImages;
		o.second->burningDoodad = state.battle_common_image_list->burningDoodad;
		o.second->genericHitSounds = state.battle_common_sample_list->genericHitSounds;
		o.second->psiSuccessSounds = state.battle_common_sample_list->psiSuccessSounds;
		o.second->psiFailSounds = state.battle_common_sample_list->psiFailSounds;
	}
	if (forces.empty())
	{
		// Init forces and fill squads with nullptrs so that we have where to place units
		for (auto &o : this->participants)
		{
			forces[o];
			for (int i = 0; i < 6; i++)
			{
				forces[o].squads[i].units = std::vector<sp<BattleUnit>>(6);
			}
		}
		// Place units into squads directly to their positions
		for (auto &u : this->units)
		{
			if (u.second->squadNumber == -1)
			{
				continue;
			}
			forces[u.second->owner].squads[u.second->squadNumber].units[u.second->squadPosition] =
			    u.second;
		}
		// Trim nullptrs from squad units
		for (auto &o : this->participants)
		{
			for (int i = 0; i < 6; i++)
			{
				for (int j = 5; j >= 0; j--)
				{
					if (forces[o].squads[i].units[j])
					{
						break;
					}
					forces[o].squads[i].units.erase(forces[o].squads[i].units.begin() + j);
				}
			}
		}
	}
	initMap();
	// From here on, do what needs to be done after map was init
	for (auto &p : this->projectiles)
	{
		if (p->trackedUnit)
			p->trackedObject = p->trackedUnit->tileObject;
	}
	// Fill up los block randomizer
	for (int i = 0; i < (int)losBlocks.size(); i++)
	{
		for (int j = 0; j < losBlocks.at(i)->ai_patrol_priority; j++)
		{
			losBlockRandomizer.push_back(i);
		}
	}

	// Fill up tiles
	tileToLosBlock = std::vector<int>(size.x * size.y * size.z, 0);
	for (int i = 0; i < (int)losBlocks.size(); i++)
	{
		auto l = losBlocks[i];
		for (int x = l->start.x; x < l->end.x; x++)
		{
			for (int y = l->start.y; y < l->end.y; y++)
			{
				for (int z = l->start.z; z < l->end.z; z++)
				{
					tileToLosBlock[z * size.x * size.y + y * size.x + x] = i;
				}
			}
		}
	}
	// Hazards
	BattleHazardMap::init(state);

	// On first run, init support links and items, do visibility and pathfinding, reset AI
	if (!first)
	{
		return;
	}
	initialMapPartRemoval(state);
	initialMapPartLinkUp();
	for (auto &o : this->items)
	{
		o->tryCollapse();
	}
	// Check which blocks and tiles are visible; every unit first looks all round
	// (doc/battle-vision-spec.md 4)
	for (auto &u : units)
	{
		if (u.second->isConscious())
		{
			u.second->calculateVisionToTerrain(state, true);
		}
		u.second->refreshUnitVision(state);
	}
	// Pathfinding
	updatePathfinding(state, 0);
	// AI
	aiBlock.init(state);
	for (auto &o : participants)
	{
		aiBlock.beginTurnRoutine(state, o);
	}
	// leadership
	for (auto &o : participants)
	{
		refreshLeadershipBonus(o);
	}
	// Smoke from rubble on crash sites (doc/explosions-and-hazards-spec.md 3.6)
	BattleHazardMap::battleStart(state);
	// Update units (uses TB function as that's the only thing that needs update)
	for (auto &u : units)
	{
		u.second->updateTB(state);
	}
	// Every thing TB
	if (state.current_battle->mode == Battle::Mode::TurnBased)
	{
		state.current_battle->beginTurn(state);
		// Before the first turn every unit has a quarter of its TUs; the side whose turn it is
		// then gets its full TUs (doc/battle-rules-spec.md 3.6)
		for (auto &u : units)
		{
			if (u.second->owner != currentActiveOrganisation)
			{
				u.second->agent->modified_stats.time_units = u.second->initialTU / 4;
			}
		}
	}
	// Maybe this battle has no enemies
	checkMissionEnd(state, false);
}

void Battle::initMap()
{
	// If we were generating the map, then map parts are already initiated and we need to init the
	// rest
	if (!this->map)
	{
		this->map.reset(new TileMap(this->size, VELOCITY_SCALE_BATTLE,
		                            {VOXEL_X_BATTLE, VOXEL_Y_BATTLE, VOXEL_Z_BATTLE}, layerMap));
		for (auto &s : this->map_parts)
		{
			if (s->destroyed)
			{
				continue;
			}
			this->map->addObjectToMap(s);
			if (s->type->exit)
			{
				exits.insert(s->position);
			}
		}
		for (auto &h : this->hazards)
		{
			this->map->addObjectToMap(h);
		}
		for (auto &o : this->items)
		{
			this->map->addObjectToMap(o);
		}
	}
	for (auto &u : this->units)
	{
		if (u.second->destroyed || u.second->retreated)
		{
			continue;
		}
		this->map->addObjectToMap(u.second);
	}
	for (auto &p : this->projectiles)
	{
		this->map->addObjectToMap(p);
	}
	for (auto &d : this->doodads)
	{
		this->map->addObjectToMap(d);
	}
}

bool Battle::initialMapCheck(GameState &state, std::list<StateRef<Agent>> agents)
{
	initMap();

	// No checks for base defense
	if (mission_type == MissionType::BaseDefense)
	{
		return true;
	}

	// Mark as low-priority all the enemy spawn los blocks that are seen from any player spawn block
	for (auto &playerSpawn : losBlocks)
	{
		if (playerSpawn->spawn_type != SpawnType::Player || playerSpawn->spawn_priority == 0)
		{
			continue;
		}
		auto sPos = Vec3<float>((playerSpawn->start.x + playerSpawn->end.x) / 2.0f + 0.5f,
		                        (playerSpawn->start.y + playerSpawn->end.y) / 2.0f + 0.5f,
		                        playerSpawn->start.z + 0.5f);
		for (auto &enemySpawn : losBlocks)
		{
			if (enemySpawn->spawn_type != SpawnType::Enemy || enemySpawn->spawn_priority == 0 ||
			    enemySpawn->low_priority)
			{
				continue;
			}
			auto ePos = Vec3<float>((enemySpawn->start.x + enemySpawn->end.x) / 2.0f + 0.5f,
			                        (enemySpawn->start.y + enemySpawn->end.y) / 2.0f + 0.5f,
			                        enemySpawn->start.z + 0.5f);
			// OpenApoc's own spawn rule, kept at its 20 tiles (not the sight range)
			if (glm::length(ePos - sPos) > 20.0f ||
			    map->findCollision(sPos, ePos, {}, nullptr, true))
			{
				continue;
			}
			LogWarning("Los block center {0} visible from {1}", ePos, sPos);
			enemySpawn->low_priority = true;
		}
	}

	// Find out spawn point ratio for enemies
	int spawnPoints = 0;
	int spawnPointsRequired = 0;

	for (auto &enemySpawn : losBlocks)
	{
		if (enemySpawn->spawn_type != SpawnType::Enemy || enemySpawn->low_priority)
		{
			continue;
		}
		for (int x = enemySpawn->start.x; x < enemySpawn->end.x; x++)
		{
			for (int y = enemySpawn->start.y; y < enemySpawn->end.y; y++)
			{
				auto tile = map->getTile(x, y, enemySpawn->start.z);
				if (tile->getCanStand())
				{
					spawnPoints++;
				}
			}
		}
	}
	auto player = state.getPlayer();
	auto civilian = state.getCivilian();
	for (auto &a : agents)
	{
		if (a->owner != player && a->owner != civilian)
		{
			spawnPointsRequired += a->type->bodyType->large ? 4 : 1;
		}
	}

	return spawnPointsRequired == 0 || spawnPoints / spawnPointsRequired >= 4;
}

void linkUpList(std::list<BattleMapPart *> list)
{
	auto next = list.begin();
	auto prev = next++;
	auto cur = next++;

	// In case we are linking to map edge, first map part may be falling and must be linked
	if ((*prev)->willCollapse())
	{
		(*prev)->cancelCollapse();
		(*cur)->supportedParts.emplace_back((*prev)->position, (*prev)->type->type);
	}
	// Link middle
	while (next != list.end())
	{
		(*cur)->cancelCollapse();
		(*prev)->supportedParts.emplace_back((*cur)->position, (*cur)->type->type);
		(*next)->supportedParts.emplace_back((*cur)->position, (*cur)->type->type);

		prev++;
		cur++;
		next++;
	}
	// In case we are linking to map edge, last map part may be falling and must be linked
	if ((*cur)->willCollapse())
	{
		(*cur)->cancelCollapse();
		(*prev)->supportedParts.emplace_back((*cur)->position, (*cur)->type->type);
	}
}

// Remove all solid walls and ground that ended up inside large units
// For now, removes only ground
void Battle::initialMapPartRemoval(GameState &state)
{
	std::ignore = state;
	for (auto &u : units)
	{
		if (!u.second->isLarge())
			continue;
		for (int x = 0; x < 1; x++)
		{
			for (int y = 0; y < 1; y++)
			{
				auto t = map->getTile(u.second->position + Vec3<float>{-x, -y, 1.0f});
				if (t && t->solidGround)
				{
					std::list<sp<TileObjectBattleMapPart>> partsToKill;
					for (auto &o : t->ownedObjects)
					{
						if (o->getType() == TileObject::Type::Ground)
						{
							partsToKill.push_back(
							    std::static_pointer_cast<TileObjectBattleMapPart>(o));
						}
					}
					for (auto &p : partsToKill)
					{
						LogWarning("Removing MP {0} at {1} as it's blocking unit {2}",
						           p->getOwner()->type.id, p->getPosition(), u.first);
						auto mp = p->getOwner();
						mp->destroyed = true;
						mp->tileObject->removeFromMap();
						mp->tileObject.reset();
					}
				}
			}
		}
	}
}

void Battle::initialMapPartLinkUp()
{
	LogWarning("Begun initial map parts link up!");
	auto &mapref = *map;

	for (auto &s : this->map_parts)
	{
		if (!s->destroyed)
		{
			s->queueCollapse();
		}
	}

	for (int z = 0; z < mapref.size.z; z++)
	{
		for (auto &s : this->map_parts)
		{
			if ((int)s->position.z == z && !s->destroyed && s->findSupport())
			{
				s->cancelCollapse();
			}
		}
	}
	LogWarning("Begun map parts link up cycle!");
	bool foundSupport;
	// Establish support based on existing supported map parts
	do
	{
		foundSupport = false;
		for (auto &s : this->map_parts)
		{
			if (!s->willCollapse())
			{
				continue;
			}
			if (s->findSupport())
			{
				s->cancelCollapse();
				foundSupport = true;
			}
		}
	} while (foundSupport);

	// Report unlinked parts
	for (auto &mp : this->map_parts)
	{
		if (mp->willCollapse())
		{
			auto pos = mp->tileObject->getOwningTile()->position;
			LogWarning("MP {0} SBT {1} at {2} is UNLINKED", mp->type.id,
			           (int)mp->type->getVanillaSupportedById(), pos);
		}
	}

	LogWarning("Attempting link up of unlinked parts");
	// Try to link to objects of same type first, then to anything
	for (int iteration = 0; iteration <= 2; iteration++)
	{
		bool skipTypeCheck = iteration > 0;
		bool skipHardCheck = iteration > 1;
		do
		{
			foundSupport = false;
			for (auto &s : this->map_parts)
			{
				if (!s->willCollapse())
				{
					continue;
				}
				if (s->attachToSomething(!skipTypeCheck, !skipHardCheck))
				{
					s->cancelCollapse();
					foundSupport = true;
				}
			}
		} while (foundSupport);
	}

	// Report unlinked parts
	for (auto &mp : this->map_parts)
	{
		if (mp->willCollapse())
		{
			auto pos = mp->tileObject->getOwningTile()->position;
			LogWarning("MP {0} SBT {1} at {2} is going to fall", mp->type.id,
			           (int)mp->type->getVanillaSupportedById(), pos);
		}
	}

	mapref.updateAllBattlescapeInfo();
	LogWarning("Link up finished!");
}

enum class UnitSize
{
	Small,
	Large,
	Any
};
enum class UnitMovement
{
	Walking,
	Flying,
	Any
};

bool Battle::initialUnitSpawnOriginal(GameState &state)
{
	// doc/first-infestation-spec.md section 7, "Battle set-up", Placement. Each unit uses the
	// spawn blocks of its placement group, set by the city program: group 0 the player blocks,
	// 1 the enemy blocks, 2 the civilian blocks (doc/battle-maps-spec.md sections 10 and 12).
	static const int EDGE_ORDER[4] = {1, 4, 2, 8}; // north, south, east, west
	static const int EDGE_DISTANCE = 6;
	static const int MAX_FAILED_TILES = 24;
	static const int MAX_BLOCK_PICKS = 24;
	static const int PASSES = 4;
	const Vec3<float> NOT_PLACED = {-1.0f, -1.0f, -1.0f};

	auto player = state.getPlayer();
	// A base defence places its defenders like civilians and its attackers like the player's
	// squad, and takes any block of the right type, however near an edge or another side
	const bool baseDefence = mission_type == MissionType::BaseDefense;
	// The Spawning Chamber's eggs and Queenspawn take the civilian blocks
	const bool spawningChamber =
	    mission_location_building &&
	    mission_location_building->function.id == "BUILDINGFUNCTION_SPAWNING_CHAMBER";
	auto groupOf = [&](const sp<BattleUnit> &u)
	{
		if (baseDefence)
			return u->owner == player ? 2 : 0;
		if (u->owner == player)
			return 0;
		if (u->owner == state.getAliens())
		{
			const auto &type = u->agent->type.id;
			return spawningChamber &&
			               (type == "AGENTTYPE_MULTIWORM_EGG" || type == "AGENTTYPE_QUEENSPAWN")
			           ? 2
			           : 1;
		}
		return 2;
	};
	// In the Spawning Chamber the eggs take only the blocks of priority 1 and the Queenspawn only
	// those of priority 4, whatever their place, scanned from the block's corner for the
	// Queenspawn (the original's 0xA4E20); 0 for everyone else
	auto fixedPriority = [&](const sp<BattleUnit> &u)
	{
		if (!spawningChamber || groupOf(u) != 2)
			return 0;
		if (u->agent->type.id == "AGENTTYPE_MULTIWORM_EGG")
			return 1;
		if (u->agent->type.id == "AGENTTYPE_QUEENSPAWN")
			return 4;
		return 0;
	};

	int entranceMask = 0;
	int entryMin = 0;
	int entryMax = size.z - 1;
	if (battle_map)
	{
		entranceMask |= battle_map->allow_entrance[MapDirection::North] ? 1 : 0;
		entranceMask |= battle_map->allow_entrance[MapDirection::East] ? 2 : 0;
		entranceMask |= battle_map->allow_entrance[MapDirection::South] ? 4 : 0;
		entranceMask |= battle_map->allow_entrance[MapDirection::West] ? 8 : 0;
		entranceMask &= ~closedEntrances;
		entryMin = battle_map->entrance_level_min;
		entryMax = battle_map->entrance_level_max;
	}

	// Units still to place, in the original's order (last unit first)
	std::list<sp<BattleUnit>> pending;
	std::set<StateRef<Organisation>> attackers;
	for (auto &u : units)
	{
		if (u.second->retreated || u.second->position != NOT_PLACED)
			continue;
		pending.push_front(u.second);
		if (groupOf(u.second) == 0)
			attackers.insert(u.second->owner);
	}
	const int attackingSides = (int)attackers.size();

	// Tiles taken by placed units
	std::set<Vec3<int>> taken;
	auto footprint = [](const sp<BattleUnit> &u, Vec3<int> pos)
	{
		std::list<Vec3<int>> tiles;
		const int extent = u->isLarge() ? 1 : 0;
		for (int dx = -extent; dx <= 0; dx++)
			for (int dy = -extent; dy <= 0; dy++)
				for (int dz = 0; dz <= extent; dz++)
					tiles.emplace_back(pos.x + dx, pos.y + dy, pos.z + dz);
		return tiles;
	};
	auto markPlaced = [&](const sp<BattleUnit> &u)
	{
		Vec3<int> pos = u->position;
		for (auto &t : footprint(u, pos))
			taken.insert(t);
	};
	for (auto &u : units)
	{
		if (!u.second->retreated && u.second->position != NOT_PLACED)
			markPlaced(u.second);
	}

	// The live map part of a kind in a tile, if any
	auto partOf = [&](Vec3<int> pos, TileObject::Type kind) -> sp<BattleMapPart>
	{
		for (auto &o : map->getTile(pos.x, pos.y, pos.z)->ownedObjects)
		{
			if (o->getType() != kind)
				continue;
			auto mp = std::static_pointer_cast<TileObjectBattleMapPart>(o)->getOwner();
			if (mp->isAlive())
				return mp;
		}
		return nullptr;
	};
	// The original's spot test: every tile under the unit holds no feature and a floor that can be
	// walked on (or nothing at all, for a flyer); a large unit's upper tiles are empty and no wall
	// runs inside its footprint
	auto standable = [&](const sp<BattleUnit> &u, Vec3<int> pos)
	{
		const int extent = u->isLarge() ? 1 : 0;
		for (int dz = 0; dz <= extent; dz++)
			for (int dx = -extent; dx <= 0; dx++)
				for (int dy = -extent; dy <= 0; dy++)
				{
					Vec3<int> t = {pos.x + dx, pos.y + dy, pos.z + dz};
					if (partOf(t, TileObject::Type::Feature))
						return false;
					auto ground = partOf(t, TileObject::Type::Ground);
					if (dz > 0 && ground)
						return false;
					if (dz == 0 && ground &&
					    (!ground->type->floor || ground->type->movement_cost == 255))
						return false;
					if (dz == 0 && !ground && !u->canFly())
						return false;
					if ((dx == 0 && extent && partOf(t, TileObject::Type::LeftWall)) ||
					    (dy == 0 && extent && partOf(t, TileObject::Type::RightWall)))
						return false;
				}
		return true;
	};

	auto fits = [&](const sp<BattleUnit> &u, Vec3<int> pos)
	{
		if (u->isLarge() && (pos.x < 1 || pos.y < 1 || pos.z >= size.z - 1))
			return false;
		auto tile = map->getTile(pos.x, pos.y, pos.z);
		if (!tile->getPassable(u->isLarge(), u->agent->type->bodyType->maxHeight))
			return false;
		if (!u->canFly() && !tile->getCanStand(u->isLarge()))
			return false;
		if (!standable(u, pos))
			return false;
		for (auto &t : footprint(u, pos))
			if (taken.find(t) != taken.end())
				return false;
		return true;
	};

	// Find a spot in a block: scan from a random start to the far corner; give up after 25
	// failed tiles; a scan that starts at the 25th failure, or for the Spawning Chamber's
	// Queenspawn, starts at the block's corner
	auto findSpot = [&](const sp<BattleUnit> &u, const sp<BattleMapSector::LineOfSightBlock> &b,
	                    Vec3<int> &spot)
	{
		const int x1 = b->end.x - 1, y1 = b->end.y - 1, z1 = b->end.z - 1;
		const bool fromCorner = fixedPriority(u) == 4;
		int failed = 0;
		while (failed <= MAX_FAILED_TILES)
		{
			int sx = b->start.x, sy = b->start.y;
			if (fromCorner && u->isLarge())
			{
				// OpenApoc places a large unit by the far corner of its four tiles; start
				// with the unit's tiles in the block's corner
				sx++;
				sy++;
			}
			else if (failed != MAX_FAILED_TILES && !fromCorner)
			{
				sx += randBoundsInclusive(state.rng, 0, x1 - b->start.x);
				sy += randBoundsInclusive(state.rng, 0, y1 - b->start.y);
			}
			bool scanned = false;
			for (int z = b->start.z; z <= z1; z++)
				for (int x = sx; x <= x1; x++)
					for (int y = sy; y <= y1; y++)
					{
						scanned = true;
						if (x < 0 || y < 0 || z < 0 || x >= size.x || y >= size.y || z >= size.z)
						{
							failed++;
							continue;
						}
						if (fits(u, {x, y, z}))
						{
							spot = {x, y, z};
							return true;
						}
						failed++;
					}
			if (!scanned)
				return false;
		}
		return false;
	};

	// Map edge of each attacking side, picked from a random start in the order N, S, E, W
	std::map<StateRef<Organisation>, int> edgeOf;
	std::set<int> edgesInUse;
	auto edgeFor = [&](StateRef<Organisation> org)
	{
		auto it = edgeOf.find(org);
		if (it != edgeOf.end())
			return it->second;
		const int r = randBoundsInclusive(state.rng, 0, 3);
		for (int k = 0; k < 4; k++)
		{
			const int i = (r + k) % 4;
			if (edgesInUse.find(EDGE_ORDER[i]) == edgesInUse.end() &&
			    (entranceMask & EDGE_ORDER[i]))
			{
				edgesInUse.insert(EDGE_ORDER[i]);
				edgeOf[org] = EDGE_ORDER[i];
				return EDGE_ORDER[i];
			}
		}
		edgeOf[org] = 0;
		return 0;
	};

	auto unitsInBlock =
	    [&](const sp<BattleMapSector::LineOfSightBlock> &b, StateRef<Organisation> exceptOrg)
	{
		for (auto &u : units)
		{
			if (u.second->retreated || u.second->position == NOT_PLACED)
				continue;
			if (exceptOrg && u.second->owner == exceptOrg)
				continue;
			if (b->contains(u.second->position))
				return true;
		}
		return false;
	};

	// Whether a block may take a unit of this side (the original's 0xA51D0)
	auto blockAllowed = [&](size_t index, SpawnType type, StateRef<Organisation> org,
	                        bool relaxEdge, bool relaxOccupation)
	{
		auto &b = losBlocks[index];
		const int x0 = b->start.x, y0 = b->start.y, x1 = b->end.x - 1, y1 = b->end.y - 1;
		const int W = size.x, H = size.y;
		bool allowed = false;
		if (type == SpawnType::Player)
		{
			const int edge = edgeFor(org);
			const bool one = attackingSides == 1;
			if ((edge & 1) && y0 < EDGE_DISTANCE &&
			    (one || (x1 < W - EDGE_DISTANCE && x0 > EDGE_DISTANCE)))
				allowed = true;
			if ((edge & 2) && x1 > W - EDGE_DISTANCE &&
			    (one || (y0 > EDGE_DISTANCE && y1 < H - EDGE_DISTANCE)))
				allowed = true;
			if ((edge & 4) && y1 > H - EDGE_DISTANCE &&
			    (one || (x1 < W - EDGE_DISTANCE && x0 > EDGE_DISTANCE)))
				allowed = true;
			if ((edge & 8) && x0 < EDGE_DISTANCE &&
			    (one || (y0 > EDGE_DISTANCE && y1 < H - EDGE_DISTANCE)))
				allowed = true;
		}
		else
		{
			allowed = true;
			if (b->end.z - 1 >= entryMin && b->start.z <= entryMax && !relaxEdge)
			{
				const int margin =
				    (attackingSides == 1 ? std::max(EDGE_DISTANCE, std::min(W / 2, H / 2))
				                         : EDGE_DISTANCE) +
				    EDGE_DISTANCE;
				if (edgesInUse.count(8) && x0 <= margin)
					allowed = false;
				if (edgesInUse.count(1) && y0 <= margin)
					allowed = false;
				if (edgesInUse.count(2) && W - margin <= x1)
					allowed = false;
				if (edgesInUse.count(4) && H - margin <= y1)
					allowed = false;
			}
		}
		if (!allowed)
			return false;
		// The block holds nobody yet (later: nobody of another side), and neither do its
		// neighbours
		if (unitsInBlock(b, relaxOccupation ? org : StateRef<Organisation>()))
			return false;
		const size_t count = losBlocks.size();
		for (size_t j = 0; j < count; j++)
		{
			if (j != index && linkAvailable[index + j * count] && unitsInBlock(losBlocks[j], org))
				return false;
		}
		return true;
	};

	// Blocks a unit may use, with the total of their priorities (the original's 0xA4BA0)
	auto eligible = [&](const sp<BattleUnit> &u, SpawnType type, bool large, bool flyer,
	                    bool relaxEdge, bool relaxOccupation)
	{
		std::list<size_t> list;
		const int fixed = fixedPriority(u);
		for (size_t i = losBlocks.size(); i-- > 0;)
		{
			auto &b = losBlocks[i];
			if (b->spawn_priority <= 0 || b->spawn_type != type)
				continue;
			if (fixed && b->spawn_priority != fixed)
				continue;
			if (large && !b->spawn_large_units)
				continue;
			if (!flyer && !b->spawn_walking_units)
				continue;
			if (type == SpawnType::Player && (b->start.z < entryMin || b->end.z - 1 > entryMax))
				continue;
			if (!baseDefence && !fixed &&
			    !blockAllowed(i, type, u->owner, relaxEdge, relaxOccupation))
				continue;
			Vec3<int> spot;
			if (!findSpot(u, b, spot))
				continue;
			list.push_back(i);
		}
		return list;
	};

	auto place = [&](const sp<BattleUnit> &u, Vec3<int> spot)
	{
		u->position = map->getTile(spot.x, spot.y, spot.z)->getRestingPosition(u->isLarge());
		markPlaced(u);
	};

	for (int pass = 0; pass < PASSES; pass++)
	{
		const bool relaxEdge = pass > 1;
		const bool relaxOccupation = pass > 2;
		for (int group = 0; group < 3; group++)
		{
			for (auto &u : pending)
			{
				if (u->position != NOT_PLACED || groupOf(u) != group)
					continue;
				bool large = u->isLarge();
				// First pass: only large aliens go before the others
				if (pass == 0 && group == 1 && !large)
					continue;
				bool flyer = u->canFly();
				if (pass == 0)
				{
					for (auto &m : pending)
					{
						if (m == u || m->position != NOT_PLACED || m->owner != u->owner ||
						    m->squadNumber != u->squadNumber)
							continue;
						large = large || m->isLarge();
						flyer = flyer && m->canFly();
					}
				}

				auto type = (SpawnType)group;
				auto blocks = eligible(u, type, large, flyer, relaxEdge, relaxOccupation);
				if (blocks.empty() && type == SpawnType::Enemy && !relaxEdge)
				{
					blocks = eligible(u, type, large, flyer, true, relaxOccupation);
				}
				if (blocks.empty() && type == SpawnType::Player && !relaxOccupation)
				{
					blocks = eligible(u, type, large, flyer, relaxEdge, true);
				}
				// Then the other spawn types in turn
				for (int k = 1; k < 3 && blocks.empty(); k++)
				{
					type = (SpawnType)((group + k) % 3);
					blocks = eligible(u, type, large, flyer, relaxEdge, relaxOccupation);
				}
				if (blocks.empty())
					continue;

				int total = 0;
				for (auto i : blocks)
					total += losBlocks[i]->spawn_priority;

				sp<BattleMapSector::LineOfSightBlock> block;
				size_t blockIndex = 0;
				for (int pick = 0; pick <= MAX_BLOCK_PICKS && u->position == NOT_PLACED; pick++)
				{
					int roll = randBoundsInclusive(state.rng, 0, total);
					for (auto i : blocks)
					{
						roll -= losBlocks[i]->spawn_priority;
						if (roll < 1)
						{
							blockIndex = i;
							break;
						}
					}
					block = losBlocks[blockIndex];
					Vec3<int> spot;
					if (findSpot(u, block, spot))
						place(u, spot);
				}
				if (u->position == NOT_PLACED)
					continue;

				// Squadmates go into the same block or its neighbours; the Spawning Chamber's
				// eggs and Queenspawn keep to their own blocks (doc/battle-maps-spec.md
				// section 12)
				for (auto &m : pending)
				{
					if (m->position != NOT_PLACED || m->owner != u->owner ||
					    m->squadNumber != u->squadNumber || fixedPriority(m))
						continue;
					Vec3<int> spot;
					if (findSpot(m, block, spot))
					{
						place(m, spot);
						continue;
					}
					const size_t count = losBlocks.size();
					for (size_t j = 0; j < count; j++)
					{
						if (j == blockIndex || !linkAvailable[blockIndex + j * count])
							continue;
						auto &n = losBlocks[j];
						if ((large && !n->spawn_large_units) ||
						    (!flyer && !n->spawn_walking_units) || unitsInBlock(n, m->owner))
							continue;
						if (findSpot(m, n, spot))
						{
							place(m, spot);
							block = n;
							blockIndex = j;
							break;
						}
					}
				}
			}
		}
	}

	// Units with no spot are left out. The player's agents simply stay where they were; anyone
	// else is lost
	std::list<sp<BattleUnit>> unplaced;
	bool playerPlaced = false;
	for (auto &u : pending)
	{
		if (u->position == NOT_PLACED)
			unplaced.push_back(u);
		else if (u->owner == player)
			playerPlaced = true;
	}
	if (!playerPlaced)
	{
		// The original calls the battle off here; OpenApoc falls back to its own placement
		LogWarning("No X-COM unit could be deployed the original's way");
		return false;
	}
	for (auto &u : unplaced)
	{
		LogInfo("Unit {0} ({1}) could not be deployed and is left out", u->id, u->agent->type.id);
		u->removeFromSquad(*this);
		if (u->owner != player)
		{
			u->agent->die(state, true);
			u->agent->destroy();
			state.agentsDeathNote.insert(u->agent.id);
		}
		u->agent->unit.clear();
		u->destroy();
		units.erase(u->id);
	}
	return true;
}

void Battle::initialUnitSpawn(GameState &state)
{
	class SpawnBlock
	{
	  public:
		// true = walker, false = flyer
		std::map<bool, std::set<Vec3<int>>> positions;
		Vec3<int> start;
		Vec3<int> end;
	};
	class SpawnKey
	{
	  public:
		SpawnType spawnType = SpawnType::Player;
		UnitSize unitSize = UnitSize::Small;
		UnitMovement unitMovement = UnitMovement::Walking;
		bool lowPriority = false;
		SpawnKey() = default;
		SpawnKey(SpawnType spawnType, UnitSize unitSize, UnitMovement unitMovement,
		         bool lowPriority)
		    : spawnType(spawnType), unitSize(unitSize), unitMovement(unitMovement),
		      lowPriority(lowPriority)
		{
		}
		bool operator<(const SpawnKey &other) const
		{
			return std::tie(spawnType, unitSize, unitMovement, lowPriority) <
			       std::tie(other.spawnType, other.unitSize, other.unitMovement, other.lowPriority);
		}
	};

	// Spawn maps for specific units of specific orgs
	std::map<SpawnKey, std::list<sp<SpawnBlock>>> spawnMaps;
	// Spawn maps for units of different type (spawn aliens in civ spots etc.)
	std::map<SpawnKey, std::list<sp<SpawnBlock>>> spawnInverse;
	// Other blocks that have 0 spawn priority, to be used when all others are exhausted
	std::list<sp<SpawnBlock>> spawnOther;
	// Spawn types belonging to organisations
	// (X-Com -> Player, Security/Alien -> Enemy, Civ -> Civ)
	std::map<StateRef<Organisation>, SpawnType> spawnTypeMap;

	// Fill organisation -> spawnType maps
	for (auto &o : participants)
	{
		SpawnType spawnType = SpawnType::Enemy;
		if (mission_type == MissionType::BaseDefense)
		{
			// The base map keeps the original's types: defenders in the civilian blocks,
			// attackers in the player blocks
			spawnType = o == state.getPlayer() ? SpawnType::Civilian : SpawnType::Player;
		}
		else if (o == state.getPlayer())
		{
			spawnType = SpawnType::Player;
		}
		else if (o == state.getCivilian())
		{
			spawnType = SpawnType::Civilian;
		}
		spawnTypeMap[o] = spawnType;
	}

	// Fill spawn blocks
	std::vector<sp<SpawnBlock>> spawnBlocks;
	for (size_t i = 0; i < losBlocks.size(); i++)
	{
		auto sb = mksp<SpawnBlock>();
		auto &lb = losBlocks[i];
		for (int x = lb->start.x; x < lb->end.x; x++)
		{
			for (int y = lb->start.y; y < lb->end.y; y++)
			{
				auto tile = map->getTile(x, y, lb->start.z);
				if (tile->getPassable(false, 32))
				{
					sb->positions[false].emplace(x, y, lb->start.z);
					if (tile->getCanStand())
					{
						sb->positions[true].emplace(x, y, lb->start.z);
					}
				}
			}
		}
		sb->start = lb->start;
		sb->end = lb->end;
		spawnBlocks.push_back(sb);

		if (lb->spawn_priority == 0)
		{
			spawnOther.push_back(sb);
			continue;
		}
		for (int j = 0; j < lb->spawn_priority; j++)
		{
			spawnMaps[{lb->spawn_type, lb->spawn_large_units ? UnitSize::Large : UnitSize::Small,
			           lb->spawn_walking_units ? UnitMovement::Walking : UnitMovement::Flying,
			           lb->low_priority}]
			    .push_back(sb);
			spawnMaps[{lb->spawn_type, lb->spawn_large_units ? UnitSize::Large : UnitSize::Small,
			           UnitMovement::Any, lb->low_priority}]
			    .push_back(sb);
			spawnMaps[{lb->spawn_type, UnitSize::Any,
			           lb->spawn_walking_units ? UnitMovement::Walking : UnitMovement::Flying,
			           lb->low_priority}]
			    .push_back(sb);
			spawnMaps[{lb->spawn_type, UnitSize::Any, UnitMovement::Any, lb->low_priority}]
			    .push_back(sb);

			if (lb->also_allow_civilians)
			{
				spawnMaps[{SpawnType::Civilian,
				           lb->spawn_large_units ? UnitSize::Large : UnitSize::Small,
				           lb->spawn_walking_units ? UnitMovement::Walking : UnitMovement::Flying,
				           lb->low_priority}]
				    .push_back(sb);
				spawnMaps[{SpawnType::Civilian,
				           lb->spawn_large_units ? UnitSize::Large : UnitSize::Small,
				           UnitMovement::Any, lb->low_priority}]
				    .push_back(sb);
				spawnMaps[{SpawnType::Civilian, UnitSize::Any,
				           lb->spawn_walking_units ? UnitMovement::Walking : UnitMovement::Flying,
				           lb->low_priority}]
				    .push_back(sb);
				spawnMaps[{SpawnType::Civilian, UnitSize::Any, UnitMovement::Any, lb->low_priority}]
				    .push_back(sb);
			}

			for (int k = 0; k < 3; k++)
			{
				auto st = (SpawnType)k;
				if (st == lb->spawn_type || (st == SpawnType::Civilian && lb->also_allow_civilians))
				{
					continue;
				}
				spawnInverse[{st, lb->spawn_large_units ? UnitSize::Large : UnitSize::Small,
				              lb->spawn_walking_units ? UnitMovement::Walking
				                                      : UnitMovement::Flying,
				              lb->low_priority}]
				    .push_back(sb);
				spawnInverse[{st, lb->spawn_large_units ? UnitSize::Large : UnitSize::Small,
				              UnitMovement::Any, lb->low_priority}]
				    .push_back(sb);
				spawnInverse[{st, UnitSize::Any,
				              lb->spawn_walking_units ? UnitMovement::Walking
				                                      : UnitMovement::Flying,
				              lb->low_priority}]
				    .push_back(sb);
				spawnInverse[{st, UnitSize::Any, UnitMovement::Any, lb->low_priority}].push_back(
				    sb);
			}
		}
	}

	// Spawn agents with spawn locations provided
	for (auto &u : units)
	{
		if (u.second->retreated || spawnLocations[u.second->agent->type].empty())
		{
			continue;
		}
		auto pos = pickRandom(state.rng, spawnLocations[u.second->agent->type]);
		spawnLocations[u.second->agent->type].remove(pos);
		if (u.second->isLarge())
		{
			pos.x = std::max(pos.x, 1);
			pos.y = std::max(pos.y, 1);
			pos.z = std::min(pos.z, map->size.z - 2);
		}
		auto tile = map->getTile(pos.x, pos.y, pos.z);
		u.second->position = tile->getRestingPosition(u.second->isLarge());
	}

	// Deploy as the original does
	const bool deployedAsOriginal = initialUnitSpawnOriginal(state);

	// Actually spawn agents
	for (auto &f : state.current_battle->forces)
	{
		if (deployedAsOriginal)
		{
			break;
		}
		// Note if we need to spawn non-combatants at civilian spots
		bool baseDefendingSide =
		    state.current_battle->mission_type == Battle::MissionType::BaseDefense &&
		    f.first == state.current_battle->currentPlayer;

		// All units to spawn, grouped by squads, squadless in the back
		std::list<std::list<sp<BattleUnit>>> unitGroupsToSpawn;
		// Add squadless
		unitGroupsToSpawn.emplace_back();
		for (auto &u : units)
		{
			if (u.second->owner == f.first && u.second->squadNumber == -1 &&
			    u.second->position == Vec3<float>{-1.0, -1.0, -1.0})
			{
				unitGroupsToSpawn.front().push_back(u.second);
			}
		}
		// Add squads
		for (auto &s : f.second.squads)
		{
			unitGroupsToSpawn.emplace_front();
			for (auto &u : s.units)
			{
				if (u->position == Vec3<float>{-1.0, -1.0, -1.0})
				{
					unitGroupsToSpawn.front().push_back(u);
				}
			}
		}
		// Go through groups and spawn
		for (auto &list : unitGroupsToSpawn)
		{
			auto &unitsToSpawn = list;

			while (unitsToSpawn.size() > 0)
			{
				// Determine what kind of units we're trying to spawn
				bool needWalker = false;
				bool needLarge = false;
				bool requestCivilian = false;
				for (auto &u : unitsToSpawn)
				{
					if (u->isLarge())
					{
						needLarge = true;
					}
					if (!u->canFly())
					{
						needWalker = true;
					}
					if (baseDefendingSide && !u->agent->type->inventory)
					{
						requestCivilian = true;
					}
				}

				// Make a list of priorities, in which order will we try to find a block
				sp<SpawnBlock> block = nullptr;
				std::list<std::list<sp<SpawnBlock>> *> priorityList;
				auto spawnType = requestCivilian ? SpawnType::Civilian : spawnTypeMap[{f.first}];
				if (needWalker && needLarge)
				{
					priorityList.push_back(
					    &spawnMaps[{spawnType, UnitSize::Large, UnitMovement::Walking, false}]);
					priorityList.push_back(
					    &spawnMaps[{spawnType, UnitSize::Large, UnitMovement::Walking, true}]);
					priorityList.push_back(
					    &spawnInverse[{spawnType, UnitSize::Large, UnitMovement::Walking, false}]);
					priorityList.push_back(
					    &spawnInverse[{spawnType, UnitSize::Large, UnitMovement::Walking, true}]);

					priorityList.push_back(
					    &spawnMaps[{spawnType, UnitSize::Large, UnitMovement::Flying, false}]);
					priorityList.push_back(
					    &spawnMaps[{spawnType, UnitSize::Large, UnitMovement::Flying, true}]);
					priorityList.push_back(
					    &spawnInverse[{spawnType, UnitSize::Large, UnitMovement::Flying, false}]);
					priorityList.push_back(
					    &spawnInverse[{spawnType, UnitSize::Large, UnitMovement::Flying, true}]);

					priorityList.push_back(
					    &spawnMaps[{spawnType, UnitSize::Small, UnitMovement::Walking, false}]);
					priorityList.push_back(
					    &spawnMaps[{spawnType, UnitSize::Small, UnitMovement::Walking, true}]);
					priorityList.push_back(
					    &spawnInverse[{spawnType, UnitSize::Small, UnitMovement::Walking, false}]);
					priorityList.push_back(
					    &spawnInverse[{spawnType, UnitSize::Small, UnitMovement::Walking, true}]);

					priorityList.push_back(
					    &spawnMaps[{spawnType, UnitSize::Small, UnitMovement::Flying, false}]);
					priorityList.push_back(
					    &spawnMaps[{spawnType, UnitSize::Small, UnitMovement::Flying, true}]);
					priorityList.push_back(
					    &spawnInverse[{spawnType, UnitSize::Small, UnitMovement::Flying, false}]);
					priorityList.push_back(
					    &spawnInverse[{spawnType, UnitSize::Small, UnitMovement::Flying, true}]);
				}
				else if (needLarge)
				{
					priorityList.push_back(
					    &spawnMaps[{spawnType, UnitSize::Large, UnitMovement::Any, false}]);
					priorityList.push_back(
					    &spawnMaps[{spawnType, UnitSize::Large, UnitMovement::Any, true}]);
					priorityList.push_back(
					    &spawnInverse[{spawnType, UnitSize::Large, UnitMovement::Any, false}]);
					priorityList.push_back(
					    &spawnInverse[{spawnType, UnitSize::Large, UnitMovement::Any, true}]);

					priorityList.push_back(
					    &spawnMaps[{spawnType, UnitSize::Small, UnitMovement::Any, false}]);
					priorityList.push_back(
					    &spawnMaps[{spawnType, UnitSize::Small, UnitMovement::Any, true}]);
					priorityList.push_back(
					    &spawnInverse[{spawnType, UnitSize::Small, UnitMovement::Any, false}]);
					priorityList.push_back(
					    &spawnInverse[{spawnType, UnitSize::Small, UnitMovement::Any, true}]);
				}
				else if (needWalker)
				{
					priorityList.push_back(
					    &spawnMaps[{spawnType, UnitSize::Any, UnitMovement::Walking, false}]);
					priorityList.push_back(
					    &spawnMaps[{spawnType, UnitSize::Any, UnitMovement::Walking, true}]);
					priorityList.push_back(
					    &spawnInverse[{spawnType, UnitSize::Any, UnitMovement::Walking, false}]);
					priorityList.push_back(
					    &spawnInverse[{spawnType, UnitSize::Any, UnitMovement::Walking, true}]);

					priorityList.push_back(
					    &spawnMaps[{spawnType, UnitSize::Any, UnitMovement::Flying, false}]);
					priorityList.push_back(
					    &spawnMaps[{spawnType, UnitSize::Any, UnitMovement::Flying, true}]);
					priorityList.push_back(
					    &spawnInverse[{spawnType, UnitSize::Any, UnitMovement::Flying, false}]);
					priorityList.push_back(
					    &spawnInverse[{spawnType, UnitSize::Any, UnitMovement::Flying, true}]);
				}
				else
				{
					priorityList.push_back(
					    &spawnMaps[{spawnType, UnitSize::Any, UnitMovement::Any, false}]);
					priorityList.push_back(
					    &spawnMaps[{spawnType, UnitSize::Any, UnitMovement::Any, true}]);
					priorityList.push_back(
					    &spawnInverse[{spawnType, UnitSize::Any, UnitMovement::Any, false}]);
					priorityList.push_back(
					    &spawnInverse[{spawnType, UnitSize::Any, UnitMovement::Any, true}]);
				}
				priorityList.push_back(&spawnOther);

				// Select a block randomly
				for (auto &l : priorityList)
				{
					if (l->size() == 0)
						continue;
					block = pickRandom(state.rng, *l);
					if (block)
						break;
				}

				// If there is no block then just spawn anywhere
				if (!block)
				{
					LogWarning("Map has not enough blocks with spawn points!?!?!?");

					for (int x = 0; x < size.x; x++)
					{
						for (int y = 0; y < size.y; y++)
						{
							for (int z = 0; z < size.z; z++)
							{
								auto tile = map->getTile(x, y, z);
								auto u = unitsToSpawn.back();
								if (!tile->getPassable(u->isLarge(),
								                       u->agent->type->bodyType->maxHeight) ||
								    (!u->canFly() && !tile->getCanStand(u->isLarge())))
								{
									continue;
								}
								u->position = tile->getRestingPosition(u->isLarge());
								unitsToSpawn.pop_back();
								if (unitsToSpawn.empty())
									break;
							}
							if (unitsToSpawn.empty())
								break;
						}
						if (unitsToSpawn.empty())
							break;
					}

					if (unitsToSpawn.size() > 0)
					{
						LogError("Map has not big enough to spawn all units!?!?!?");
						return;
					}
					continue;
				} // end of spawning units anywhere in case we can't find a block

				// Spawn units within a block
				int numSpawned = 0;
				if (!block->positions[needWalker].empty())
				{
					auto spawnPos = pickRandom(state.rng, block->positions[needWalker]);
					int z = spawnPos.z;
					int offset = 0;
					bool stopSpawning = false;
					// While we're not completely out of bounds for this block
					// Keep enlarging the offset and spawning units
					while (spawnPos.x - offset >= block->start.x ||
					       spawnPos.y - offset >= block->start.y ||
					       spawnPos.x + offset < block->end.x || spawnPos.y + offset < block->end.y)
					{
						for (int x = spawnPos.x - offset; x <= spawnPos.x + offset; x++)
						{
							for (int y = spawnPos.y - offset; y <= spawnPos.y + offset; y++)
							{
								auto pos = Vec3<int>{x, y, z};
								if (block->positions[needWalker].find(pos) ==
								    block->positions[needWalker].end())
									continue;

								auto tile = map->getTile(pos);
								auto u = unitsToSpawn.back();
								if (!tile->getPassable(u->isLarge(),
								                       u->agent->type->bodyType->maxHeight) ||
								    (!u->canFly() && !tile->getCanStand(u->isLarge())))
								{
									continue;
								}
								u->position = tile->getRestingPosition(u->isLarge());
								// Clear positions from list
								if (u->isLarge())
								{
									for (int dx = -1; dx <= 0; dx++)
									{
										for (int dy = -1; dy <= 0; dy++)
										{
											auto nPos = pos + Vec3<int>{dx, dy, 0};
											if (block->positions[false].find(nPos) !=
											    block->positions[false].end())
											{
												block->positions[false].erase(nPos);
											}
											if (block->positions[true].find(nPos) !=
											    block->positions[true].end())
											{
												block->positions[true].erase(nPos);
											}
										}
									}
								}
								else
								{
									if (block->positions[false].find(pos) !=
									    block->positions[false].end())
									{
										block->positions[false].erase(pos);
									}
									if (block->positions[true].find(pos) !=
									    block->positions[true].end())
									{
										block->positions[true].erase(pos);
									}
								}
								// FIXME: Consider prone units
								/*
								((!u->agent->isBodyStateAllowed(BodyState::Standing) &&
								!u->agent->isBodyStateAllowed(BodyState::Flying) &&
								!u->agent->isBodyStateAllowed(BodyState::Kneeling)) &&
								!u->canProne(...)
								*/
								unitsToSpawn.pop_back();
								numSpawned++;
								if (unitsToSpawn.empty()
								    // This makes us spawn every civilian and loner individually
								    // Except X-Com scientists
								    || (numSpawned > 0 && !requestCivilian &&
								        (u->getAIType() == AIType::None ||
								         u->getAIType() == AIType::Loner ||
								         u->getAIType() == AIType::Civilian)))
								{
									stopSpawning = true;
									break;
								}
							}
							if (stopSpawning)
								break;
						}
						if (stopSpawning)
							break;
						offset++;
					} // end of spawning within a block cycle
				} // end of if we have a position in a set

				// If failed to spawn anything, then this block is no longer appropriate
				if (numSpawned == 0)
				{
					for (auto &l : spawnMaps)
					{
						while (true)
						{
							auto pos = std::find(l.second.begin(), l.second.end(), block);
							if (pos == l.second.end())
								break;
							l.second.erase(pos);
						}
					}
					for (auto &l : spawnInverse)
					{
						while (true)
						{
							auto pos = std::find(l.second.begin(), l.second.end(), block);
							if (pos == l.second.end())
								break;
							l.second.erase(pos);
						}
					}
					{
						while (true)
						{
							auto pos = std::find(spawnOther.begin(), spawnOther.end(), block);
							if (pos == spawnOther.end())
								break;
							spawnOther.erase(pos);
						}
					}
				} // finished erasing filled block
			}
		}
	}

	// Turn units towards map centre
	// Also make sure they're facing in a valid direction
	// And stand in a valid pose
	for (auto &p : units)
	{
		auto u = p.second;
		int x_diff = (int)(u->position.x - size.x / 2);
		int y_diff = (int)(u->position.y - size.y / 2);
		if (std::abs(x_diff) > std::abs(y_diff))
		{
			if (x_diff > 0)
			{
				u->facing.x = -1;
			}
			else
			{
				u->facing.x = 1;
			}
		}
		else
		{
			if (y_diff > 0)
			{
				u->facing.y = -1;
			}
			else
			{
				u->facing.y = 1;
			}
		}
		// Facing
		if (!u->agent->isFacingAllowed(u->facing))
		{
			u->facing = pickRandom(state.rng, *u->agent->getAllowedFacings());
		}
		// Stance
		u->setBodyState(state, u->agent->type->bodyType->getFirstAllowedState());
		if (config().getBool("OpenApoc.NewFeature.RunAndKneel") && u->owner == state.getPlayer())
		{
			u->setKneelingMode(KneelingMode::Kneeling);
			u->setMovementMode(MovementMode::Running);
		}
		else
		{
			if (u->current_body_state == BodyState::Kneeling ||
			    u->current_body_state == BodyState::Prone)
			{
				u->setMovementMode(MovementMode::Prone);
			}
			else
			{
				u->setMovementMode(MovementMode::Walking);
			}
		}
		// Miscellaneous
		u->beginTurn(state);
		u->resetGoal();
	}
}

void Battle::setMode(Mode mode) { this->mode = mode; }

sp<Doodad> Battle::placeDoodad(StateRef<DoodadType> type, Vec3<float> position)
{
	auto doodad = mksp<Doodad>(position, type);
	if (map)
	{
		map->addObjectToMap(doodad);
	}
	this->doodads.push_back(doodad);
	return doodad;
}

sp<BattleUnit> Battle::spawnUnit(GameState &state, StateRef<Organisation> owner,
                                 StateRef<AgentType> agentType, Vec3<float> position,
                                 Vec2<int> facing, BodyState curState, BodyState tarState)
{
	auto agent = state.agent_generator.createAgent(state, owner, agentType);
	// Units created during a battle are scaled like the others (spec section 12)
	agent->applyDifficultyScaling(state);
	agent->city = state.current_city;
	auto unit = state.current_battle->placeUnit(state, agent, position);
	unit->falling = true;
	if (facing.x == 0 && facing.y == 0)
	{
		if (agentType->bodyType->allowed_facing.empty())
		{
			facing = {randBoundsInclusive(state.rng, 0, 1), randBoundsInclusive(state.rng, 0, 1)};
			if (facing.x == 0 && facing.y == 0)
			{
				facing.y = 1;
			}
		}
		else
		{
			facing =
			    pickRandom(state.rng, agentType->bodyType->allowed_facing.at(agent->appearance));
		}
	}
	unit->setFacing(state, facing);
	unit->setBodyState(state, curState);
	unit->setMission(state, BattleUnitMission::changeStance(*unit, tarState));
	unit->assignToSquad(*state.current_battle);
	unit->refreshUnitVisibilityAndVision(state);

	unit->strategyImages = state.battle_common_image_list->strategyImages;
	unit->burningDoodad = state.battle_common_image_list->burningDoodad;
	unit->genericHitSounds = state.battle_common_sample_list->genericHitSounds;
	unit->psiSuccessSounds = state.battle_common_sample_list->psiSuccessSounds;
	unit->psiFailSounds = state.battle_common_sample_list->psiFailSounds;

	return unit;
}

sp<BattleExplosion> Battle::addExplosion(GameState &state, Vec3<int> position,
                                         StateRef<DoodadType> doodadType,
                                         StateRef<DamageType> damageType, int power,
                                         int depletionRate, StateRef<Organisation> ownerOrg,
                                         StateRef<BattleUnit> ownerUnit)
{
	// Doodad
	if (!doodadType)
	{
		doodadType = {&state, "DOODAD_30_EXPLODING_PAYLOAD"};
	}
	placeDoodad(doodadType, position);
	// An explosion lets every unit react to its owner, seen or not (doc/battle-behaviour-spec.md
	// 1)
	if (mode == Mode::TurnBased && ownerUnit)
	{
		for (auto &u : units)
		{
			giveInterruptChanceToUnit(state, ownerUnit, {&state, u.first},
			                          ownerUnit->agent->getReactionValue());
		}
	}

	// Sound
	if (!damageType->explosionSounds.empty())
	{
		fw().soundBackend->playSample(pickRandom(state.rng, damageType->explosionSounds), position);
	}

	// Explosion (doc/explosions-and-hazards-spec.md 2.1)
	auto explosion = mksp<BattleExplosion>(
	    position, damageType, power, depletionRate,
	    config().getBool("OpenApoc.NewFeature.InstantExplosionDamage"), ownerOrg, ownerUnit);
	explosion->placeDoodads(state);
	explosions.insert(explosion);
	return explosion;
}

sp<BattleUnit> Battle::placeUnit(GameState &state, StateRef<Agent> agent)
{
	auto unit = mksp<BattleUnit>();
	UString id = BattleUnit::generateObjectID(state);
	unit->id = id;
	unit->agent = agent;
	unit->strategyImages = state.battle_common_image_list->strategyImages;
	unit->genericHitSounds = state.battle_common_sample_list->genericHitSounds;
	unit->squadNumber = -1;
	unit->cloakTicksAccumulated = CLOAK_TICKS_REQUIRED_UNIT;
	unit->initCryTimer(state);
	unit->position = {-1.0, -1.0, -1.0};
	// A chrysalis lies along x with an odd unit number and along y with an even one, as in the
	// original (doc/battle-vision-spec.md 6.3); its two looks are the two ways it lies
	if (agent->type.id == "AGENTTYPE_CHRYSALIS" && agent->type->appearance_count == 2)
	{
		agent->appearance = unit->sightSlot() % 2 == 1 ? 1 : 0;
	}
	units[id] = unit;
	unit->init(state);
	return unit;
}

sp<BattleUnit> Battle::placeUnit(GameState &state, StateRef<Agent> agent, Vec3<float> position)
{
	auto u = placeUnit(state, agent);
	if (map && u->isLarge())
	{
		position.x = std::max(position.x, 1.0f);
		position.y = std::max(position.y, 1.0f);
		position.z = std::min(position.z, (float)map->size.z - 2.0f);
	}
	u->position = position;
	if (map)
	{
		map->addObjectToMap(u);
	}
	return u;
}

sp<BattleDoor> Battle::addDoor(GameState &state)
{
	auto door = mksp<BattleDoor>();
	UString id = BattleDoor::generateObjectID(state);
	door->id = id;
	door->doorSound = state.battle_common_sample_list->door;
	doors[id] = door;
	return door;
}

void Battle::markItemLeft(GameState &state, BattleItem &item, BattleUnit &unit, bool viewers)
{
	item.seenBy.insert(unit.owner);
	if (!viewers)
	{
		return;
	}
	const StateRef<BattleUnit> ref = {&state, unit.id};
	for (auto &[org, seen] : visibleUnits)
	{
		if (seen.find(ref) != seen.end())
		{
			item.seenBy.insert(org);
		}
	}
}

sp<BattleItem> Battle::placeItem(GameState &state, sp<AEquipment> item, Vec3<float> position)
{
	auto bitem = mksp<BattleItem>();
	bitem->strategySprite = state.battle_common_image_list->strategyImages->at(480);
	bitem->item = item;
	item->ownerItem = bitem;
	if (item->ownerUnit)
	{
		bitem->owner = item->ownerUnit->owner;
	}
	else if (item->ownerAgent)
	{
		bitem->owner = item->ownerAgent->owner;
	}
	else
	{
		bitem->owner = item->ownerOrganisation;
	}
	bitem->position = position;
	if (map)
	{
		map->addObjectToMap(bitem);
	}
	items.push_back(bitem);
	return bitem;
}

sp<BattleScanner> Battle::addScanner(GameState &state, AEquipment &item)
{
	auto scanner = mksp<BattleScanner>();
	UString id = BattleScanner::generateObjectID(state);
	item.battleScanner = {&state, id};
	scanner->holder = item.ownerAgent->unit;
	scanner->lastPosition = scanner->holder->position;
	// The original takes a first snapshot when it starts showing a holder's scanner
	scanner->snapshot = scanner->takeSnapshot(state);
	scanner->previousSnapshot = scanner->snapshot;
	scanners[id] = scanner;
	return scanner;
}

void Battle::removeScanner(GameState &state, AEquipment &item)
{
	state.current_battle->scanners.erase(item.battleScanner.id);
	item.battleScanner.clear();
}

void Battle::updateProjectiles(GameState &state, unsigned int ticks)
{
	for (auto it = this->projectiles.begin(); it != this->projectiles.end();)
	{
		auto p = *it++;
		p->update(state, ticks);
	}
	// Since projectiles can kill projectiles just kill everyone in the end
	std::set<std::tuple<sp<Projectile>, bool, bool>> deadProjectiles;
	for (auto &p : projectiles)
	{
		notifyAction(p->position);
		auto c = p->checkProjectileCollision(*map);
		if (c)
		{
			// Alert intended unit that he's on fire
			auto unit = c.projectile->trackedUnit;
			if (unit)
			{
				unit->notifyUnderFire(state, c.projectile->firerPosition,
				                      c.projectile->firerUnit->owner == unit->owner ||
				                          visibleUnits[unit->owner].find(c.projectile->firerUnit) !=
				                              visibleUnits[unit->owner].end());
			}
			// Handle collision
			bool playSound = true;
			bool displayDoodad = true;
			if (c.projectile->damageType->explosive)
			{
				displayDoodad = false;
			}
			else
			{
				switch (c.obj->getType())
				{
					case TileObject::Type::Unit:
					{
						auto unit =
						    std::static_pointer_cast<TileObjectBattleUnit>(c.obj)->getUnit();
						displayDoodad = !unit->handleCollision(state, c);
						playSound = false;
						break;
					}
					case TileObject::Type::Ground:
					case TileObject::Type::LeftWall:
					case TileObject::Type::RightWall:
					case TileObject::Type::Feature:
					{
						auto mapPartTile = std::static_pointer_cast<TileObjectBattleMapPart>(c.obj);
						displayDoodad = !mapPartTile->getOwner()->handleCollision(state, c);
						playSound = displayDoodad;
						break;
					}
					default:
						LogError("Collision with non-collidable object");
				}
			}
			deadProjectiles.emplace(c.projectile->shared_from_this(), displayDoodad, playSound);
		}
	}
	// Kill projectiles that collided
	for (auto &p : deadProjectiles)
	{
		std::get<0>(p)->die(state, std::get<1>(p), std::get<2>(p));
	}
}

void Battle::updateVision(GameState &state)
{
	std::set<sp<BattleUnit>> unitsToUpdate;
	for (auto &entry : units)
	{
		auto unit = entry.second;
		if (!unit->isConscious())
		{
			continue;
		}
		for (auto &pos : tilesChangedForVision)
		{
			auto vec = pos - (Vec3<int>)unit->position;
			// Quick check it's to the right side of us and in range
			// FIXME: Should we check more thoroughly to save CPU time (probably)?
			if ((vec.x > 0 && unit->facing.x < 0) || (vec.y > 0 && unit->facing.y < 0) ||
			    (vec.x < 0 && unit->facing.x > 0) || (vec.y < 0 && unit->facing.y > 0) ||
			    (vec.x * vec.x + vec.y * vec.y + vec.z * vec.z > 400))
			{
				continue;
			}
			unitsToUpdate.insert(unit);
			break;
		}
	}
	for (auto &unit : unitsToUpdate)
	{
		unit->refreshUnitVision(state);
	}
	tilesChangedForVision.clear();
}

bool findLosBlockCenter(TileMap &map, BattleUnitType type,
                        const BattleMapSector::LineOfSightBlock &lb, Vec3<int> center,
                        Vec3<int> &closestValidPos)
{
	bool large = type == BattleUnitType::LargeFlyer || type == BattleUnitType::LargeWalker;
	bool flying = type == BattleUnitType::LargeFlyer || type == BattleUnitType::SmallFlyer;
	int height = large ? 70 : 32;
	int dist = -1;
	bool somethingHappened;
	do
	{
		dist++;
		somethingHappened = false;
		for (int dx = -dist; dx <= dist; dx++)
		{
			int x = center.x + dx;
			if (x < lb.start.x || x >= lb.end.x)
			{
				continue;
			}
			for (int dy = -dist; dy <= dist; dy++)
			{
				int y = center.y + dy;
				if (y < lb.start.y || y >= lb.end.y)
				{
					continue;
				}
				for (int dz = -dist; dz <= dist; dz++)
				{
					int z = center.z + dz;
					if (z < lb.start.z || z >= lb.end.z)
					{
						continue;
					}
					// At least one coord must be at the edge so that we don't re-check already
					// checked points
					if (std::abs(dx) != dist && std::abs(dy) != dist && std::abs(dz) != dist)
					{
						continue;
					}
					somethingHappened = true;

					auto t = map.getTile(x, y, z);
					if (t->getPassable(large, height) && (flying || t->getCanStand(large)))
					{
						closestValidPos = {x, y, z};
						return true;
					}
				}
			}
		}
	} while (somethingHappened);

	return false;
}

void Battle::updatePathfinding(GameState &, unsigned int ticks)
{
	// Throttling updates so that big explosions won't lag
	static const int LIMIT_PER_TICK = 10;

	// How much attempts are given to the pathfinding until giving up and concluding that
	// there is no path between two sectors. This is a multiplier for "distance", which is
	// a minimum number of iterations required to pathfind between two locations
	static const int PATH_ITERATION_LIMIT_MULTIPLIER = 2;

	// How much can resulting path differ from optimal path
	static const int PATH_COST_LIMIT_MULTIPLIER = 2;

	int lbCount = losBlocks.size();
	auto &mapRef = *map;

	// Fill up map of helpers
	// It would be appropriate to use a std::map here, alas, it doesn't work when there's
	// no default constructor available, so I have to use this kludge
	std::vector<BattleUnitTileHelper> helperMap = {BattleUnitTileHelper(mapRef, (BattleUnitType)0),
	                                               BattleUnitTileHelper(mapRef, (BattleUnitType)1),
	                                               BattleUnitTileHelper(mapRef, (BattleUnitType)2),
	                                               BattleUnitTileHelper(mapRef, (BattleUnitType)3)};

	// First update all center positions
	for (int i = 0; i < lbCount; i++)
	{
		if (!blockNeedsUpdate[i])
		{
			continue;
		}
		blockNeedsUpdate[i] = false;

		// Mark all paths including this block as needing an update
		for (int j = 0; j < lbCount; j++)
		{
			if (linkAvailable[i + lbCount * j])
			{
				linkNeedsUpdate[std::min(i, j) + std::max(i, j) * lbCount] = true;
			}
		}

		// Find closest to center valid position for every kind of unit
		auto &lb = *losBlocks[i];
		auto center = (lb.start + lb.end) / 2;
		for (auto &type : BattleUnitTypeList)
		{
			blockAvailable[type][i] =
			    findLosBlockCenter(mapRef, type, lb, center, blockCenterPos[type][i]);
		}
	}

	int updatesRemaining = ticks > 0 ? LIMIT_PER_TICK * ticks : -1;

	// Now update all paths
	for (int i = 0; i < lbCount - 1; i++)
	{
		for (int j = i + 1; j < lbCount; j++)
		{
			if (!linkNeedsUpdate[i + j * lbCount])
			{
				continue;
			}
			if (updatesRemaining > 0)
			{
				updatesRemaining--;
				if (updatesRemaining == 0)
				{
					return;
				}
			}
			linkNeedsUpdate[i + j * lbCount] = false;

			// Update link for every kind of unit
			for (auto &type : BattleUnitTypeList)
			{
				// Do not try if one of blocks is unavailable
				if (!blockAvailable[type][i] || !blockAvailable[type][j])
				{
					linkCost[type][i + j * lbCount] = -1;
					linkCost[type][j + i * lbCount] = -1;
					continue;
				}

				// See if path from one center to another center is possible
				// within reasonable number of attempts
				int dX = std::abs(blockCenterPos[type][i].x - blockCenterPos[type][j].x);
				int dY = std::abs(blockCenterPos[type][i].y - blockCenterPos[type][j].y);
				int dZ = std::abs(blockCenterPos[type][i].z - blockCenterPos[type][j].z);
				int distance = (dX + dY + dZ + std::max(dX, std::max(dY, dZ))) / 2;

				float cost = 0.0f;

				auto path = mapRef.findShortestPath(
				    blockCenterPos[type][i], blockCenterPos[type][j],
				    distance * PATH_ITERATION_LIMIT_MULTIPLIER, helperMap[(int)type], false, true,
				    true, true, &cost, distance * 4 * PATH_COST_LIMIT_MULTIPLIER);

				if (path.empty() || (*path.rbegin()) != blockCenterPos[type][j])
				{
					linkCost[type][i + j * lbCount] = -1;
					linkCost[type][j + i * lbCount] = -1;
				}
				else
				{
					linkCost[type][i + j * lbCount] = (int)cost;
					linkCost[type][j + i * lbCount] = (int)cost;
				}
			}
		}
	}
}

void Battle::update(GameState &state, unsigned int ticks)
{

	if (missionEndTimer > 0)
	{
		// The delay starts once nothing is in flight or exploding (doc/battle-end-spec.md 7)
		if (missionEndTimer > 1 || (projectiles.empty() && explosions.empty()))
		{
			missionEndTimer++;
		}
		ticksWithoutAction = 0;
		for (auto &p : participants)
		{
			ticksWithoutSeenAction[p] = 0;
		}
	}
	switch (mode)
	{
		case Mode::TurnBased:
		{
			updateTB(state);
			break;
		}
		case Mode::RealTime:
		{
			updateRT(state, ticks);
			break;
		}
	}
	updateProjectiles(state, ticks);
	for (auto &o : this->doors)
	{
		o.second->update(state, ticks);
	}
	for (auto it = this->doodads.begin(); it != this->doodads.end();)
	{
		auto d = *it++;
		d->update(state, ticks);
	}
	if (mode == Mode::RealTime)
	{
		BattleHazardMap::update(state, ticks);
	}
	// Turn-based flicker of hazard pictures, a new choice every 72 original ticks (spec 3.7)
	BattleHazard::flickerPeriod =
	    mode == Mode::TurnBased ? (int64_t)(state.gameTime.getTicks() / (72 * TICKS_MULTIPLIER))
	                            : -1;
	for (auto it = this->explosions.begin(); it != this->explosions.end();)
	{
		auto d = *it++;
		d->update(state, ticks);
	}
	for (auto &o : this->map_parts)
	{
		o->update(state, ticks);
	}
	for (auto it = this->items.begin(); it != this->items.end();)
	{
		auto p = *it++;
		p->update(state, ticks);
	}
	for (auto &o : this->scanners)
	{
		o.second->update(state, ticks);
	}
	for (auto &o : this->units)
	{
		o.second->update(state, ticks);
	}
	updateSightJobs(state, ticks);
	{
		auto result = aiBlock.think(state);
		for (auto &entry : result)
		{
			BattleUnit::executeGroupAIDecision(state, entry.second, entry.first);
		}
		if (!originalAI)
		{
			originalAI = mksp<BattleAIOriginal>();
			// A loaded battle: the AI carries on with what it knew when the game was saved
			if (!originalAIState.empty() && !originalAI->restoreState(state, originalAIState))
			{
				LogWarning("The saved battle AI state is not understood; the AI starts afresh");
				originalAI = mksp<BattleAIOriginal>();
			}
			originalAIState.clear();
		}
		originalAI->update(state, ticks);
	}

	// Now after we called update() for everything, we update what needs to be updated last

	// Update unit vision for units that see changes in terrain or hazards
	updateVision(state);
	updatePathfinding(state, ticks);
}

void Battle::updateTB(GameState &state)
{
	ticksWithoutAction++;
	for (auto &p : participants)
	{
		ticksWithoutSeenAction[p]++;
	}
	// Interrupt for lowmorales
	if (!lowMoraleProcessed && interruptQueue.empty() && interruptUnits.empty())
	{
		lowMoraleProcessed = true;
		for (auto &u : units)
		{
			if (u.second->owner != currentActiveOrganisation || !u.second->isConscious() ||
			    u.second->moraleState == MoraleState::Normal ||
			    u.second->agent->modified_stats.time_units == 0)
			{
				continue;
			}
			lowMoraleProcessed = false;
			ticksWithoutAction = TICKS_BEGIN_INTERRUPT;
			interruptQueue.emplace(StateRef<BattleUnit>(&state, u.first), 0);
			if (u.second->owner == currentPlayer ||
			    visibleUnits[currentPlayer].find({&state, u.first}) !=
			        visibleUnits[currentPlayer].end())
			{
				fw().pushEvent(new GameLocationEvent(GameEventType::ZoomView, u.second->position));
			}
			break;
		}
	}
	// Add units from queue to interrupt list
	if (!interruptQueue.empty() && ticksWithoutAction >= TICKS_BEGIN_INTERRUPT)
	{
		for (auto &e : interruptQueue)
		{
			interruptUnits.emplace(e.first, e.second);
		}
		interruptQueue.clear();
		notifyAction();
		turnEndAllowed = false;
	}
	// Turn end condition
	if (ticksWithoutAction >= TICKS_END_TURN)
	{
		if (interruptUnits.empty())
		{
			if (turnEndAllowed)
			{
				endTurn(state);
			}
		}
		else
		{
			// Spend remaining TUs of low morale units
			for (auto &e : interruptUnits)
			{
				if (e.first->moraleState != MoraleState::Normal)
				{
					e.first.getSp()->spendRemainingTU(state);
					e.first.getSp()->focusUnit.clear();
				}
			}
			interruptUnits.clear();
			notifyAction();
			turnEndAllowed = false;
		}
	}
}

void Battle::updateRT(GameState &state, unsigned int ticks)
{
	// Spawn reinforcements
	if (reinforcementsInterval > 0)
	{
		ticksUntilNextReinforcement -= ticks;
		while (ticksUntilNextReinforcement <= 0)
		{
			ticksUntilNextReinforcement += reinforcementsInterval;
			spawnReinforcements(state);
		}
	}
}

void Battle::updateTBBegin(GameState &state)
{
	notifyAction();
	turnEndAllowed = false;
	lowMoraleProcessed = false;

	// The original's between-rounds timers run 400 of its ticks (doc/battle-end-spec.md section 8)
	if (reinforcementsInterval > 0 && currentActiveOrganisation == locationOwner)
	{
		ticksUntilNextReinforcement -= 400 * TICKS_MULTIPLIER;
		while (ticksUntilNextReinforcement <= 0)
		{
			ticksUntilNextReinforcement += reinforcementsInterval;
			spawnReinforcements(state);
		}
	}

	for (auto &o : this->units)
	{
		if (o.second->owner == currentActiveOrganisation)
		{
			o.second->updateTB(state);
		}
	}
}

void Battle::updateTBEnd(GameState &state)
{
	// Hazard effects for the time units left (doc/explosions-and-hazards-spec.md 4.3)
	std::list<sp<BattleUnit>> endingUnits;
	for (auto &u : units)
	{
		if (u.second->owner == currentActiveOrganisation)
		{
			endingUnits.push_back(u.second);
		}
	}
	for (auto &u : endingUnits)
	{
		u->applyHazardTurnBased(state, u->agent->modified_stats.time_units);
	}
	for (auto it = this->items.begin(); it != this->items.end();)
	{
		auto p = *it++;
		if (p->owner == currentActiveOrganisation)
		{
			p->updateTB(state);
		}
	}

	// Hide units no one in our organisation sees anymore.
	for (auto it = visibleUnits[currentActiveOrganisation].begin();
	     it != visibleUnits[currentActiveOrganisation].end();)
	{
		bool someoneSees = false;

		for (const auto &u : this->units)
		{
			const auto &unit = u.second;
			if ((unit->owner == currentActiveOrganisation) &&
			    (unit->visibleUnits.find(*it) != unit->visibleUnits.end()))
			{
				someoneSees = true;
				break;
			}
		}
		if (!someoneSees)
		{
			visibleEnemies[currentActiveOrganisation].erase(*it);
			it = visibleUnits[currentActiveOrganisation].erase(it);
		}
		else
		{
			it++;
		}
	}
}

int Battle::getLosBlockID(int x, int y, int z) const
{
	if (x < 0 || y < 0 || z < 0 || x >= size.x || y >= size.y || z >= size.z)
	{
		LogError("Line of sight block asked for outside the map at {0},{1},{2}", x, y, z);
		x = glm::clamp(x, 0, size.x - 1);
		y = glm::clamp(y, 0, size.y - 1);
		z = glm::clamp(z, 0, size.z - 1);
	}
	return tileToLosBlock.at(z * size.x * size.y + y * size.x + x);
}

bool Battle::getVisible(StateRef<Organisation> org, int x, int y, int z) const
{
	return visibleTiles.at(org).at(z * size.x * size.y + y * size.x + x);
}

void Battle::setVisible(StateRef<Organisation> org, int x, int y, int z, bool val)
{
	visibleTiles[org][z * size.x * size.y + y * size.x + x] = val;
}

void Battle::queueVisionRefresh(Vec3<int> tile) { tilesChangedForVision.insert(tile); }

bool Battle::revealsMapFor(GameState &state, StateRef<Organisation> org) const
{
	return hotseat || org == state.getPlayer();
}

void Battle::updateSightJobs(GameState &state, unsigned int ticks)
{
	// The clock runs on every battle tick, in turn-based play too: the original's turn-based
	// clock (`0x27A0F0`) follows the game speed, which stays at its normal rate through both
	// sides' turns, idle or not (doc/battle-vision-spec.md 6.6)
	const uint64_t before = sightClock;
	sightClock += ticks;
	for (uint64_t count = before / TICKS_MULTIPLIER + 1; count <= sightClock / TICKS_MULTIPLIER;
	     count++)
	{
		for (auto &e : units)
		{
			auto &u = *e.second;
			if (!u.tileObject || !u.isConscious() || u.retreated)
			{
				continue;
			}
			const int slot = u.sightSlot();
			// Every unit looks at the others again once a second, besides on events (`0x64B60`,
			// doc/battle-vision-spec.md 7)
			if (slot % 36 == (int)(count % 36))
			{
				u.refreshUnitVision(state);
			}
			// Bodies and items in sight, once a second (`0x72AE0`, `0x74790`)
			if (slot % 36 == (int)(count % 36))
			{
				for (auto &b : units)
				{
					auto &body = *b.second;
					if (body.isDead() && body.owner != u.owner && body.tileObject &&
					    u.seesPoint(state, body.tileObject->getVoxelCentrePosition()))
					{
						if (originalAI)
						{
							originalAI->bodySeen(state, u.owner, body);
						}
					}
				}
				const Vec3<int> here = u.position;
				for (auto &item : items)
				{
					if (!item->tileObject || item->seenBy.find(u.owner) != item->seenBy.end())
					{
						continue;
					}
					if ((Vec3<int>)item->position == here ||
					    u.seesPoint(state, item->position + Vec3<float>{0.0f, 0.0f, 0.1f}))
					{
						item->seenBy.insert(u.owner);
					}
				}
			}
			// The terrain pass, every 1.5 seconds (the player's units only: `0x74050`)
			if (slot % 54 == (int)(count % 54) && revealsMapFor(state, u.owner))
			{
				u.calculateVisionToTerrain(state);
			}
		}
	}
}

void Battle::notifyAction(Vec3<int> location, StateRef<BattleUnit> actorUnit)
{
	ticksWithoutAction = 0;
	if (location == EventMessage::NO_LOCATION)
	{
		return;
	}
	for (auto &p : participants)
	{
		if (actorUnit && actorUnit->owner != p &&
		    visibleUnits[p].find(actorUnit) == visibleUnits[p].end())
		{
			continue;
		}
		ticksWithoutSeenAction[p] = 0;
		lastSeenActionLocation[p] = location;
	}
}

// An aborting unit is lost if it is unconscious, in contact, or seen by or in sight of a conscious
// hostile unit; everyone else gets away (doc/battle-end-spec.md section 2)
int Battle::killStrandedUnits(GameState &state, StateRef<Organisation> org, bool preview)
{
	static const std::set<TileObject::Type> mapPartSet = {
	    TileObject::Type::Ground, TileObject::Type::LeftWall, TileObject::Type::RightWall,
	    TileObject::Type::Feature};
	int countKilled = 0;

	for (auto &u : units)
	{
		auto &unit = *u.second;
		if (unit.owner != org || unit.isDead() || unit.retreated)
		{
			continue;
		}
		bool lost = unit.isUnconscious();
		// In contact: sees a conscious enemy, or is attacking
		for (auto &e : unit.visibleEnemies)
		{
			lost = lost || e->isConscious();
		}
		lost = lost || unit.isAttacking() || unit.targetUnit || unit.focusUnit;
		for (auto &h : units)
		{
			auto &enemy = *h.second;
			if (lost)
			{
				break;
			}
			if (!enemy.isConscious() ||
			    (enemy.owner->isRelatedTo(org) != Organisation::Relation::Hostile &&
			     org->isRelatedTo(enemy.owner) != Organisation::Relation::Hostile))
			{
				continue;
			}
			// Seen by it, or in its line of sight whichever way it faces
			if (enemy.visibleUnits.find({&state, u.first}) != enemy.visibleUnits.end())
			{
				lost = true;
				break;
			}
			auto c = map->findCollision(enemy.getEyeLocation(), unit.tileObject->getCenter(),
			                            mapPartSet, enemy.tileObject, true, false, VIEW_DISTANCE);
			lost = !c && !c.outOfRange;
		}
		if (lost)
		{
			countKilled++;
			if (!preview)
			{
				unit.agent->modified_stats.health = 0;
				unit.die(state);
			}
		}
	}
	return countKilled;
}

void Battle::abortMission(GameState &state)
{
	killStrandedUnits(state, currentPlayer);
	auto player = state.getPlayer();
	for (auto &u : units)
	{
		if (u.second->owner == u.second->agent->owner && u.second->owner == player &&
		    !u.second->isDead() && !u.second->retreated)
		{
			u.second->retreat(state);
		}
	}
}

namespace
{
// Eggs, chrysalises and the Corporate Boss do not keep their side in the battle
// (doc/battle-end-spec.md section 4)
bool keepsSideInBattle(const BattleUnit &u)
{
	if (!u.isConscious())
	{
		return false;
	}
	const auto &id = u.agent->type.id;
	return id != "AGENTTYPE_MULTIWORM_EGG" && id != "AGENTTYPE_CHRYSALIS" &&
	       id != "AGENTTYPE_CORPORATE_BOSS";
}
} // namespace

// doc/battle-end-spec.md section 4
void Battle::checkMissionEnd(GameState &state, bool retreated, bool forceReCheck)
{
	auto endBeginTimer = std::max((unsigned)1, missionEndTimer);
	if (forceReCheck)
	{
		missionEndTimer = 0;
	}
	else if (missionEndTimer > 0)
	{
		return;
	}
	loserHasRetreated = retreated;
	auto civ = state.getCivilian();
	auto player = state.getPlayer();
	bool playerAlive = false;
	bool enemyAlive = false;
	// In a base defence, aliens in the alien containment do not count
	// (doc/battle-end-spec.md section 4)
	auto inAlienContainment = [this](const BattleUnit &u)
	{
		const Vec3<int> tile = u.position;
		const auto &block = losBlocks[getLosBlockID(tile.x, tile.y, tile.z)];
		return block->alien_containment && block->contains(tile);
	};
	for (auto &u : units)
	{
		auto org = u.second->owner;
		if (org == civ || !keepsSideInBattle(*u.second))
		{
			continue;
		}
		if (mission_type == MissionType::BaseDefense && org == state.getAliens() &&
		    inAlienContainment(*u.second))
		{
			continue;
		}
		if (org == player)
		{
			playerAlive = true;
		}
		else if (player->isRelatedTo(org) == Organisation::Relation::Hostile ||
		         org->isRelatedTo(player) == Organisation::Relation::Hostile)
		{
			enemyAlive = true;
		}
	}
	if (playerAlive)
	{
		// Not over while an enemy fights on or the alien building still stands
		playerWon = true;
		const bool objectiveStands = buildingCanBeDisabled && !buildingDisabled;
		missionEndTimer = enemyAlive || objectiveStands ? 0 : endBeginTimer;
	}
	else
	{
		// Won if the alien building has been disabled. With nobody left on either side the
		// original waits for someone to wake up; OpenApoc ends the battle as a loss.
		playerWon = buildingDisabled;
		missionEndTimer = endBeginTimer;
	}
}
void Battle::checkIfBuildingDisabled(GameState &state)
{
	if (!buildingCanBeDisabled || buildingDisabled || !tryDisableBuilding())
	{
		return;
	}
	buildingDisabled = true;
	fw().pushEvent(new GameEvent(GameEventType::BuildingDisabled));
	checkMissionEnd(state, false, true);
}
// An alien building is disabled when its listed features are gone, or in the Spawning Chamber
// when its Queenspawn and eggs are down (doc/battle-end-spec.md section 4)
bool Battle::tryDisableBuilding()
{
	if (mission_location_building &&
	    mission_location_building->function.id == "BUILDINGFUNCTION_SPAWNING_CHAMBER")
	{
		for (auto &u : units)
		{
			if (u.second->owner == locationOwner && u.second->agent->type->missionObjective &&
			    u.second->isConscious())
			{
				return false;
			}
		}
		return true;
	}
	for (auto &mp : map_parts)
	{
		if (mp->type->missionObjective && !mp->destroyed)
		{
			return false;
		}
	}
	return true;
}

void Battle::refreshLeadershipBonus(StateRef<Organisation> org)
{
	Rank highestRank = Rank::Rookie;
	for (auto &u : units)
	{
		if (u.second->owner != org || u.second->isDead() || u.second->retreated)
		{
			continue;
		}
		if ((int)u.second->agent->rank > (int)highestRank)
		{
			highestRank = u.second->agent->rank;
		}
	}
	switch (highestRank)
	{
		case Rank::Rookie:
		case Rank::Squaddie:
			leadershipBonus[org] = 0;
			break;
		case Rank::SquadLeader:
			leadershipBonus[org] = 5;
			break;
		case Rank::Sergeant:
			leadershipBonus[org] = 10;
			break;
		case Rank::Captain:
			leadershipBonus[org] = 15;
			break;
		case Rank::Colonel:
			leadershipBonus[org] = 25;
			break;
		case Rank::Commander:
			leadershipBonus[org] = 50;
			break;
	}
}

// One unit of a kind already in the battle, on a pad (doc/battle-end-spec.md section 8)
void Battle::spawnReinforcements(GameState &state)
{
	// The original's alien kinds in the order of its battle numbers, egg (1) to psimorph (11)
	static const std::vector<UString> alienKinds = {
	    "AGENTTYPE_MULTIWORM_EGG", "AGENTTYPE_BRAINSUCKER", "AGENTTYPE_MULTIWORM",
	    "AGENTTYPE_HYPERWORM",     "AGENTTYPE_CHRYSALIS",   "AGENTTYPE_ANTHROPOD",
	    "AGENTTYPE_SKELETOID",     "AGENTTYPE_SPITTER",     "AGENTTYPE_POPPER",
	    "AGENTTYPE_MEGASPAWN",     "AGENTTYPE_PSIMORPH"};
	auto kindNumber = [](const BattleUnit &u)
	{
		auto it = std::find(alienKinds.begin(), alienKinds.end(), u.agent->type.id);
		return it == alienKinds.end() ? -1 : (int)(it - alienKinds.begin());
	};
	// Anthropods, Skeletoids, Spitters and Poppers that have been in the battle
	std::vector<StateRef<AgentType>> kinds;
	for (int k = 5; k <= 8; k++)
	{
		for (auto &u : units)
		{
			if (kindNumber(*u.second) == k)
			{
				kinds.push_back(u.second->agent->type);
				break;
			}
		}
	}
	if (kinds.empty())
	{
		return;
	}
	// The first pad from a random tile on, scanning the map row by row and wrapping round; a pad
	// with a unit on it is passed over
	auto tileIndex = [this](Vec3<int> p) { return (p.z * size.y + p.y) * size.x + p.x; };
	std::map<int, Vec3<int>> pads;
	for (auto &mp : map_parts)
	{
		if (mp->type->reinforcementSpawner && !mp->destroyed &&
		    !map->getTile(mp->position)->getUnitIfPresent(true, true))
		{
			pads[tileIndex(mp->position)] = mp->position;
		}
	}
	if (pads.empty())
	{
		return;
	}
	auto pad = pads.lower_bound(randBoundsExclusive(state.rng, 0, size.x * size.y * size.z));
	if (pad == pads.end())
	{
		pad = pads.begin();
	}
	// The battle holds 60 units; when it is full the body of the dead alien of the lowest kind
	// number is cleared to make room
	int slots = 0;
	sp<BattleUnit> body;
	for (auto &u : units)
	{
		auto &unit = u.second;
		if (unit->isDead() && unit->destroyed)
		{
			continue;
		}
		slots++;
		if (unit->isDead() && kindNumber(*unit) >= 0 &&
		    (!body || kindNumber(*unit) < kindNumber(*body)))
		{
			body = unit;
		}
	}
	if (slots >= MAX_UNITS_IN_BATTLE)
	{
		if (!body)
		{
			return;
		}
		body->markUnVisible(state);
		if (body->shadowObject)
		{
			body->shadowObject->removeFromMap();
		}
		body->tileObject->removeFromMap();
		body->destroyed = true;
	}
	auto type = pickRandom(state.rng, kinds);
	auto pos = pad->second;
	auto u = spawnUnit(state, locationOwner, type, {pos.x + 0.5f, pos.y + 0.5f, pos.z + 0.1f},
	                   {0, 0}, type->bodyType->getFirstAllowedState());
	score.addRatingPotential(state, *u, true);
}

void Battle::handleProjectileHit(GameState &state, sp<Projectile> projectile, bool displayDoodad,
                                 bool playSound, bool expired)
{
	if (projectile->damageType->explosive)
	{
		auto explosion = addExplosion(
		    state, projectile->position, projectile->doodadType, projectile->damageType,
		    projectile->damage, projectile->depletionRate,
		    projectile->firerUnit ? projectile->firerUnit->owner : StateRef<Organisation>(),
		    projectile->firerUnit);
	}
	if (displayDoodad && projectile->doodadType)
	{
		this->placeDoodad(projectile->doodadType, projectile->position);
	}
	if (playSound && projectile->impactSfx &&
	    (!expired || projectile->splitIntoTypesBattle.empty()))
	{
		fw().soundBackend->playSample(projectile->impactSfx, projectile->position);
	}
	if (expired)
	{
		std::set<sp<Sample>> fireSounds;
		for (auto &p : projectile->splitIntoTypesBattle)
		{
			auto direction = (float)randBoundsInclusive(state.rng, 0, 628) / 100.0f;
			auto velocity = glm::normalize(
			    VehicleType::directionToVector(VehicleType::getDirectionLarge(direction)));
			velocity *= p->speed * PROJECTILE_VELOCITY_MULTIPLIER;
			auto newProj = mksp<Projectile>(
			    p->guided ? Projectile::Type::Missile : Projectile::Type::Beam,
			    projectile->firerUnit, projectile->trackedUnit, projectile->targetPosition,
			    projectile->position, velocity, p->turn_rate, p->ttl, p->damage, 0, 0, p->tail_size,
			    p->projectile_sprites, p->impact_sfx, p->explosion_graphic, p->damage_type);
			map->addObjectToMap(newProj);
			projectiles.insert(newProj);
			fireSounds.insert(p->fire_sfx);
		}
		for (auto &s : fireSounds)
		{
			fw().soundBackend->playSample(s, projectile->position);
		}
	}
	projectiles.erase(projectile);
}

void Battle::queuePathfindingRefresh(Vec3<int> tile)
{
	blockNeedsUpdate[getLosBlockID(tile.x, tile.y, tile.z)] = true;
	auto tXgt0 = tile.x > 0;
	auto tYgt0 = tile.y > 0;
	auto tZgt0 = tile.z > 0;
	if (tXgt0)
	{
		blockNeedsUpdate[getLosBlockID(tile.x - 1, tile.y, tile.z)] = true;
		if (tYgt0)
		{
			blockNeedsUpdate[getLosBlockID(tile.x - 1, tile.y - 1, tile.z)] = true;
			if (tZgt0)
			{
				blockNeedsUpdate[getLosBlockID(tile.x - 1, tile.y - 1, tile.z - 1)] = true;
			}
		}
		if (tZgt0)
		{
			blockNeedsUpdate[getLosBlockID(tile.x - 1, tile.y, tile.z - 1)] = true;
		}
	}
	if (tYgt0)
	{
		blockNeedsUpdate[getLosBlockID(tile.x, tile.y - 1, tile.z)] = true;
		if (tZgt0)
		{
			blockNeedsUpdate[getLosBlockID(tile.x, tile.y - 1, tile.z - 1)] = true;
		}
	}
	if (tZgt0)
	{
		blockNeedsUpdate[getLosBlockID(tile.x, tile.y, tile.z - 1)] = true;
	}
}

void Battle::accuracyAlgorithmBattle(GameState &state, Vec3<float> firePosition,
                                     Vec3<float> &target, int accuracy, bool cloaked, bool thrown)
{
	float dispersion = 100 - accuracy;
	// Introduce minimal dispersion?
	dispersion = std::max(0.0f, dispersion);

	if (cloaked)
	{
		dispersion *= dispersion;
		float cloakDispersion =
		    2000.0f / (BattleUnitTileHelper::getDistanceStatic(firePosition, target) / 4.0f + 3.0f);
		dispersion += cloakDispersion * cloakDispersion;
		dispersion = sqrtf(dispersion);
	}

	auto delta = (target - firePosition) * dispersion / 1000.0f;
	if (delta.x == 0.0f && delta.y == 0.0f && delta.z == 0.0f)
	{
		return;
	}

	float length_vector =
	    1.0f / std::sqrt(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);

	std::vector<float> rnd(3);
	while (true)
	{
		rnd[1] = (float)randBoundsExclusive(state.rng, 0, 100000) / 100000.0f;
		rnd[2] = (float)randBoundsExclusive(state.rng, 0, 100000) / 100000.0f;
		rnd[0] = rnd[1] * rnd[1] + rnd[2] * rnd[2];
		if (rnd[0] > 0.0f && rnd[0] < 1.0f)
		{
			break;
		}
	}

	float k1 = (2 * randBoundsInclusive(state.rng, 0, 1) - 1) * rnd[1] *
	           std::sqrt(-2 * std::log(rnd[0]) / rnd[0]);
	float k2 = (2 * randBoundsInclusive(state.rng, 0, 1) - 1) * rnd[2] *
	           std::sqrt(-2 * std::log(rnd[0]) / rnd[0]);

	// Vertical misses only go down
	auto diffVertical =
	    Vec3<float>{length_vector * delta.x * delta.z, length_vector * delta.y * delta.z,
	                std::min(0.0f, -length_vector * (delta.x * delta.x + delta.y * delta.y))} *
	    k1;
	auto diffHorizontal = Vec3<float>{-delta.y, delta.x, 0.0f} * k2;
	auto diff = (diffVertical + diffHorizontal) *
	            (thrown ? Vec3<float>{3.0f, 3.0f, 0.0f} : Vec3<float>{1.0f, 1.0f, 0.33f});
	target += diff;
}

void Battle::beginTurn(GameState &state)
{
	if (mode != Mode::TurnBased)
	{
		LogError("beginTurn called in real time?");
		return;
	}

	// Cancel mind control
	for (auto &u : units)
	{
		if (u.second->owner != currentActiveOrganisation)
		{
			continue;
		}
		u.second->stopAttackPsi(state);
	}

	// Update everything related to this turn
	updateTBBegin(state);

	// Unit's begin turn routine
	for (auto &u : units)
	{
		if (u.second->owner != currentActiveOrganisation)
		{
			continue;
		}
		u.second->beginTurn(state);
	}

	aiBlock.beginTurnRoutine(state, currentActiveOrganisation);
	if (originalAI)
	{
		originalAI->beginTurn(state, currentActiveOrganisation);
	}

	for (auto &p : participants)
	{
		ticksWithoutSeenAction[p] = TICKS_PER_TURN;
	}

	fw().pushEvent(new GameBattleEvent(GameEventType::NewTurn, shared_from_this()));
}

void Battle::endTurn(GameState &state)
{
	updateTBEnd(state);

	// Pass turn to next org, if final org - increment turn counter and pass to first org
	auto it = ++std::find(participants.begin(), participants.end(), currentActiveOrganisation);
	if (it == participants.end())
	{
		currentTurn++;
		it = participants.begin();
		// The hazard map runs 400 ticks after each full round, without the unit effects
		// (doc/explosions-and-hazards-spec.md 3.2)
		BattleHazardMap::runTicks(state, 400, false);
	}
	currentActiveOrganisation = *it;

	beginTurn(state);
}

void Battle::giveInterruptChanceToUnits(GameState &state, StateRef<BattleUnit> giver,
                                        int reactionValue, StateRef<BattleUnit> target)
{
	if (mode != Mode::TurnBased)
	{
		return;
	}
	// Units whose side has seen the actor get a chance, and so does the unit it fires at, seen
	// or not (doc/battle-behaviour-spec.md 1)
	for (auto &u : units)
	{
		if (visibleUnits[u.second->owner].find(giver) != visibleUnits[u.second->owner].end() ||
		    (target && target->id == u.first))
		{
			giveInterruptChanceToUnit(state, giver, {&state, u.second->id}, reactionValue);
		}
	}
}

bool Battle::canAffordReaction(BattleUnit &u)
{
	// Aggressive units need the TUs of a shot in their fire mode, the others 2 TUs
	// (doc/battle-behaviour-spec.md 1)
	int cost = 2;
	if (u.behavior_mode == BattleUnit::BehaviorMode::Aggressive)
	{
		cost = 0;
		for (auto &e : {u.agent->getFirstItemInSlot(EquipmentSlotType::RightHand),
		                u.agent->getFirstItemInSlot(EquipmentSlotType::LeftHand)})
		{
			if (e && e->type->type == AEquipmentType::Type::Weapon && e->getPayloadType())
			{
				cost = e->getFireCost(u.fire_aiming_mode, u.agent->current_stats.time_units);
				break;
			}
		}
	}
	return cost <= u.agent->modified_stats.time_units;
}

void Battle::giveInterruptChanceToUnit(GameState &state, StateRef<BattleUnit> giver,
                                       StateRef<BattleUnit> receiver, int reactionValue)
{
	if (mode != Mode::TurnBased || receiver->owner == currentActiveOrganisation ||
	    receiver->getAIType() == AIType::None || receiver->getAIType() == AIType::Civilian ||
	    interruptQueue.find(receiver) != interruptQueue.end() || !receiver->isConscious() ||
	    (receiver->owner->isRelatedTo(giver->owner) != Organisation::Relation::Hostile &&
	     giver->owner->isRelatedTo(receiver->owner) != Organisation::Relation::Hostile) ||
	    !canAffordReaction(*receiver))
	{
		return;
	}

	if (receiver->agent->getReactionValue() > reactionValue)
	{
		receiver->focusUnit = giver;
		auto decision = receiver->aiList.think(state, *receiver, true);
		if (decision.isEmpty())
		{
			receiver->focusUnit.clear();
		}
		else
		{
			LogWarning("Interrupting AI {0} for unit {1} decided to {2}", decision.ai, receiver->id,
			           decision.getName());
			receiver->aiList.reset(state, *receiver);
			if (interruptQueue.empty())
			{
				fw().pushEvent(new GameLocationEvent(GameEventType::ZoomView, receiver->position));
			}
			interruptQueue.emplace(receiver, receiver->agent->getTULimit(reactionValue));
		}
	}
}

// To be called when battle must be started, before showing battle briefing screen
// In case battle is in a craft (UFO)
void Battle::beginBattle(GameState &state, bool hotseat, StateRef<Organisation> opponent,
                         std::list<StateRef<Agent>> &player_agents,
                         const std::map<StateRef<AgentType>, int> *aliens,
                         StateRef<Vehicle> player_craft, StateRef<Vehicle> target_craft)
{
	if (state.current_battle)
	{
		LogError("Battle::beginBattle called while another battle is in progress!");
		return;
	}
	auto b =
	    BattleMap::createBattle(state, opponent, player_agents, aliens, player_craft, target_craft);
	if (!b)
	{
		return;
	}
	b->locationOwner = target_craft->owner;
	b->hotseat = hotseat;
	state.current_battle = b;
}

// To be called when battle must be started, before showing battle briefing screen
// In case battle is in a building
void Battle::beginBattle(GameState &state, bool hotseat, StateRef<Organisation> opponent,
                         std::list<StateRef<Agent>> &player_agents,
                         const std::map<StateRef<AgentType>, int> *aliens, const int *guards,
                         const int *civilians, StateRef<Vehicle> player_craft,
                         StateRef<Building> target_building)
{
	if (state.current_battle)
	{
		LogError("Battle::beginBattle called while another battle is in progress!");
		return;
	}
	auto b = BattleMap::createBattle(state, opponent, player_agents, aliens, guards, civilians,
	                                 player_craft, target_building);
	if (!b)
	{
		return;
	}
	b->hotseat = hotseat;
	b->locationOwner = target_building->owner;
	b->buildingCanBeDisabled = b->locationOwner == state.getAliens() && !b->tryDisableBuilding();
	state.current_battle = b;
}

// To be called when a test arena battle must be created on a given map
void Battle::beginArenaBattle(GameState &state, StateRef<BattleMap> map,
                              StateRef<Organisation> opponent, std::list<StateRef<Agent>> &agents)
{
	if (state.current_battle)
	{
		LogError("Battle::beginArenaBattle called while another battle is in progress!");
		return;
	}
	auto b = map->createBattle(state, opponent, opponent, agents, StateRef<Vehicle>(),
	                           MissionType::AlienExtermination, StateRef<Building>(),
	                           StateRef<Vehicle>());
	if (!b)
	{
		return;
	}
	b->locationOwner = opponent;
	b->skirmish = true;
	b->arena = true;
	opponent->current_relations[state.getPlayer()] = -100.0f;
	state.current_battle = b;
}

// To be called when battle must be started, after the player has assigned agents to squads
void Battle::enterBattle(GameState &state)
{
	if (!state.current_battle)
	{
		LogError("Battle::enterBattle called with no battle!");
		return;
	}

	auto &b = state.current_battle;
	b->hotseat = b->hotseat && b->mode == Battle::Mode::TurnBased;

	state.current_battle->initialUnitSpawn(state);

	state.current_battle->initBattle(state, true);

	if (b->mission_type == MissionType::BaseDefense)
	{
		for (size_t i = 0; i < b->visibleTiles[b->locationOwner].size(); i++)
		{
			b->visibleTiles[b->locationOwner][i] = true;
		}
		for (size_t i = 0; i < b->visibleBlocks[b->locationOwner].size(); i++)
		{
			b->visibleBlocks[b->locationOwner][i] = true;
		}
	}

	for (auto &u : state.current_battle->units)
	{
		u.second->updateCheckBeginFalling(state);
		// Reload empty weapons at start of battle if needed
		if (config().getBool("OpenApoc.NewFeature.AutoReload"))
		{
			u.second->reloadWeapons(state);
		}
	}

	// Find first player unit
	sp<BattleUnit> firstPlayerUnit = nullptr;
	for (auto &f : state.current_battle->forces[state.getPlayer()].squads)
	{
		if (f.getNumUnits() > 0)
		{
			firstPlayerUnit = f.units.front();
			break;
		}
	}
	if (!firstPlayerUnit)
	{
		LogError("WTF, no player units found?");
		state.current_battle->battleViewScreenCenter = state.current_battle->map->size / 2;
		state.current_battle->battleViewZLevel = state.current_battle->map->size.z / 2 + 1;
	}
	else
	{
		state.current_battle->battleViewScreenCenter = firstPlayerUnit->position;
		state.current_battle->battleViewZLevel = (int)ceilf(firstPlayerUnit->position.z);
	}
	state.current_battle->battleViewGroupMove = true;
	// Only what the fighting damages counts, not the map settling at the start
	state.current_battle->mapPartsDamaged = 0;

	// What is at stake sets the rating's thresholds (doc/battle-end-spec.md section 5)
	auto &score = state.current_battle->score;
	score.ratingBest = 0;
	score.ratingWorst.clear();
	for (auto &u : state.current_battle->units)
	{
		score.addRatingPotential(state, *u.second);
	}
	for (auto &i : state.current_battle->items)
	{
		if (i->item->ownerOrganisation != state.getPlayer())
		{
			score.ratingBest += i->item->type->score;
		}
		if (i->item->ownerOrganisation)
		{
			score.ratingWorst[i->item->ownerOrganisation] -= i->item->type->score;
		}
	}

	// Remember time
	state.updateBeforeBattle();

	// Clear selected units in case they die
	state.current_city->cityViewSelectedSoldiers.clear();
	state.current_city->cityViewSelectedCivilians.clear();
}

// To be called when battle must be finished and before showing score screen
void Battle::finishBattle(GameState &state)
{
	if (!state.current_battle)
	{
		LogError("Battle::FinishBattle called with no battle!");
		return;
	}
	if (state.current_battle->originalAI)
	{
		state.current_battle->originalAI->battleEnded(state);
	}

	auto player = state.getPlayer();
	auto aliens = state.getAliens();
	state.current_battle->unloadResources(state);

	// The player's soldiers by rank, those killed in the battle left out
	// (doc/battle-end-spec.md section 9)
	std::vector<int> rankCounts((int)Rank::Commander + 1, 0);
	for (auto &a : state.agents)
	{
		if (a.second->owner == player && a.second->type->role == AgentType::Role::Soldier &&
		    !a.second->isDead())
		{
			rankCounts[(int)a.second->rank]++;
		}
	}

	// Remove active battle scanners and deactivate medikits and motion scanners
	// and unprime any grenades or proximity mines
	for (auto &u : state.current_battle->units)
	{
		for (auto &e : u.second->agent->equipment)
		{
			e->battleScanner.clear();
			e->inUse = false;
			e->primed = false;

			// Recharge all equipment
			auto payload = e->getPayloadType();
			if (payload && payload->recharge && e->ammo < payload->max_ammo)
			{
				e->ammo = payload->max_ammo;
			}
		}
	}

	// A win at an alien building by its disabling alone, with none of the player's units left
	// fighting, recovers no aliens, alive or dead (doc/battle-end-spec.md section 4)
	bool aliensRecovered = true;
	if (state.current_battle->buildingCanBeDisabled)
	{
		aliensRecovered = false;
		for (auto &u : state.current_battle->units)
		{
			aliensRecovered =
			    aliensRecovered || (u.second->owner == player && keepsSideInBattle(*u.second));
		}
	}

	// Process MCed units
	for (auto &u : state.current_battle->units)
	{
		if (u.second->owner != u.second->agent->owner)
		{
			if (u.second->owner == player)
			{
				// mind control by player = capped alive
				u.second->stunDamage = 9001;
			}
			else
			{
				// mind control by someone else = MIA
				u.second->agent->modified_stats.health = -1;
				if (u.second->agent->owner == player)
				{
					state.current_battle->score.casualtyPenalty -= u.second->getValue();
				}
			}
			u.second->owner = u.second->agent->owner;
		}
	}

	// Loot (temporary storage for items that become loot)
	std::list<sp<AEquipment>> loot;

	//	- Prepare list of surviving aliens
	std::list<sp<BattleUnit>> retreatedAliens;
	std::list<sp<BattleUnit>> liveAliens;
	std::list<sp<BattleUnit>> deadAliens;
	for (auto &u : state.current_battle->units)
	{
		if (u.second->owner != aliens)
		{
			continue;
		}
		if (u.second->retreated)
		{
			retreatedAliens.push_back(u.second);
		}
		else if (u.second->isDead())
		{
			deadAliens.push_back(u.second);
		}
		else
		{
			liveAliens.push_back(u.second);
		}
	}

	// Unless the player won, unconscious agents are lost with what they carry
	// (doc/battle-end-spec.md section 1)
	const bool playerSecured =
	    state.current_battle->playerWon && !state.current_battle->winnerHasRetreated;
	if (!playerSecured)
	{
		for (auto &u : state.current_battle->units)
		{
			if (u.second->owner == player && !u.second->retreated && u.second->isUnconscious())
			{
				u.second->agent->modified_stats.health = 0;
			}
		}
	}

	// Process player agents
	// - strip them of bio items and artifacts
	// - strip dead ones
	// - mark as fought
	// - give mission to return if need to
	for (auto &u : state.current_battle->units)
	{
		if (u.second->owner != player)
		{
			continue;
		}
		std::list<sp<AEquipment>> itemsToStrip;
		for (auto &e : u.second->agent->equipment)
		{
			if (u.second->isDead() && !playerSecured)
			{
				// Lost with the agent
				continue;
			}
			if (u.second->isDead() || e->type->bioStorage || !e->type->canBeUsed(state, player) ||
			    (e->payloadType && !e->payloadType->canBeUsed(state, player)))
			{
				itemsToStrip.push_back(e);
			}
			else
			{
				// Reward for captured loot that stayed on agents
				if (e->ownerOrganisation != player)
				{
					state.current_battle->score.equipmentCaptured += e->type->score;
				}
				// Worn armour comes back whole (doc/battle-end-spec.md section 6)
				if (e->type->type == AEquipmentType::Type::Armor)
				{
					e->armor = e->type->armor;
				}
			}
		}
		for (auto &e : itemsToStrip)
		{
			u.second->agent->removeEquipment(state, e);
			auto clip = e->unloadAmmo();
			if (clip)
			{
				loot.push_back(clip);
			}
			loot.push_back(e);
		}
		// Send home if not on vehicle. Note that some units may not have a home building
		if (!u.second->agent->currentVehicle && !state.current_battle->skirmish &&
		    u.second->agent->homeBuilding != nullptr)
		{
			u.second->agent->setMission(state, AgentMission::gotoBuilding(state, *u.second->agent));
		}
	}

	// After a battle at a building in the human city, won or lost, every alien still counted in
	// the building moves to one neighbouring building, and its detection state is cleared
	// (doc/first-infestation-spec.md section 11). A skirmish leaves the campaign's buildings alone.
	if (!state.current_battle->skirmish && state.current_battle->mission_location_building &&
	    state.current_battle->mission_type != Battle::MissionType::BaseDefense &&
	    state.current_battle->mission_type != Battle::MissionType::UfoRecovery &&
	    state.current_battle->mission_location_building->owner != aliens)
	{
		StateRef<Building> location = state.current_battle->mission_location_building;
		location->detected = false;
		location->ticksDetectionTimeOut = 0;
		location->moveAllAliensAway(state);
	}

	// If player won and didn't retreat, player secures the area
	// - give him loot
	// - give him alien remains
	if (state.current_battle->playerWon && !state.current_battle->winnerHasRetreated)
	{
		const auto baseDefenseWithAlienStorage =
		    isBaseDefenseWithStorage(state, FacilityType::Capacity::Aliens);

		const auto playerVehicles = Battle::getPlayerVehicles(state);
		const auto playerHasCraftBioStorage = Battle::isBioCarrierPresent(playerVehicles);

		const auto playerHasAlienStorage = playerHasCraftBioStorage || baseDefenseWithAlienStorage;

		if (!aliensRecovered)
		{
			liveAliens.clear();
			deadAliens.clear();
		}
		// Hostile humans left unconscious count as beaten (doc/battle-end-spec.md section 5)
		for (auto &u : state.current_battle->units)
		{
			if (u.second->owner != player && u.second->owner != aliens &&
			    u.second->isUnconscious() && !u.second->retreated &&
			    player->isRelatedTo(u.second->owner) == Organisation::Relation::Hostile)
			{
				state.current_battle->score.combatRating += u.second->getValue();
			}
		}
		// Live alien loot
		for (auto &u : liveAliens)
		{
			if (u->agent->type->liveSpeciesItem)
			{
				if (playerHasAlienStorage)
				{
					state.current_battle->score.liveAlienCaptured +=
					    u->agent->type->liveSpeciesItem->score;
				}

				if (u->agent->type->liveSpeciesItem->bioStorage)
				{
					state.current_battle->bioLoot[u->agent->type->liveSpeciesItem] += 1;
				}
				else
				{
					state.current_battle->cargoLoot[u->agent->type->liveSpeciesItem] += 1;
				}
			}
			else
			{
				// Maybe alien has only a dead option?
				deadAliens.push_back(u);
			}
		}
		// Dead alien loot
		for (auto &u : deadAliens)
		{
			if (u->agent->type->deadSpeciesItem && !u->destroyed)
			{
				if (u->agent->type->deadSpeciesItem->bioStorage)
				{
					state.current_battle->bioLoot[u->agent->type->deadSpeciesItem] += 1;
				}
				else
				{
					state.current_battle->cargoLoot[u->agent->type->deadSpeciesItem] += 1;
				}
			}
		}
		// Item loot
		for (auto &e : state.current_battle->items)
		{
			loot.push_back(e->item);
		}
		// What the other sides' units still on the map carry becomes the player's too
		// (doc/battle-end-spec.md section 3)
		for (auto &u : state.current_battle->units)
		{
			if (u.second->owner == player || u.second->retreated ||
			    !u.second->agent->type->inventory)
			{
				continue;
			}
			auto carried = u.second->agent->equipment;
			for (auto &e : carried)
			{
				u.second->agent->removeEquipment(state, e);
				auto clip = e->unloadAmmo();
				if (clip)
				{
					loot.push_back(clip);
				}
				loot.push_back(e);
			}
		}
		LogWarning("Implement UFO parts loot");
	}
	// Player didn't secure the area
	// - doesn't get loot
	// - kill all items (and make player suffer penalties)
	// - deal with surviving aliens
	else
	{
		std::list<sp<BattleItem>> itemsToKill;
		for (auto &e : state.current_battle->items)
		{
			itemsToKill.push_back(e);
		}
		for (auto &e : itemsToKill)
		{
			e->die(state, false);
		}
		// Surviving aliens are not put back anywhere: they vanish
		// (doc/first-infestation-spec.md section 11)
	}
	// Regardless what happened, give player loot (if player retreated - will only get agent loot)
	for (auto &e : loot)
	{
		// Reward for captured loot
		if (e->ownerOrganisation != player)
		{
			state.current_battle->score.equipmentCaptured += e->type->score;
		}

		int mult = e->type->type == AEquipmentType::Type::Ammo ? e->ammo : 1;
		if (e->type->bioStorage)
		{
			state.current_battle->bioLoot[e->type] += mult;
		}
		else
		{
			state.current_battle->cargoLoot[e->type] += mult;
		}
	}
	// Remove dead player agents and all enemy agents from the game and from vehicles
	std::list<sp<BattleUnit>> unitsToRemove;
	for (auto &u : state.current_battle->units)
	{
		if (u.second->owner != player || u.second->isDead() || u.second->agent->destroyAfterBattle)
		{
			unitsToRemove.push_back(u.second);
		}
	}
	for (auto &u : unitsToRemove)
	{
		u->agent->die(state, true);
		u->agent->destroy();
		state.agentsDeathNote.insert(u->agent.id);
		u->destroy();
		state.current_battle->units.erase(u->id);
	}

	// Apply experience to stats of living agents
	std::vector<sp<BattleUnit>> candidates;
	std::vector<std::pair<int, int>> candidateScores;
	for (auto &u : state.current_battle->units)
	{
		if (!u.second->agent->type->allowsDirectControl)
		{
			continue;
		}
		u.second->processExperience(state);
		u.second->completedMission();
		// Promotions: the player's soldiers still alive, conscious unless the player won
		// (doc/battle-end-spec.md section 9)
		if (u.second->owner == player && u.second->agent->type->role == AgentType::Role::Soldier &&
		    !u.second->isDead() && (playerSecured || !u.second->isUnconscious()))
		{
			candidates.push_back(u.second);
			candidateScores.push_back({u.second->combatRating, (int)u.second->agent->rank});
		}
	}
	if (!state.current_battle->skirmish)
	{
		for (auto i : pickPromotions(candidateScores, rankCounts))
		{
			auto &u = candidates[i];
			u->agent->rank = (Rank)(((int)u->agent->rank) + 1);
			state.current_battle->unitsPromoted.push_back({&state, u->id});
		}
	}
}

std::vector<size_t> Battle::pickPromotions(const std::vector<std::pair<int, int>> &candidates,
                                           std::vector<int> rankCounts)
{
	enum
	{
		ROOKIE,
		SQUADDIE,
		SQUAD_LEADER,
		SERGEANT,
		CAPTAIN,
		COLONEL,
		COMMANDER
	};
	rankCounts.resize(COMMANDER + 1, 0);
	auto &n = rankCounts;
	std::vector<size_t> promoted;
	int best = 0;
	for (auto &c : candidates)
	{
		best = std::max(best, c.first);
	}
	// From the best score down to 5, then in the order of the units; at most 7 promotions
	for (int score = best; score >= 5 && promoted.size() < 7; score--)
	{
		for (size_t i = 0; i < candidates.size() && promoted.size() < 7; i++)
		{
			if (candidates[i].first != score)
			{
				continue;
			}
			const int rank = candidates[i].second;
			bool promote = false;
			switch (rank)
			{
				case ROOKIE:
					promote = score > 8;
					break;
				case SQUADDIE:
					// As the original computes it (see the spec)
					promote = n[SQUADDIE] / (n[SQUAD_LEADER] + 1) + n[ROOKIE] > 4;
					break;
				case SQUAD_LEADER:
					promote = n[SQUAD_LEADER] / (n[SERGEANT] + 1) > 3;
					break;
				case SERGEANT:
					promote = n[SERGEANT] / (n[CAPTAIN] + 1) > 2;
					break;
				case CAPTAIN:
					promote = n[CAPTAIN] / (n[COLONEL] + 1) > 2;
					break;
				case COLONEL:
					promote = n[COMMANDER] == 0 && n[COLONEL] > 1;
					break;
				default:
					break;
			}
			if (promote)
			{
				// The new rank's count rises; the old one's is not lowered
				n[rank + 1]++;
				promoted.push_back(i);
			}
		}
	}
	return promoted;
}

// To be called after battle was finished, score screen was shown and before returning to cityscape
void Battle::exitBattle(GameState &state)
{
	if (!state.current_battle)
	{
		LogError("Battle::ExitBattle called with no battle!");
		return;
	}
	// Load cityscape messages
	state.current_battle->loadMessages(state);

	// Fake battle, remove fake stuff, restore relationships
	if (state.current_battle->skirmish)
	{
		// Erase agents
		for (auto &a : state.agents)
		{
			if (!a.second->city)
			{
				if (a.second->currentBuilding)
				{
					a.second->currentBuilding->currentAgents.erase({&state, a.first});
				}
				if (a.second->currentVehicle)
				{
					a.second->currentVehicle->currentAgents.erase({&state, a.first});
				}
				state.agentsDeathNote.insert(a.first);
			}
		}

		// Erase base and building
		StateRef<Base> fakeBase = {&state, "BASE_SKIRMISH"};
		auto city = fakeBase->building->city;
		fakeBase->building->currentAgents.clear();
		fakeBase->building->base.clear();
		fakeBase->building.clear();
		auto &cityBuildings = city->buildings;
		cityBuildings.erase(std::remove_if(cityBuildings.begin(), cityBuildings.end(),
		                                   [](const StateRef<Building> &b)
		                                   { return b.id == "BUILDING_SKIRMISH"; }),
		                    cityBuildings.end());
		state.buildings.erase("BUILDING_SKIRMISH");
		state.player_bases.erase("BASE_SKIRMISH");

		// Erase vehicle
		if (state.current_battle->player_craft)
		{
			state.current_battle->player_craft->die(state, true);
		}

		// Restore relationships
		for (auto e : state.current_battle->relationshipsBeforeSkirmish)
		{
			auto org = e.first;
			org->current_relations[state.getPlayer()] = e.second;
			state.getPlayer()->current_relations[e.first] = e.second;
		}
		for (auto e : state.current_battle->longTermRelationshipsBeforeSkirmish)
		{
			auto org = e.first;
			org->long_term_relations[state.getPlayer()] = e.second;
		}

		// Restore score
		state.totalScore.tacticalMissions = state.current_battle->scoreBeforeSkirmish;

		// That's it for fake battle, return
		state.current_battle = nullptr;
		return;
	}

	// Restore X-Com relationship to organisations
	auto player = state.getPlayer();
	for (auto &o : state.organisations)
	{
		if (o.second == player.getSp())
		{
			continue;
		}
		player->current_relations[{&state, o.first}] = o.second->getRelationTo(player);
	}

	// Apply score to player score
	state.totalScore.tacticalMissions += state.current_battle->score.getTotal();
	state.weekScore.tacticalMissions += state.current_battle->score.getTotal();

	// LOOT!

	// Compile list of player vehicles
	auto playerVehicles = Battle::getPlayerVehicles(state);
	std::set<StateRef<Vehicle>> returningVehicles;

	if (state.current_battle->player_craft)
	{
		returningVehicles.insert(state.current_battle->player_craft);
	}

	// List of vehicle loot
	std::map<StateRef<VEquipmentType>, int> vehicleLoot;

	if (state.current_battle->mission_type == MissionType::UfoRecovery)
	{
		auto vehicle = state.current_battle->mission_location_vehicle;
		for (auto &e : vehicle->loot)
		{
			vehicleLoot[e]++;
		}
	}

	// List of bio-containment leftover loot
	std::map<StateRef<AEquipmentType>, int> leftoverBioLoot;
	// List of cargo bay leftover loot
	std::map<StateRef<AEquipmentType>, int> leftoverCargoLoot;
	// List of vehicle leftover loot
	std::map<StateRef<VEquipmentType>, int> leftoverVehicleLoot;

	// Check cargo limits (this can move loot into leftover loot)
	if (config().getBool("OpenApoc.NewFeature.EnforceCargoLimits"))
	{
		LogWarning("Implement feature: Enforce containment limits");

		// FIXME: Implement enforce cargo limits
		// Basically here we should open a window where we offer to leave behind
		// loot that won't fit combined cargo capacity and alien capacity of player craft
		// That loot is moved to leftover loot
	}

	// If player has vehicle with cargo capacity all cargo goes to leftover loot
	// If player has vehicle with bio capacity then all bio loot goes to leftover loot
	// This is regardless of "enforce limits" which only makes us enforce it
	// on vehicles that have capacity in the first place
	const auto cargoCarrierPresent = Battle::isCargoCarrierPresent(playerVehicles);
	const auto bioCarrierPresent = Battle::isBioCarrierPresent(playerVehicles);
	const auto baseDefenseWithItemStorage =
	    isBaseDefenseWithStorage(state, FacilityType::Capacity::Stores);
	const auto baseDefenseWithAlienStorage =
	    isBaseDefenseWithStorage(state, FacilityType::Capacity::Aliens);

	if (!cargoCarrierPresent && !baseDefenseWithItemStorage)
	{
		for (auto &e : state.current_battle->cargoLoot)
		{
			leftoverCargoLoot[e.first] = e.second;
		}
		for (auto &e : vehicleLoot)
		{
			leftoverVehicleLoot[e.first] = e.second;
		}
		state.current_battle->cargoLoot.clear();
	}
	if (!bioCarrierPresent && !baseDefenseWithAlienStorage)
	{
		for (auto &e : state.current_battle->bioLoot)
		{
			leftoverBioLoot[e.first] = e.second;
		}
		state.current_battle->bioLoot.clear();
	}

	// Bio loot remaining?
	if (!leftoverBioLoot.empty())
	{
		// Bio loot is wasted if can't be loaded on player craft
		LogWarning("Bio loot remaining");
	}

	// Cargo loot remaining?
	if (leftoverCargoLoot.empty() &&
	    config().getBool("OpenApoc.NewFeature.AllowBuildingLootDeposit"))
	{
		if (state.current_battle->mission_type == Battle::MissionType::UfoRecovery)
		{
			// Still can't do anything if we're recovering UFO
			LogWarning("AllowBuildingLootDeposit and UfoRecovery mission type");
		}
		else
		{
			// Deposit loot into building, call for pickup
			StateRef<Building> location = state.current_battle->mission_location_building;
			auto homeBuilding =
			    playerVehicles.empty() ? nullptr : playerVehicles.front()->homeBuilding;
			if (!homeBuilding)
			{
				homeBuilding = state.player_bases.begin()->second->building;
			}

			// Main loop only starts with leftoverCargoLoot.empty()
			// This means that the following inner loop will NEVER be executed!
			// TODO: check if this can be removed
			for (auto &e : leftoverCargoLoot)
			{
				int price = 0;
				location->cargo.emplace_back(state, e.first, e.second, price, nullptr,
				                             homeBuilding);
			}
			for (auto &e : leftoverVehicleLoot)
			{
				int price = 0;
				location->cargo.emplace_back(state, e.first, e.second, price, nullptr,
				                             homeBuilding);
			}
		}
	}

	// Base defense missions only check for vehicles if no storage is available
	// Items saved in this condition must NOT be saved again into vehicles!
	if (state.current_battle->mission_type == Battle::MissionType::BaseDefense)
	{
		const auto defendedBase = getCurrentDefendedBase(state);

		const auto lootTypeList = {
		    std::tuple(FacilityType::Capacity::Stores, &state.current_battle->cargoLoot,
		               &defendedBase->inventoryAgentEquipment),
		    std::tuple(FacilityType::Capacity::Aliens, &state.current_battle->bioLoot,
		               &defendedBase->inventoryBioEquipment)};

		for (const auto &lootType : lootTypeList)
		{
			const auto facilityTypeEnum = std::get<0>(lootType);
			auto &lootList = *std::get<1>(lootType);
			auto &inventoryEquipment = *std::get<2>(lootType);

			if (!isBaseDefenseWithStorage(state, facilityTypeEnum))
				continue;

			std::list<StateRef<AEquipmentType>> lootToRemove = {};

			for (const auto &loot : lootList)
			{
				// Specimens arrive at the base like a craft's, through its containment check,
				// once back in the city (doc/bases-spec.md, "Alien containment")
				if (loot.second > 0 && facilityTypeEnum == FacilityType::Capacity::Aliens)
					defendedBase->building->cargo.emplace_back(state, loot.first, loot.second, 0,
					                                           nullptr, defendedBase->building);
				else if (loot.second > 0)
					inventoryEquipment[loot.first.id] += loot.second;

				lootToRemove.push_back(loot.first);
			}

			for (const auto &loot : lootToRemove)
			{
				lootList.erase(loot);
			}
		}
	}

	// Load cargo/bio into vehicles
	if (!playerVehicles.empty())
	{
		// Go through every vehicle loot position
		// Try to load into every vehicle until amount remaining is zero
		std::list<StateRef<VEquipmentType>> vehicleLootToRemove;
		for (auto &e : vehicleLoot)
		{
			for (auto &v : playerVehicles)
			{
				if (v->getMaxCargo() == 0)
				{
					continue;
				}
				if (e.second == 0)
				{
					continue;
				}
				int maxAmount = config().getBool("OpenApoc.NewFeature.EnforceCargoLimits")
				                    ? std::min(e.second, (v->getMaxCargo() - v->getCargo()) /
				                                             e.first->store_space)
				                    : e.second;
				if (maxAmount > 0)
				{
					e.second -= maxAmount;
					int price = 0;
					v->cargo.emplace_back(state, e.first, maxAmount, price, nullptr,
					                      v->homeBuilding);
					returningVehicles.insert(v);
				}
			}
			if (e.second == 0)
			{
				vehicleLootToRemove.push_back(e.first);
			}
		}
		// Remove stored loot
		for (auto &e : vehicleLootToRemove)
		{
			vehicleLoot.erase(e);
		}
		// Put remainder on first vehicle
		for (auto &e : vehicleLoot)
		{
			for (auto &v : playerVehicles)
			{
				if (v->getMaxCargo() == 0)
				{
					continue;
				}
				int maxAmount = e.second;
				if (maxAmount > 0)
				{
					e.second -= maxAmount;
					int price = 0;
					v->cargo.emplace_back(state, e.first, maxAmount, price, nullptr,
					                      v->homeBuilding);
					returningVehicles.insert(v);
				}
			}
		}
		// Go through every loot position
		// Try to load into every vehicle until amount remaining is zero
		std::list<StateRef<AEquipmentType>> cargoLootToRemove;
		for (auto &e : state.current_battle->cargoLoot)
		{
			for (auto &v : playerVehicles)
			{
				if (v->getMaxCargo() == 0)
				{
					continue;
				}
				if (e.second == 0)
				{
					continue;
				}
				int divisor = e.first->type == AEquipmentType::Type::Ammo ? e.first->max_ammo : 1;
				int maxAmount = config().getBool("OpenApoc.NewFeature.EnforceCargoLimits")
				                    ? std::min(e.second, (v->getMaxCargo() - v->getCargo()) /
				                                             e.first->store_space * divisor)
				                    : e.second;
				if (maxAmount > 0)
				{
					e.second -= maxAmount;
					int price = 0;
					v->cargo.emplace_back(state, e.first, maxAmount, price, nullptr,
					                      v->homeBuilding);
					returningVehicles.insert(v);
				}
			}
			if (e.second == 0)
			{
				cargoLootToRemove.push_back(e.first);
			}
		}
		// Remove stored loot
		for (auto &e : cargoLootToRemove)
		{
			state.current_battle->cargoLoot.erase(e);
		}
		// Put remainder on first vehicle
		for (auto &e : state.current_battle->cargoLoot)
		{
			for (auto &v : playerVehicles)
			{
				if (v->getMaxCargo() == 0)
				{
					continue;
				}
				int maxAmount = e.second;
				if (maxAmount > 0)
				{
					e.second -= maxAmount;
					int price = 0;
					v->cargo.emplace_back(state, e.first, maxAmount, price, nullptr,
					                      v->homeBuilding);
					returningVehicles.insert(v);
				}
			}
		}
		// Go through every bio loot position
		// Try to load into every vehicle until amount remaining is zero
		std::list<StateRef<AEquipmentType>> bioLootToRemove;
		for (auto &e : state.current_battle->bioLoot)
		{
			for (auto &v : playerVehicles)
			{
				if (v->getMaxBio() == 0)
				{
					continue;
				}
				if (e.second == 0)
				{
					continue;
				}
				int divisor = e.first->type == AEquipmentType::Type::Ammo ? e.first->max_ammo : 1;
				int maxAmount = config().getBool("OpenApoc.NewFeature.EnforceCargoLimits")
				                    ? std::min(e.second, (v->getMaxBio() - v->getBio()) /
				                                             e.first->store_space * divisor)
				                    : e.second;
				if (maxAmount > 0)
				{
					e.second -= maxAmount;
					int price = 0;
					v->cargo.emplace_back(state, e.first, maxAmount, price, nullptr,
					                      v->homeBuilding);
					returningVehicles.insert(v);
				}
			}
			if (e.second == 0)
			{
				bioLootToRemove.push_back(e.first);
			}
		}
		// Remove stored loot
		for (auto &e : bioLootToRemove)
		{
			state.current_battle->bioLoot.erase(e);
		}
		// Put remainder on first vehicle
		for (auto &e : state.current_battle->bioLoot)
		{
			for (auto &v : playerVehicles)
			{
				if (v->getMaxCargo() == 0)
				{
					continue;
				}
				int maxAmount = e.second;
				if (maxAmount > 0)
				{
					e.second -= maxAmount;
					int price = 0;
					v->cargo.emplace_back(state, e.first, maxAmount, price, nullptr,
					                      v->homeBuilding);
					returningVehicles.insert(v);
				}
			}
		}
	}

	// Sending vehicles back to base
	for (auto &v : playerVehicles)
	{
		// Craft near a UFO that took no loot carry on with their orders
		if (state.current_battle->mission_type == MissionType::UfoRecovery &&
		    returningVehicles.find(v) == returningVehicles.end())
		{
			continue;
		}
		if (v->city.id == "CITYMAP_HUMAN")
		{
			v->setMission(state, VehicleMission::gotoBuilding(state, *v));
			v->addMission(state, VehicleMission::offerService(state, *v), true);
		}
		else
		{
			v->setMission(state, VehicleMission::gotoPortal(state, *v));
		}
	}

	// Event and result
	// FIXME: IS there a better way to pass events? They get cleared if we just pushEvent() them!
	bool victory = false;
	switch (state.current_battle->mission_type)
	{
		case Battle::MissionType::RaidAliens:
		{
			if (state.current_battle->playerWon)
			{
				state.eventFromBattle = GameEventType::MissionCompletedBuildingAlien;
				auto building = state.current_battle->mission_location_building;
				for (auto &u : building->researchUnlock)
				{
					u->forceComplete();
				}
				victory = building->victory;
				state.totalScore.alienBuildingsDestroyed += building->destroyedScore;
				state.weekScore.alienBuildingsDestroyed += building->destroyedScore;
				building->collapse(state);
				for (auto v : returningVehicles)
				{
					v->addMission(state, VehicleMission::snooze(state, *v, 3 * TICKS_PER_SECOND));
				}
			}
			break;
		}
		case Battle::MissionType::AlienExtermination:
		{
			state.eventFromBattle = GameEventType::MissionCompletedBuildingNormal;
			state.missionLocationBattleBuilding = state.current_battle->mission_location_building;
			break;
		}
		case Battle::MissionType::BaseDefense:
		{
			if (state.current_battle->playerWon)
			{
				state.eventFromBattle = GameEventType::MissionCompletedBase;
				state.missionLocationBattleBuilding =
				    state.current_battle->mission_location_building;
			}
			else
			{
				auto building = state.current_battle->mission_location_building;
				state.eventFromBattle = GameEventType::BaseDestroyed;
				state.missionLocationBattleBuilding =
				    state.current_battle->mission_location_building;
				state.eventFromBattleText = building->base->name;
				building->base->die(state, false);
			}
			break;
		}
		case Battle::MissionType::RaidHumans:
		{
			state.eventFromBattle = GameEventType::MissionCompletedBuildingRaid;
			state.missionLocationBattleBuilding = state.current_battle->mission_location_building;
			if (state.current_battle->playerWon)
			{
				auto building = state.current_battle->mission_location_building;
				for (auto &u : building->researchUnlock)
				{
					u->forceComplete();
				}
				victory = building->victory;
				if (config().getBool("OpenApoc.NewFeature.CollapseRaidedBuilding"))
				{
					building->collapse(state);
					for (auto v : returningVehicles)
					{
						v->addMission(state,
						              VehicleMission::snooze(state, *v, 3 * TICKS_PER_SECOND));
					}
				}
			}
			break;
		}
		case Battle::MissionType::UfoRecovery:
		{
			state.eventFromBattle = GameEventType::MissionCompletedVehicle;
			auto vehicle = state.current_battle->mission_location_vehicle;
			if (state.current_battle->playerWon)
			{
				for (auto &u : vehicle->type->researchUnlock)
				{
					u->forceComplete();
				}
			}
			vehicle->die(state, true);
			break;
		}
	}

	if (victory)
	{
		state.eventFromBattle = GameEventType::GameWon;
	}

	const auto missionType = state.current_battle->mission_type;
	const bool playerWon = state.current_battle->playerWon;
	const int damage = state.current_battle->mapPartsDamaged;
	auto battleBuilding = state.current_battle->mission_location_building;
	state.current_battle = nullptr;

	// The original's costs of a battle (doc/organisations-spec.md 2): the owner of a human-city
	// building pays 50 per map part damaged or destroyed and, beyond 50 of them, likes X-COM less;
	// X-COM pays for its own base when it holds it
	if (battleBuilding && battleBuilding->city.id == "CITYMAP_HUMAN" &&
	    (missionType == Battle::MissionType::AlienExtermination ||
	     missionType == Battle::MissionType::RaidHumans))
	{
		battleBuilding->owner->balance -= 50 * damage;
		if (battleBuilding->owner != state.getPlayer() && damage > 50)
		{
			const int change =
			    damage <= 250 ? -(damage - 50) / 20 : std::max(-50, -10 - (damage - 250) / 50);
			battleBuilding->owner->adjustRelationTo(state, state.getPlayer(), change, true);
		}
	}
	else if (missionType == Battle::MissionType::BaseDefense && playerWon)
	{
		state.getPlayer()->balance -= 50 * damage;
	}

	// Winning the Food Chamber frees the Mutant Alliance from the Aliens
	// (doc/organisations-spec.md 10)
	if (missionType == Battle::MissionType::RaidAliens && playerWon && battleBuilding &&
	    battleBuilding->function.id == "BUILDINGFUNCTION_FOOD_CHAMBER")
	{
		auto mutants = state.organisations.find("ORG_MUTANT_ALLIANCE");
		if (mutants != state.organisations.end())
		{
			auto &org = mutants->second;
			org->takenOver = false;
			org->militarized = false;
			org->infiltrationValue = 0;
			org->current_relations[state.getPlayer()] =
			    std::max(100.0f, org->getRelationTo(state.getPlayer()));
			Organisation::mirrorPlayerRelations(state);
			org->adjustRelationTo(state, state.getAliens(), -50.0f, true);
			org->current_relations[state.getAliens()] = -100.0f;
		}
	}

	// Winning the Control Chamber brings the aliens' all-out attack at the next incursion
	// (doc/organisations-spec.md 10.1)
	if (missionType == Battle::MissionType::RaidAliens && playerWon && battleBuilding &&
	    battleBuilding->function.id == "BUILDINGFUNCTION_CONTROL_CHAMBER")
	{
		state.alienAllOutAttack = true;
	}

	// Remove all dead vehicles from the state
	state.cleanUpDeathNote();
}

sp<Base> Battle::getCurrentDefendedBase(GameState &state)
{
	if (state.current_battle->mission_type != Battle::MissionType::BaseDefense)
		return {};

	for (const auto &base : state.player_bases)
	{
		if (base.first == state.current_base.id)
			return base.second;
	}

	return {};
}

bool Battle::isBaseDefenseWithStorage(GameState &state, const FacilityType::Capacity capacityType)
{
	// Check if mission is base defense, and defended base has alien containment facility to store
	// live aliens from battle
	if (state.current_battle->mission_type != Battle::MissionType::BaseDefense)
		return false;

	const auto defendedBase = getCurrentDefendedBase(state);

	// If base not found
	if (!defendedBase)
		return false;

	const auto availableStorageAtBase = defendedBase->getCapacityTotal(capacityType) > 0;

	return availableStorageAtBase;
}

void Battle::loadResources(GameState &state)
{
	battle_map->loadTilesets(state);
	loadImagePacks(state);
	loadAnimationPacks(state);
}

void Battle::unloadResources(GameState &state)
{
	BattleMap::unloadTilesets(state);
	unloadImagePacks(state);
	unloadAnimationPacks(state);
}

void Battle::loadImagePacks(GameState &state)
{
	if (state.battle_unit_image_packs.size() > 0)
	{
		LogInfo("Image packs are already loaded.");
		return;
	}
	// Find out all image packs used by map's units and items
	std::set<UString> imagePacks;
	UString brainsucker = "bsk";
	bool brainsuckerFound = false;
	UString hyperworm = "hypr";
	UString multiworm = "multi";
	bool hyperwormFound = false;

	for (auto &o : participants)
	{
		for (auto &t : o->guard_types_reinforcements)
		{
			{
				auto packName = BattleUnitImagePack::getNameFromID(t->shadow_pack.id);
				if (imagePacks.find(packName) == imagePacks.end())
					imagePacks.insert(packName);
			}
			for (auto &pv : t->image_packs)
			{
				for (auto &ip : pv)
				{
					auto packName = BattleUnitImagePack::getNameFromID(ip.second.id);
					if (imagePacks.find(packName) == imagePacks.end())
						imagePacks.insert(packName);
					if (packName == hyperworm)
					{
						hyperwormFound = true;
					}
					if (!hyperwormFound && packName == multiworm)
					{
						imagePacks.insert(hyperworm);
						imagePacks.insert(hyperworm + "s");
						hyperwormFound = true;
					}
					if (packName == brainsucker)
					{
						brainsuckerFound = true;
					}
				}
			}
		}
	}

	for (auto &p : units)
	{
		auto &bu = p.second;
		{
			auto packName = BattleUnitImagePack::getNameFromID(bu->agent->type->shadow_pack.id);
			if (imagePacks.find(packName) == imagePacks.end())
				imagePacks.insert(packName);
		}
		for (auto &pv : bu->agent->type->image_packs)
		{
			for (auto &ip : pv)
			{
				auto packName = BattleUnitImagePack::getNameFromID(ip.second.id);
				if (imagePacks.find(packName) == imagePacks.end())
					imagePacks.insert(packName);
				if (packName == hyperworm)
				{
					hyperwormFound = true;
				}
				if (!hyperwormFound && packName == multiworm)
				{
					imagePacks.insert(hyperworm);
					imagePacks.insert(hyperworm + "s");
					hyperwormFound = true;
				}
				if (packName == brainsucker)
				{
					brainsuckerFound = true;
				}
			}
		}
		for (auto &ae : bu->agent->equipment)
		{
			{
				auto packName = BattleUnitImagePack::getNameFromID(ae->type->body_image_pack.id);
				if (imagePacks.find(packName) == imagePacks.end())
					imagePacks.insert(packName);
			}
			{
				auto packName = BattleUnitImagePack::getNameFromID(ae->type->held_image_pack.id);
				if (imagePacks.find(packName) == imagePacks.end())
					imagePacks.insert(packName);
			}
			if (!brainsuckerFound && ae->getPayloadType() && ae->getPayloadType()->damage_type &&
			    ae->getPayloadType()->damage_type->effectType ==
			        DamageType::EffectType::Brainsucker)
			{
				imagePacks.insert(brainsucker);
				imagePacks.insert(brainsucker + "s");
				brainsuckerFound = true;
			}
		}
	}
	for (auto &bi : items)
	{
		{
			auto packName = BattleUnitImagePack::getNameFromID(bi->item->type->body_image_pack.id);
			if (imagePacks.find(packName) == imagePacks.end())
				imagePacks.insert(packName);
		}
		{
			auto packName = BattleUnitImagePack::getNameFromID(bi->item->type->held_image_pack.id);
			if (imagePacks.find(packName) == imagePacks.end())
				imagePacks.insert(packName);
		}
	}
	// Load all used image packs
	for (auto &imagePackName : imagePacks)
	{
		if (imagePackName.length() == 0)
			continue;
		auto imagePackPath = BattleUnitImagePack::getImagePackPath() + "/" + imagePackName;
		LogInfo("Loading image pack \"{0}\" from \"{1}\"", imagePackName, imagePackPath);
		auto imagePack = mksp<BattleUnitImagePack>();
		if (!imagePack->loadImagePack(state, imagePackPath))
		{
			LogError("Failed to load image pack \"{0}\" from \"{1}\"", imagePackName,
			         imagePackPath);
			continue;
		}
		state.battle_unit_image_packs[format("{0}{1}", BattleUnitImagePack::getPrefix(),
		                                     imagePackName)] = imagePack;
		LogInfo("Loaded image pack \"{0}\" from \"{1}\"", imagePackName, imagePackPath);
	}
}

void Battle::unloadImagePacks(GameState &state)
{
	state.battle_unit_image_packs.clear();
	LogInfo("Unloaded all image packs.");
}

void Battle::loadAnimationPacks(GameState &state)
{
	if (state.battle_unit_animation_packs.size() > 0)
	{
		LogInfo("Animation packs are already loaded.");
		return;
	}
	// Find out all animation packs used by units
	std::set<UString> animationPacks;
	UString brainsucker = "bsk";
	bool brainsuckerFound = false;
	UString hyperworm = "hypr";
	UString multiworm = "multi";
	bool hyperwormFound = false;
	for (auto &o : participants)
	{
		for (auto &t : o->guard_types_reinforcements)
		{
			for (auto &ap : t->animation_packs)
			{
				auto packName = BattleUnitAnimationPack::getNameFromID(ap.id);
				if (animationPacks.find(packName) == animationPacks.end())
				{
					animationPacks.insert(packName);
				}
				if (packName == hyperworm)
				{
					hyperwormFound = true;
				}
				if (!hyperwormFound && packName == multiworm)
				{
					animationPacks.insert(hyperworm);
					hyperwormFound = true;
				}
				if (packName == brainsucker)
				{
					brainsuckerFound = true;
				}
			}
		}
	}
	for (auto &u : units)
	{
		for (auto &ap : u.second->agent->type->animation_packs)
		{
			auto packName = BattleUnitAnimationPack::getNameFromID(ap.id);
			if (animationPacks.find(packName) == animationPacks.end())
			{
				animationPacks.insert(packName);
			}
			if (packName == hyperworm)
			{
				hyperwormFound = true;
			}
			if (!hyperwormFound && packName == multiworm)
			{
				animationPacks.insert(hyperworm);
				hyperwormFound = true;
			}
			if (packName == brainsucker)
			{
				brainsuckerFound = true;
			}
		}
		if (!brainsuckerFound)
		{
			for (auto &e : u.second->agent->equipment)
			{
				if (e->getPayloadType() && e->getPayloadType()->damage_type &&
				    e->getPayloadType()->damage_type->effectType ==
				        DamageType::EffectType::Brainsucker)
				{
					animationPacks.insert(brainsucker);
					brainsuckerFound = true;
					break;
				}
			}
		}
	}
	// Load all used animation packs
	for (auto &animationPackName : animationPacks)
	{
		auto animationPackPath =
		    BattleUnitAnimationPack::getAnimationPackPath() + "/" + animationPackName;
		LogInfo("Loading animation pack \"{0}\" from \"{1}\"", animationPackName,
		        animationPackPath);
		auto animationPack = mksp<BattleUnitAnimationPack>();
		if (!animationPack->loadAnimationPack(state, animationPackPath))
		{
			LogError("Failed to load animation pack \"{0}\" from \"{1}\"", animationPackName,
			         animationPackPath);
			continue;
		}
		state.battle_unit_animation_packs[format("{0}{1}", BattleUnitAnimationPack::getPrefix(),
		                                         animationPackName)] = animationPack;
		LogInfo("Loaded animation pack \"{0}\" from \"{1}\"", animationPackName, animationPackPath);
	}
}

void Battle::unloadAnimationPacks(GameState &state)
{
	state.battle_unit_animation_packs.clear();
	LogInfo("Unloaded all animation packs.");
}

void Battle::saveMessages(GameState &state)
{
	if (!state.messages.empty())
	{
		state.cityMessages.clear();
		for (auto &m : state.messages)
		{
			state.cityMessages.push_back(m);
		}
		state.messages.clear();
	}
}

void Battle::loadMessages(GameState &state)
{
	state.messages.clear();
	if (!state.cityMessages.empty())
	{
		for (auto &m : state.cityMessages)
		{
			state.messages.push_back(m);
		}
		state.cityMessages.clear();
	}
}

const std::list<StateRef<Vehicle>> Battle::getPlayerVehicles(GameState &state)
{
	std::list<StateRef<Vehicle>> playerVehicles;
	const auto playerCraft = state.current_battle->player_craft;

	if (playerCraft)
	{
		playerVehicles.push_back(playerCraft);
	}

	// At a building every craft of the player's there takes loot; at a UFO only the craft that
	// landed, unless the option lets nearby craft help (doc/battle-end-spec.md section 3)
	if (state.current_battle->mission_type == Battle::MissionType::UfoRecovery)
	{
		if (config().getBool("OpenApoc.NewFeature.AllowNearbyVehicleLootPickup"))
		{
			StateRef<City> city;
			StateRef<Vehicle> location = state.current_battle->mission_location_vehicle;
			city = location->city;

			for (const auto &v : state.vehicles)
			{
				// Check every player owned vehicle located in city
				const auto isVehiclePlayerOwned = v.second->owner == state.player;
				const auto isVehicleInTheCity =
				    v.second->city == city && !v.second->currentBuilding;

				// Player's vehicle was already added and has priority
				const auto isVehiclePlayerCraft = v.first == playerCraft.id;

				if (!isVehiclePlayerOwned || !isVehicleInTheCity || isVehiclePlayerCraft)
				{
					continue;
				}

				if (glm::length(location->position - v.second->position) < VEHICLE_NEARBY_THRESHOLD)
				{
					playerVehicles.emplace_back(&state, v.first);
				}
			}
		}
	}
	else if (state.current_battle->mission_location_building)
	{
		StateRef<Building> location = state.current_battle->mission_location_building;
		for (const auto &v : location->currentVehicles)
		{
			// Player's vehicle was already added and has priority
			if (v->owner == state.player && v != playerCraft)
			{
				playerVehicles.push_back(v);
			}
		}
	}

	return playerVehicles;
}

const bool Battle::isCargoCarrierPresent(const std::list<StateRef<Vehicle>> &playerVehicles)
{
	for (const auto &v : playerVehicles)
	{
		if (v->getMaxCargo() > 0)
		{
			return true;
		}
	}

	return false;
}

const bool Battle::isBioCarrierPresent(const std::list<StateRef<Vehicle>> &playerVehicles)
{
	for (const auto &v : playerVehicles)
	{
		if (v->getMaxBio() > 0)
		{
			return true;
		}
	}

	return false;
}

// doc/battle-end-spec.md section 5
int BattleScore::getLeadershipBonus()
{
	return std::max(0, 100 + 3 * casualtyPenalty) * (combatRating + liveAlienCaptured) / 100;
}

int BattleScore::getTotal()
{
	return combatRating + casualtyPenalty + getLeadershipBonus() + liveAlienCaptured +
	       equipmentCaptured + equipmentLost;
}

// The thresholds come from what was at stake (doc/battle-end-spec.md section 5)
UString BattleScore::getText()
{
	auto total = getTotal();
	int worst = -999;
	for (auto &w : ratingWorst)
	{
		worst = std::max(worst, w.second);
	}
	if (total < worst / 2)
	{
		return tr("Very Poor");
	}
	if (total < 1)
	{
		return tr("Poor");
	}
	if (total < ratingBest / 3 + 1)
	{
		return tr("Average");
	}
	if (total < ratingBest / 3 * 2 + 1)
	{
		return tr("Good");
	}
	return tr("Very Good");
}

void BattleScore::addRatingPotential(GameState &state, BattleUnit &unit, bool reinforcement)
{
	auto player = state.getPlayer();
	int value = unit.getValue();
	// A Multiworm is worth the Hyperworms it would release too
	if (unit.agent->type.id == "AGENTTYPE_MULTIWORM")
	{
		value += 4 * StateRef<AgentType>(&state, "AGENTTYPE_HYPERWORM")->score;
	}
	// Reinforcements count once, toward the player whatever their side
	if (reinforcement)
	{
		ratingBest += value;
	}
	else if (unit.owner != player &&
	         (player->isRelatedTo(unit.owner) == Organisation::Relation::Hostile ||
	          unit.owner->isRelatedTo(player) == Organisation::Relation::Hostile))
	{
		ratingBest += 2 * value;
	}
	ratingWorst[unit.owner] -= value;
	for (auto &e : unit.agent->equipment)
	{
		if (reinforcement || e->ownerOrganisation != player)
		{
			ratingBest += e->type->score;
		}
		if (e->ownerOrganisation)
		{
			ratingWorst[e->ownerOrganisation] -= e->type->score;
		}
	}
}

} // namespace OpenApoc
