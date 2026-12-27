// The map is revealed for the player only, on the original schedule; the other sides see bodies
// and items with their own units (doc/battle-vision-spec.md 6.4, 6.5)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battleforces.h"
#include "game/state/battle/battleitem.h"
#include "game/state/battle/battleunit.h"
#include "game/state/battle/battleunitmission.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/aequipmenttype.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/shared/aequipment.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
#include "game/state/tilemap/collision.h"
#include "game/state/tilemap/tilemap.h"
#include "game/state/tilemap/tileobject.h"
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
	else
	{
		LogInfo("ok: {0}", what);
	}
}

// A new game with a real-time raid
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
		    a.second->owner == state->getPlayer() && !a.second->type->immuneToBrainsuckers)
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
	std::map<StateRef<AgentType>, int> aliens = {{{state.get(), "AGENTTYPE_BRAINSUCKER"}, 1}};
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

int revealed(Battle &battle, StateRef<Organisation> org)
{
	int n = 0;
	for (bool b : battle.visibleBlocks[org])
	{
		n += b ? 1 : 0;
	}
	return n;
}

void checkSight(GameState &state)
{
	auto &battle = *state.current_battle;
	auto aliens = state.getAliens();
	auto player = state.getPlayer();
	check(revealed(battle, player) > 0, "the player's units reveal blocks at the start");
	check(revealed(battle, aliens) == 0, "the aliens reveal none");

	sp<BattleUnit> alien;
	for (auto &e : battle.units)
	{
		if (e.second->owner == aliens && !alien)
		{
			alien = e.second;
		}
	}
	if (!alien)
	{
		check(false, "an alien in the battle");
		return;
	}
	auto &u = *alien;
	u.missions.clear();
	const Vec3<int> at = u.position;
	auto place = [&](Vec3<int> tile)
	{
		auto e = mksp<AEquipment>();
		e->type = {&state, "AEQUIPMENTTYPE_MEGAPOL_AP_GRENADE"};
		e->ammo = 1;
		auto item = battle.placeItem(state, e, Vec3<float>(tile) + Vec3<float>{0.5f, 0.5f, 0.0f});
		item->falling = false;
		return item;
	};
	// A neighbouring tile with nothing in the way from the alien's eye (the map is random)
	const std::set<TileObject::Type> parts = {TileObject::Type::Ground, TileObject::Type::LeftWall,
	                                          TileObject::Type::RightWall,
	                                          TileObject::Type::Feature};
	Vec2<int> side = {0, 0};
	for (auto d : {Vec2<int>{1, 0}, Vec2<int>{-1, 0}, Vec2<int>{0, 1}, Vec2<int>{0, -1}})
	{
		const Vec3<int> t = at + Vec3<int>{d.x, d.y, 0};
		if (side != Vec2<int>{0, 0} || !battle.map->tileIsValid(t))
		{
			continue;
		}
		u.facing = d;
		const auto target = Vec3<float>(t) + Vec3<float>{0.5f, 0.5f, 0.1f};
		auto c = battle.map->findCollision(u.getEyeLocation(), target, parts, u.tileObject, true,
		                                   false, 2);
		if (!c && !c.outOfRange)
		{
			side = d;
		}
	}
	if (side == Vec2<int>{0, 0})
	{
		check(false, "a neighbouring tile in clear sight of the alien");
		return;
	}
	auto underfoot = place(at);
	auto beside = place(at + Vec3<int>{side.x, side.y, 0});
	check(underfoot->seenBy.empty() && beside->seenBy.empty(), "new items are seen by no one");

	// A second of the sight clock, facing away: the item underfoot is seen, the one beside is
	// not (out of the view cone)
	battle.mode = Battle::Mode::RealTime;
	u.facing = -side;
	battle.updateSightJobs(state, 36 * TICKS_MULTIPLIER);
	check(underfoot->seenBy.count(aliens) == 1, "an alien sees the item it stands on");
	check(beside->seenBy.count(aliens) == 0, "but not one behind it");
	u.facing = side;
	battle.updateSightJobs(state, 36 * TICKS_MULTIPLIER);
	check(beside->seenBy.count(aliens) == 1, "it sees it once it turns round");
	u.facing = -side;
	battle.updateSightJobs(state, 36 * TICKS_MULTIPLIER);
	check(beside->seenBy.count(aliens) == 1, "and the item stays seen");
	check(revealed(battle, aliens) == 0, "the aliens still reveal no blocks");

	// Turn-based play: the sight clock runs while nothing goes on too
	battle.mode = Battle::Mode::TurnBased;
	battle.ticksWithoutAction = TICKS_BEGIN_INTERRUPT;
	const auto clock = battle.sightClock;
	battle.updateSightJobs(state, 100);
	check(battle.sightClock == clock + 100, "the turn-based sight clock runs when idle");
	battle.mode = Battle::Mode::RealTime;

	// An item that leaves a unit is marked as seen by the unit's side, and when dropped or thrown
	// also by every side that has the unit in view
	auto viewers = battle.visibleUnits[player];
	battle.visibleUnits[player].insert({&state, u.id});
	auto dropped = place(at);
	battle.markItemLeft(state, *dropped, u, true);
	check(dropped->seenBy.count(aliens) == 1 && dropped->seenBy.count(player) == 1,
	      "a dropped item is seen by its owner and by a side watching the unit");
	auto launched = place(at);
	battle.markItemLeft(state, *launched, u, false);
	check(launched->seenBy.count(aliens) == 1 && launched->seenBy.count(player) == 0,
	      "a launched one only by the shooter's side");
	battle.visibleUnits[player] = viewers;
	auto unwatched = place(at);
	battle.markItemLeft(state, *unwatched, u, true);
	check(unwatched->seenBy.count(player) == 0, "a side not watching the unit does not see it");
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

	auto state = startBattle();
	checkSight(*state);

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_sight_jobs passed");
	return EXIT_SUCCESS;
}
