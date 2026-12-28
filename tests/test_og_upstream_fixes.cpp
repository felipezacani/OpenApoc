// Bugs found while comparing other people's upstream pull requests with the fork
// (doc/upstream-pr-review.md)
#include "framework/configfile.h"
#include "framework/filesystem.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battledoor.h"
#include "game/state/battle/battlescanner.h"
#include "game/state/battle/battleunit.h"
#include "game/state/city/agentmission.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/scenery.h"
#include "game/state/city/vehicle.h"
#include "game/state/city/vehiclemission.h"
#include "game/state/city/vequipment.h"
#include "game/state/gamestate.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/rules/battle/damage.h"
#include "game/state/rules/city/citycommonimagelist.h"
#include "game/state/rules/city/scenerytiletype.h"
#include "game/state/rules/city/vehicletype.h"
#include "game/state/rules/city/vequipmenttype.h"
#include "game/state/rules/doodadtype.h"
#include "game/state/shared/aequipment.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
#include "game/state/shared/projectile.h"
#include "game/state/tilemap/tilemap.h"
#include "game/state/tilemap/tileobject_battleunit.h"
#include "game/state/tilemap/tileobject_vehicle.h"
#include <iostream>
#include <sstream>
#include <thread>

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

// A new game with a real-time raid on the first building with a battle map
sp<GameState> startBattle()
{
	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		exit(EXIT_FAILURE);
	}
	state->startGame();
	state->initState();
	state->fillPlayerStartingProperty();
	state->fillOrgStartingProperty();
	StateRef<Building> building;
	for (auto &c : state->cities)
	{
		for (auto &b : c.second->buildings)
		{
			if (!b->base && b->battle_map && !building)
			{
				building = b;
			}
		}
	}
	std::list<StateRef<Agent>> agents;
	for (auto &a : state->agents)
	{
		if (a.second->type->role == AgentType::Role::Soldier &&
		    a.second->owner == state->getPlayer())
		{
			agents.emplace_back(state.get(), a.first);
		}
	}
	StateRef<Vehicle> craft;
	for (auto &v : state->vehicles)
	{
		if (v.second->owner == state->getPlayer() && !craft)
		{
			craft = {state.get(), v.first};
		}
	}
	if (!building || agents.empty() || !craft)
	{
		LogError("No building, agents or craft for the battle");
		exit(EXIT_FAILURE);
	}
	std::map<StateRef<AgentType>, int> aliens = {{{state.get(), "AGENTTYPE_ANTHROPOD"}, 2}};
	const int guards = 0, civilians = 0;
	Battle::beginBattle(*state, false, state->getAliens(), agents, &aliens, &guards, &civilians,
	                    craft, building);
	if (!state->current_battle)
	{
		LogError("Battle did not start");
		exit(EXIT_FAILURE);
	}
	Battle::enterBattle(*state);
	return state;
}

sp<BattleUnit> firstUnit(GameState &state, StateRef<Organisation> owner)
{
	for (auto &u : state.current_battle->units)
	{
		if (u.second->owner == owner && !u.second->isDead())
		{
			return u.second;
		}
	}
	LogError("No unit of {0}", owner.id);
	exit(EXIT_FAILURE);
}

sp<GameState> startCity()
{
	auto state = mksp<GameState>();
	if (!state->loadGame(commonName) || !state->loadGame(gamestateName))
	{
		LogError("Failed to load the game state");
		exit(EXIT_FAILURE);
	}
	state->startGame();
	state->initState();
	state->fillPlayerStartingProperty();
	state->fillOrgStartingProperty();
	return state;
}

sp<GameState> saveAndLoad(GameState &state)
{
	std::stringstream ss;
	ss << "openapoc_test_og_upstream_fixes-" << std::this_thread::get_id();
	const auto path = fs::temp_directory_path() / ss.str();
	auto loaded = mksp<GameState>();
	const bool ok = state.saveGame(path.string()) && loaded->loadGame(commonName) &&
	                loaded->loadGame(path.string());
	fs::remove(path);
	if (!ok)
	{
		LogError("Failed to save and load the game");
		exit(EXIT_FAILURE);
	}
	loaded->initState();
	return loaded;
}

// #1797: an agent that goes straight from one building to another leaves the first one's list
void checkBuildingLists()
{
	auto state = startCity();
	StateRef<Agent> agent;
	for (auto &a : state->agents)
	{
		if (a.second->owner == state->getPlayer() && a.second->currentBuilding && !agent)
		{
			agent = {state.get(), a.first};
		}
	}
	auto from = agent->currentBuilding;
	StateRef<Building> to;
	for (auto &b : from->city->buildings)
	{
		if (b != from && !to)
		{
			to = b;
		}
	}
	agent->missions.clear();
	agent->missions.push_back(AgentMission::awaitPickup(*state, *agent, to));
	state->updateTurbo();
	check(agent->currentBuilding == to, "the top speed takes the agent to the building");
	check(from->currentAgents.count(agent) == 0, "the old building no longer lists the agent");
	check(to->currentAgents.count(agent) == 1, "the new building lists the agent");

	// A save made before the fix has stale entries, some for agents that are gone
	from->currentAgents.insert(agent);
	StateRef<Agent> gone;
	gone.id = "AGENT_THAT_DIED";
	from->currentAgents.insert(gone);
	auto loaded = saveAndLoad(*state);
	StateRef<Agent> again{loaded.get(), agent.id};
	auto &oldList = loaded->buildings[from.id]->currentAgents;
	check(oldList.count(again) == 0 && oldList.count(gone) == 0, "loading drops stale entries");
	check(loaded->buildings[to.id]->currentAgents.count(again) == 1, "and keeps the right one");
}

// #1755: a shot whose firer is dead, saved and loaded in flight
void checkShotOfDeadFirer()
{
	auto state = startCity();
	StateRef<City> city{state.get(), "CITYMAP_HUMAN"};
	state->current_city = city;
	std::vector<sp<Vehicle>> firers;
	for (auto &v : state->vehicles)
	{
		if (v.second->owner != state->getPlayer() && v.second->city == city && firers.size() < 2)
		{
			firers.push_back(v.second);
		}
	}
	for (auto &v : firers)
	{
		const Vec3<float> pos{50.5f, 50.5f, 11.5f};
		auto p = mksp<Projectile>(Projectile::Type::Beam, StateRef<Vehicle>{state.get(), v},
		                          StateRef<Vehicle>{}, pos + Vec3<float>{5, 0, 0}, pos,
		                          Vec3<float>{0.5f, 0, 0}, 0, 60.0f, 1, 0, 0, 2,
		                          std::list<sp<Image>>{}, nullptr, StateRef<DoodadType>{},
		                          state->city_common_image_list->projectileVoxelMap, 0,
		                          std::list<StateRef<VEquipmentType>>{}, false);
		city->map->addObjectToMap(p);
		city->projectiles.insert(p);
	}
	const UString survivor = Vehicle::getId(*state, firers[1]);
	firers[0]->die(*state, true);
	state->cleanUpDeathNote();
	check(city->projectiles.size() == 2, "the shot flies on without its firer");
	auto loaded = saveAndLoad(*state);
	auto &shots = loaded->current_city->projectiles;
	check(shots.size() == 1, "loading drops the dead firer's shot and keeps the other");
	// The other firer dies before its shot ends
	loaded->vehicles[survivor]->die(*loaded, true);
	loaded->cleanUpDeathNote();
	for (int i = 0; i < 20000 && !shots.empty(); i += 4)
	{
		loaded->current_city->update(*loaded, 4);
	}
	check(shots.empty(), "the shot ends without a crash");
}

// #1731: only flying craft crash when they give up on a path
void checkGiveUp()
{
	for (auto type : {VehicleType::Type::Road, VehicleType::Type::Flying, VehicleType::Type::UFO})
	{
		auto state = startCity();
		StateRef<City> city{state.get(), "CITYMAP_HUMAN"};
		StateRef<VehicleType> vehicleType;
		for (auto &t : state->vehicle_types)
		{
			if (t.second->type == type && !vehicleType)
			{
				vehicleType = {state.get(), t.first};
			}
		}
		// Craft are sent into a solid tile, a road vehicle along a cut road
		Vec3<int> solid{-1, -1, -1};
		std::vector<Vec3<int>> roads;
		for (int x = 20; x < 100; x++)
		{
			for (int y = 20; y < 100; y++)
			{
				auto scenery = city->map->getTile(x, y, 2)->presentScenery;
				if (scenery && scenery->type->tile_type == SceneryTileType::TileType::Road)
				{
					roads.push_back({x, y, 2});
				}
				if (scenery && scenery->type->tile_type == SceneryTileType::TileType::General &&
				    solid.x < 0 && scenery->type->height >= 15)
				{
					solid = {x, y, 2};
				}
			}
		}
		if (!vehicleType || solid.x < 0 || roads.size() < 2)
		{
			check(false, "a vehicle type and tiles for the path");
			return;
		}
		const bool road = type == VehicleType::Type::Road;
		const Vec3<int> at = road ? roads.front() : Vec3<int>{solid.x + 2, solid.y, 11};
		if (road)
		{
			city->notifyRoadChange(at, false);
		}
		auto vehicle = city->placeVehicle(*state, vehicleType, state->getPlayer(),
		                                  Vec3<float>(at) + Vec3<float>{0.5f, 0.5f, 0.5f}, 0.0f);
		VehicleMission mission;
		mission.setPathTo(*state, *vehicle, road ? roads.back() : solid, 500, false, true);
		check(mission.cancelled, "the order is given up");
		check(vehicle->crashed == (type == VehicleType::Type::Flying),
		      format("{0} crashes only if it is a flying craft", vehicleType.id));
	}
}

// #1754: a target straight above or below that the side sees can be fired at, whatever the facing
void checkShotUpAndDown(bool above)
{
	for (auto facing : {Vec2<int>{1, 0}, {-1, 0}, {0, 1}, {0, -1}})
	{
		auto state = startBattle();
		auto &battle = *state->current_battle;
		auto shooter = firstUnit(*state, state->getPlayer());
		auto target = firstUnit(*state, state->getAliens());
		const auto size = battle.map->size;
		Vec3<int> open{-1, -1, -1};
		for (int x = 2; x < size.x - 2 && open.x < 0; x++)
		{
			for (int y = 2; y < size.y - 2 && open.x < 0; y++)
			{
				bool empty = size.z >= 4;
				for (int i = 0; i < 27 && empty; i++)
				{
					empty = battle.map->getTile(x - 1 + i % 3, y - 1 + i / 3 % 3, 1 + i / 9)
					            ->ownedObjects.empty();
				}
				if (empty)
				{
					open = {x, y, 1};
				}
			}
		}
		if (open.x < 0)
		{
			check(false, "an open column in the map");
			return;
		}
		const auto low = Vec3<float>(open) + Vec3<float>{0.5f, 0.5f, 0.0f};
		const auto high = low + Vec3<float>{0.0f, 0.0f, 2.0f};
		// Both are held in the air
		auto hold = [&]()
		{
			for (auto &[unit, at] : {std::make_pair(shooter, above ? low : high),
			                         std::make_pair(target, above ? high : low)})
			{
				unit->falling = false;
				unit->velocity = {0, 0, 0};
				unit->setPosition(*state, at, true);
			}
		};
		hold();
		for (auto &u : battle.units)
		{
			if (u.second != shooter && u.second != target)
			{
				u.second->retreat(*state);
			}
		}
		shooter->setFacing(*state, facing);
		shooter->fire_permission_mode = BattleUnit::FirePermissionMode::AtWill;
		shooter->startAttacking(*state, StateRef<BattleUnit>{state.get(), target->id});
		auto weapon = shooter->agent->getFirstItemInSlot(EquipmentSlotType::RightHand);
		if (!weapon)
		{
			weapon = shooter->agent->getFirstItemInSlot(EquipmentSlotType::LeftHand);
		}
		const int ammo = weapon->ammo;
		int shots = 0;
		for (int i = 0; i < 600; i++)
		{
			hold();
			// Kept in view by a squadmate: straight up is only in the view cone facing west
			battle.visibleEnemies[shooter->owner].insert({state.get(), target->id});
			shooter->update(*state, 1);
			shots = std::max(shots, ammo - weapon->ammo);
		}
		check(shots > 0, format("a target straight {0} is fired at facing {1},{2}",
		                        above ? "above" : "below", facing.x, facing.y));
	}
}

// #1769: units look at each other again every second, not only on events
void checkLookAgain()
{
	auto state = startBattle();
	auto &battle = *state->current_battle;
	battle.mode = Battle::Mode::RealTime;
	auto viewer = firstUnit(*state, state->getPlayer());
	auto other = firstUnit(*state, state->getAliens());
	const StateRef<BattleUnit> seen{state.get(), other->id};
	const auto at = viewer->position;
	for (auto facing : {Vec2<int>{1, 0}, {-1, 0}, {0, 1}, {0, -1}})
	{
		const auto beside = at + Vec3<float>{facing.x, facing.y, 0.0f};
		if (viewer->visibleUnits.count(seen) || !battle.map->tileIsValid(beside))
		{
			continue;
		}
		other->setPosition(*state, beside, true);
		viewer->setFacing(*state, facing);
		battle.updateSightJobs(*state, 36 * TICKS_MULTIPLIER);
	}
	if (!viewer->visibleUnits.count(seen))
	{
		check(false, "a unit in view of another");
		return;
	}
	// A stale view, as when the other unit was behind cover until it stood up
	viewer->visibleUnits.erase(seen);
	battle.updateSightJobs(*state, 36 * TICKS_MULTIPLIER);
	check(viewer->visibleUnits.count(seen) == 1, "a unit in plain view is seen within a second");
}

// #1767: the end delay starts once nothing is in flight or exploding
void checkEndDelay()
{
	auto state = startBattle();
	auto &battle = *state->current_battle;
	battle.mode = Battle::Mode::RealTime;
	auto shooter = firstUnit(*state, state->getPlayer());
	battle.missionEndTimer = 1;
	auto shot =
	    mksp<Projectile>(Projectile::Type::Beam, StateRef<BattleUnit>{state.get(), shooter->id},
	                     StateRef<BattleUnit>{}, Vec3<float>{5.5f, 1.5f, 0.5f},
	                     Vec3<float>{1.5f, 1.5f, 0.5f}, Vec3<float>{0.001f, 0, 0}, 0, 100000.0f, 1,
	                     0, 0, 2, std::list<sp<Image>>{}, nullptr, StateRef<DoodadType>{},
	                     StateRef<DamageType>{state.get(), state->damage_types.begin()->first},
	                     state->city_common_image_list->projectileVoxelMap);
	battle.map->addObjectToMap(shot);
	battle.projectiles.insert(shot);
	battle.update(*state, 1);
	check(battle.missionEndTimer == 1, "the end delay waits for a shot in flight");
	battle.projectiles.clear();
	battle.explosions.clear();
	battle.update(*state, 1);
	battle.update(*state, 4);
	check(battle.missionEndTimer == 3, "then it counts updates, whatever the speed");
}

// #1788: craft near a recovered UFO that took no loot keep their orders
void checkNearbyCraft()
{
	auto state = startCity();
	StateRef<City> city{state.get(), "CITYMAP_HUMAN"};
	config().set("OpenApoc.NewFeature.AllowNearbyVehicleLootPickup", true);
	const Vec3<float> site{20, 20, 11};
	auto ufo = city->placeVehicle(*state, {state.get(), "VEHICLETYPE_ALIEN_ASSAULT_SHIP"},
	                              state->getAliens(), site, 0.0f);
	auto craft = [&](Vec3<float> offset)
	{
		auto v = city->placeVehicle(*state, {state.get(), "VEHICLETYPE_VALKYRIE_INTERCEPTOR"},
		                            state->getPlayer(), site + offset, 0.0f);
		v->homeBuilding = city->buildings.front();
		v->equipment.remove_if([](const sp<VEquipment> &e)
		                       { return e->type->type == EquipmentSlotType::VehicleGeneral; });
		v->setMission(*state, VehicleMission::snooze(*state, *v, TICKS_PER_SECOND));
		return v;
	};
	auto recovery = craft({2, 0, 0}), empty = craft({4, 0, 0}), cargo = craft({0, 4, 0});
	cargo->addEquipment(*state, {state.get(), "VEQUIPMENTTYPE_CARGO_MODULE"});
	auto battle = mksp<Battle>();
	battle->mission_type = Battle::MissionType::UfoRecovery;
	battle->mission_location_vehicle = {state.get(), ufo};
	battle->player_craft = {state.get(), recovery};
	battle->playerWon = true;
	battle->cargoLoot[{state.get(), "AEQUIPMENTTYPE_MEGAPOL_LAWPISTOL"}] = 1;
	state->current_battle = battle;
	Battle::exitBattle(*state);
	auto waits = [](const Vehicle &v)
	{
		return v.missions.size() == 1 &&
		       v.missions.front().type == VehicleMission::MissionType::Snooze;
	};
	check(waits(*empty), "a craft that took nothing keeps its orders");
	check(!cargo->cargo.empty() && !waits(*cargo), "one that took the loot goes home");
	check(!waits(*recovery), "the recovery craft goes home");
}

// #1816: where the picture of a vehicle is drawn (doc/city-view-spec.md 2a)
void checkPictureOffsets()
{
	auto state = startCity();
	auto offsets = [](GameState &s)
	{
		for (auto &t : s.vehicle_types)
		{
			if (t.second->type == VehicleType::Type::Road)
			{
				check(t.second->image_offset.y == 18.0f, "road vehicles are drawn on the road");
			}
			else if (t.second->type == VehicleType::Type::Walker)
			{
				check(t.second->image_offset.y == 104.0f, "the Overspawn is drawn on the ground");
			}
		}
	};
	offsets(*state);
	// Saves carry the vehicle types: an older one has the old offsets
	for (auto &t : state->vehicle_types)
	{
		if (t.second->type == VehicleType::Type::Road)
		{
			t.second->image_offset.y = 12.0f;
		}
		else if (t.second->type == VehicleType::Type::Walker)
		{
			t.second->image_offset.y = 78.0f;
		}
	}
	offsets(*saveAndLoad(*state));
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

	checkBuildingLists();
	checkShotOfDeadFirer();
	checkGiveUp();
	checkShotUpAndDown(false);
	checkShotUpAndDown(true);
	checkLookAgain();
	checkEndDelay();
	checkNearbyCraft();
	checkPictureOffsets();

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_upstream_fixes passed");
	return EXIT_SUCCESS;
}
