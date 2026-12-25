// The line of fire to a unit is decided by the first thing it meets, as in the original
// (doc/battle-vision-spec.md, "Aiming at a unit and the line of fire"): the target's body met
// first is clear even when map voxels lie between its surface and its eye (stairs, door frames,
// walls it stands against: upstream issues #1353, #1403, #1448, #1705), a map part met first
// blocks, and so does any other unit in the way, friend or foe
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battleunit.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/aequipmenttype.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/shared/aequipment.h"
#include "game/state/shared/agent.h"
#include "game/state/tilemap/collision.h"
#include "game/state/tilemap/tilemap.h"
#include "game/state/tilemap/tileobject_battleunit.h"
#include <glm/glm.hpp>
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

sp<GameState> prepare(unsigned long long seed)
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
	return state;
}

// A battle in the first building with the battle map, against the given aliens
bool startBattle(GameState &state, const UString &mapId, const std::map<UString, int> &alienTypes)
{
	StateRef<Building> building;
	for (auto &b : state.current_city->buildings)
	{
		if (!b->base && b->battle_map && b->battle_map.id == mapId)
		{
			building = b;
			break;
		}
	}
	std::list<StateRef<Agent>> agents;
	for (auto &a : state.agents)
	{
		if (a.second->type->role == AgentType::Role::Soldier &&
		    a.second->owner == state.getPlayer())
		{
			agents.emplace_back(&state, a.first);
		}
	}
	StateRef<Vehicle> craft;
	for (auto &v : state.vehicles)
	{
		if (v.second->owner == state.getPlayer() && v.second->getMaxPassengers() > 0 &&
		    !v.second->type->isGround())
		{
			craft = {&state, v.first};
			break;
		}
	}
	std::map<StateRef<AgentType>, int> aliens;
	for (auto &a : alienTypes)
	{
		aliens[{&state, a.first}] = a.second;
	}
	const int guards = 0, civilians = 0;
	Battle::beginBattle(state, false, state.getAliens(), agents, &aliens, &guards, &civilians,
	                    craft, building);
	if (!state.current_battle)
	{
		return false;
	}
	Battle::enterBattle(state);
	return true;
}

float distance(Vec3<float> a, Vec3<float> b) { return glm::length(a - b); }

struct Counts
{
	int bodyFirst = 0;
	int mapFirst = 0;
	int unitInTheWay = 0;
};

// The target on every tile it can stand on, in the given facings, the shooter 4 tiles away in
// each direction
void checkTarget(GameState &state, BattleUnit &shooter, const sp<BattleUnit> &target,
                 BattleUnit &other, const std::vector<Vec2<int>> &facings, Counts &counts)
{
	static const std::set<TileObject::Type> mapParts = {
	    TileObject::Type::Ground, TileObject::Type::LeftWall, TileObject::Type::RightWall,
	    TileObject::Type::Feature};
	static const std::set<TileObject::Type> units = {TileObject::Type::Unit};
	static const std::vector<Vec2<int>> directions = {{0, -1}, {1, -1}, {1, 0},  {1, 1},
	                                                  {0, 1},  {-1, 1}, {-1, 0}, {-1, -1}};
	auto &b = *state.current_battle;
	auto &map = *b.map;
	auto free = [&](int x, int y, int z)
	{
		auto t = map.getTile(x, y, z);
		return t->getCanStand() && t->getPassable(false, 32);
	};
	auto unitMet = [&](const Collision &c)
	{ return c ? std::static_pointer_cast<TileObjectBattleUnit>(c.obj)->getUnit() : nullptr; };
	const bool prone = target->current_body_state == BodyState::Prone;
	// Away from the units parked in the corner, the shooter inside the map
	for (int z = 0; z < b.size.z; z++)
	{
		for (int x = 9; x < b.size.x - 5; x++)
		{
			for (int y = 9; y < b.size.y - 5; y++)
			{
				if (!free(x, y, z))
				{
					continue;
				}
				for (auto facing : facings)
				{
					if (prone && !free(x - facing.x, y - facing.y, z))
					{
						continue;
					}
					target->facing = facing;
					target->goalFacing = facing;
					target->setPosition(state, map.getTile(x, y, z)->getRestingPosition());
					for (auto dir : directions)
					{
						if (!free(x + dir.x * 4, y + dir.y * 4, z))
						{
							continue;
						}
						auto from = map.getTile(x + dir.x * 4, y + dir.y * 4, z);
						shooter.setPosition(state, from->getRestingPosition());
						shooter.facing = {-dir.x, -dir.y};
						auto muzzle = shooter.getMuzzleLocation();
						auto aim = target->tileObject->getVoxelCentrePosition();
						auto cMap =
						    map.findCollision(muzzle, aim, mapParts, shooter.tileObject, true);
						auto cUnit = map.findCollision(muzzle, aim, units, shooter.tileObject);
						auto where = format("{0} facing {1} from {2}", target->agent->type.id,
						                    facing, from->position);
						if (unitMet(cUnit) == target && cMap &&
						    distance(cUnit.position, muzzle) < distance(cMap.position, muzzle))
						{
							// The body first, map voxels behind its surface
							counts.bodyFirst++;
							check(shooter.hasLineToUnit(target),
							      format("line of fire to {0} at {1}: its body is met first", where,
							             Vec3<int>{x, y, z}));
						}
						else if (cMap && (!cUnit || distance(cMap.position, muzzle) <
						                                distance(cUnit.position, muzzle) - 0.05f))
						{
							counts.mapFirst++;
							check(!shooter.hasLineToUnit(target),
							      format("no line of fire to {0} at {1}: a map part is met first",
							             where, Vec3<int>{x, y, z}));
						}
						else if (!cMap && unitMet(cUnit) == target && counts.unitInTheWay < 50 &&
						         dir.x * dir.y == 0 && free(x + dir.x * 2, y + dir.y * 2, z))
						{
							// The other Anthropod halfway: a unit in the way blocks, even of the
							// target's side, when it does not overlap the target
							check(shooter.hasLineToUnit(target),
							      format("line of fire to {0} at {1} in the open", where,
							             Vec3<int>{x, y, z}));
							other.setPosition(
							    state,
							    map.getTile(x + dir.x * 2, y + dir.y * 2, z)->getRestingPosition());
							if (unitMet(map.findCollision(muzzle, aim, units, shooter.tileObject))
							        .get() == &other)
							{
								counts.unitInTheWay++;
								check(!shooter.hasLineToUnit(target),
								      format("no line of fire to {0} at {1}: another unit is in "
								             "the way",
								             where, Vec3<int>{x, y, z}));
							}
							other.setPosition(state, Vec3<float>{0.5f, 7.5f, 0.0f});
						}
					}
				}
			}
		}
	}
}

void checkBodyFirst()
{
	// The seed picks the map's layout: this one gives cases of all three kinds. The new game
	// draws from the same generator before the battle (the starting base among others), so a
	// change there can call for another seed
	auto state = prepare(8);
	if (!startBattle(*state, "BATTLEMAP_28slums",
	                 {{"AGENTTYPE_ANTHROPOD", 2}, {"AGENTTYPE_MULTIWORM", 1}}))
	{
		check(false, "a battle in the slums with two Anthropods and a Multiworm starts");
		return;
	}
	auto &b = *state->current_battle;
	sp<BattleUnit> shooter, anthropod, other, worm;
	for (auto &u : b.units)
	{
		if (u.second->isDead())
		{
			continue;
		}
		if (!shooter && u.second->owner == state->getPlayer())
		{
			shooter = u.second;
		}
		else if (u.second->agent->type.id == "AGENTTYPE_ANTHROPOD")
		{
			(anthropod ? other : anthropod) = u.second;
		}
		else if (u.second->agent->type.id == "AGENTTYPE_MULTIWORM")
		{
			worm = u.second;
		}
	}
	check(shooter && anthropod && other && worm,
	      "a soldier, two Anthropods and a Multiworm in the battle");
	if (!shooter || !anthropod || !other || !worm)
	{
		return;
	}
	// The shooter's gun is tested with the map parts' LOS voxel maps
	auto weapon = shooter->agent->getFirstItemInSlot(EquipmentSlotType::RightHand);
	if (!weapon || weapon->type->type != AEquipmentType::Type::Weapon)
	{
		weapon = shooter->agent->getFirstItemInSlot(EquipmentSlotType::LeftHand);
	}
	if (weapon && weapon->type->type == AEquipmentType::Type::Weapon && weapon->getPayloadType())
	{
		auto id = weapon->getPayloadType()->damage_type.id;
		check(id != "DAMAGETYPE_INCENDIARY" && id != "DAMAGETYPE_EXPLOSIVE",
		      "the soldier holds a gun that is not incendiary or explosive");
	}
	// Every unit out of the way, in a corner of the map
	int park = 0;
	for (auto &u : b.units)
	{
		u.second->setPosition(*state, Vec3<float>{0.5f + (park % 8), 0.5f + (park / 8), 0.0f});
		park++;
	}

	Counts standing, kneeling, stretched;
	checkTarget(*state, *shooter, anthropod, *other, {{0, 1}}, standing);
	anthropod->setBodyState(*state, BodyState::Kneeling);
	checkTarget(*state, *shooter, anthropod, *other, {{0, 1}}, kneeling);
	anthropod->setPosition(*state, Vec3<float>{0.5f, 6.5f, 0.0f});
	worm->setBodyState(*state, BodyState::Prone);
	// A multiworm never changes stance in the original: stretched, its eye is at 4/5 of its full
	// height, 12 of 16, not on the floor
	auto wormEye = worm->tileObject->getVoxelCentrePosition().z - worm->position.z;
	check(fabsf(wormEye - 12.0f / 40.0f) < 0.001f,
	      format("a stretched Multiworm is aimed at 12 above its feet (got {0})", wormEye * 40.0f));
	checkTarget(*state, *shooter, worm, *other,
	            {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}}, stretched);
	LogWarning("standing Anthropod: body first {0}, map first {1}, a unit in the way {2}",
	           standing.bodyFirst, standing.mapFirst, standing.unitInTheWay);
	LogWarning("kneeling Anthropod: body first {0}, map first {1}, a unit in the way {2}",
	           kneeling.bodyFirst, kneeling.mapFirst, kneeling.unitInTheWay);
	LogWarning("stretched Multiworm: body first {0}, map first {1}, a unit in the way {2}",
	           stretched.bodyFirst, stretched.mapFirst, stretched.unitInTheWay);
	check(standing.bodyFirst > 0 && kneeling.bodyFirst > 0 && stretched.bodyFirst > 0,
	      "cases where the body is met before map voxels around its eye");
	check(standing.mapFirst > 0 && kneeling.mapFirst > 0 && stretched.mapFirst > 0,
	      "cases where a map part is met first");
	check(standing.unitInTheWay > 0 && stretched.unitInTheWay > 0,
	      "cases where another unit is in the way");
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

	checkBodyFirst();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("All line of fire checks passed");
	return EXIT_SUCCESS;
}
