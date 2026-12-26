// Jumps and falls stay inside the battle map (doc/end-to-end-gaps.md, run errors)
#include "framework/configfile.h"
#include "framework/framework.h"
#include "framework/logger.h"
#include "game/state/battle/battle.h"
#include "game/state/battle/battleforces.h"
#include "game/state/battle/battleunit.h"
#include "game/state/battle/battleunitmission.h"
#include "game/state/city/building.h"
#include "game/state/city/city.h"
#include "game/state/city/vehicle.h"
#include "game/state/gamestate.h"
#include "game/state/rules/agenttype.h"
#include "game/state/rules/battle/battlemap.h"
#include "game/state/shared/agent.h"
#include "game/state/shared/organisation.h"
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

// Moves a unit by its jump for a number of game ticks; returns the highest point of its arc
float jump(GameState &state, BattleUnit &u, Vec3<float> from, Vec3<float> goal)
{
	u.setPosition(state, from);
	u.goalPosition = goal;
	u.launched = false;
	u.falling = false;
	u.current_movement_state = MovementState::Normal;
	u.current_body_state = BodyState::Jumping;
	u.target_body_state = BodyState::Jumping;
	float highest = from.z;
	bool wasUsingLift = false;
	for (int i = 0; i < 400 && (!u.launched || u.position.z > goal.z || u.velocity.z >= 0.0f); i++)
	{
		unsigned int ticks =
		    u.agent->modified_stats.getMovementSpeed() * BASE_MOVETICKS_CONSUMPTION_RATE;
		u.updateMovementJumping(state, ticks, wasUsingLift);
		highest = std::max(highest, u.position.z);
	}
	return highest;
}

void checkBounds(GameState &state)
{
	auto &battle = *state.current_battle;
	sp<BattleUnit> soldier;
	for (auto &e : battle.units)
	{
		if (e.second->owner == state.getPlayer() && !soldier)
		{
			soldier = e.second;
		}
	}
	if (!soldier)
	{
		check(false, "a soldier in the battle");
		return;
	}
	auto &u = *soldier;
	u.missions.clear();
	const auto size = battle.size;
	const Vec3<float> middle = {size.x / 2 + 0.5f, size.y / 2 + 0.5f, 0.0f};

	// A jump one level up with the goal nearly straight above: the arc stays a level or so high
	// (it flew far above the map before)
	float highest = jump(state, u, middle + Vec3<float>{0.0f, 0.0f, 1.0f},
	                     middle + Vec3<float>{0.01f, 0.0f, 2.0f});
	check(highest < 3.5f, format("a jump up to a goal almost above rises to {0}", highest));
	// A jump across the top level, rising a little: the arc is cut at the top of the map
	const float top = (float)size.z - 1.0f;
	highest = jump(state, u, middle + Vec3<float>{0.0f, 0.0f, top + 0.85f},
	               middle + Vec3<float>{1.0f, 1.0f, top + 0.95f});
	check(highest < (float)size.z,
	      format("a jump across the top level rises to {0} of {1}", highest, size.z));

	// A jump down to the lowest level in long updates that don't end with the arc ends at the
	// goal's height: it went on below the map before
	{
		const Vec3<float> from = middle + Vec3<float>{0.0f, 0.0f, 1.05f};
		const Vec3<float> goal = middle + Vec3<float>{1.0f, 0.0f, 0.05f};
		u.setPosition(state, from);
		u.goalPosition = goal;
		u.launched = false;
		u.falling = false;
		u.current_movement_state = MovementState::Normal;
		u.current_body_state = BodyState::Jumping;
		u.target_body_state = BodyState::Jumping;
		bool lift = false;
		float lowest = from.z;
		for (int i = 0; i < 40 && (!u.launched || u.position.z > goal.z || u.velocity.z >= 0.0f);
		     i++)
		{
			unsigned int ticks =
			    u.agent->modified_stats.getMovementSpeed() * BASE_MOVETICKS_CONSUMPTION_RATE * 25;
			u.updateMovementJumping(state, ticks, lift);
			lowest = std::min(lowest, u.position.z);
		}
		check(lowest >= goal.z - 0.001f,
		      format("a jump down to level 0 in long updates goes down to {0}", lowest));
	}

	// A unit falling through a hole in the lowest level lands at the bottom of the map, alive
	const Vec3<int> hole = {(int)middle.x, (int)middle.y, 0};
	auto tile = battle.map->getTile(hole);
	tile->canStand = false;
	u.setPosition(state, Vec3<float>(hole) + Vec3<float>{0.5f, 0.5f, 0.05f});
	u.falling = true;
	u.launched = false;
	u.collisionIgnoredTicks = 0;
	u.velocity = {0.0f, 0.0f, -20.0f};
	bool wasUsingLift = false;
	float lowest = u.position.z;
	for (int i = 0; i < 20 && u.falling; i++)
	{
		unsigned int ticks =
		    u.agent->modified_stats.getMovementSpeed() * BASE_MOVETICKS_CONSUMPTION_RATE * 4;
		u.updateMovementFalling(state, ticks, wasUsingLift);
		lowest = std::min(lowest, u.position.z);
	}
	check(!u.falling && lowest >= 0.0f && !u.isDead(),
	      format("a unit falling through the lowest level stops at {0}, alive", lowest));
	tile->updateBattlescapeParameters();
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
	checkBounds(*state);

	if (failed)
	{
		return EXIT_FAILURE;
	}
	LogInfo("test_og_unit_bounds passed");
	return EXIT_SUCCESS;
}
